/*
 * SETMODERN.C
 *   The settings of Windows 10 and 11, out of the file by which Settings
 *   itself finds them.
 *
 *   It is XML, but of a plain kind: each setting is a <SearchableContent>,
 *   and what is wanted of it stands in elements that hold nothing but text.
 *   So this looks for those few words, and never beyond the end of the
 *   setting it is in. Nothing else in the file matters here.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "apphost.h"
#include "setmodern.h"
#include "util.h"

#define FILE_BYTES      (16 * 1024 * 1024)
#define FIELD_BYTES     4096        /* of one element; the longest so far has 476 */
#define ID_CCH          100
#define PAGE_LETTERS    3           /* an id shorter than this is in the name of a page by chance */

/* A stretch of the file: from p up to pEnd, which is not part of it. */
typedef struct STRETCH {
    const char *p;
    const char *pEnd;
} STRETCH;

/* What is read of a setting; too much for the stack of a thread to be given each time. */
typedef struct WORKPLACE {
    WCHAR szField[FIELD_BYTES];
    WCHAR szName[SETTING_NAME];
    WCHAR szWords[SETTING_WORDS];
} WORKPLACE;

/* ---- The XML ---- */

/* NULL if it is not there. */
static const char *Find(const STRETCH *ps, const char *pszWhat)
{
    UINT cch = (UINT)lstrlenA(pszWhat);
    const char *p;
    UINT i;

    if ((UINT_PTR)(ps->pEnd - ps->p) < cch)
        return NULL;

    for (p = ps->p; p <= ps->pEnd - cch; p++)
    {
        if (*p != *pszWhat)
            continue;
        for (i = 1; i < cch && p[i] == pszWhat[i]; i++)
            ;
        if (i == cch)
            return p;
    }
    return NULL;
}

/* What lies between the next pszBegin and the pszEnd after it; *ps goes on behind that. */
static BOOL TakeNext(STRETCH *ps, const char *pszBegin, const char *pszEnd, STRETCH *psInside)
{
    const char *p = Find(ps, pszBegin);

    if (p == NULL)
        return FALSE;

    psInside->p = p + lstrlenA(pszBegin);
    psInside->pEnd = ps->pEnd;
    p = Find(psInside, pszEnd);
    if (p == NULL)
        return FALSE;

    psInside->pEnd = p;
    ps->p = p + lstrlenA(pszEnd);
    return TRUE;
}

/* The characters that XML writes in another way, in place. */
static void TakeOutEntities(WCHAR *psz)
{
    static const struct { const WCHAR *pszEntity; WCHAR ch; } c_aEntities[] = {
        { L"&lt;", L'<' }, { L"&gt;", L'>' }, { L"&quot;", L'"' }, { L"&apos;", L'\'' }, { L"&amp;", L'&' },
    };
    WCHAR *pszTo = psz;
    UINT i;

    while (*psz != L'\0')
    {
        WCHAR ch = *psz;
        int cch = 1;

        for (i = 0; ch == L'&' && i < ARRAYSIZE(c_aEntities); i++)
        {
            if (StrCmpNW(psz, c_aEntities[i].pszEntity, lstrlenW(c_aEntities[i].pszEntity)) != 0)
                continue;
            ch = c_aEntities[i].ch;
            cch = lstrlenW(c_aEntities[i].pszEntity);
            break;
        }
        *pszTo++ = ch;
        psz += cch;
    }
    *pszTo = L'\0';
}

/* The text of an element; FALSE if it is not there, is empty, too long or no text. */
static BOOL GetField(const STRETCH *psIn, const char *pszBegin, const char *pszEnd, WCHAR *pszOut, UINT cchOut)
{
    STRETCH sRest = *psIn;
    STRETCH sText;
    UINT cb;
    int cch;

    pszOut[0] = L'\0';
    if (!TakeNext(&sRest, pszBegin, pszEnd, &sText))
        return FALSE;

    cb = (UINT)(sText.pEnd - sText.p);
    if (cb == 0 || cb >= cchOut || Find(&sText, "<") != NULL)
        return FALSE;

    /* No more characters than bytes. */
    cch = MultiByteToWideChar(CP_UTF8, 0, sText.p, (int)cb, pszOut, (int)cchOut - 1);
    pszOut[max(0, cch)] = L'\0';
    TakeOutEntities(pszOut);
    return pszOut[0] != L'\0';
}

/* ---- How it is opened ---- */

/* It becomes a part of an address. */
static BOOL IsId(const WCHAR *psz)
{
    const WCHAR *pch;

    for (pch = psz; *pch != L'\0'; pch++)
    {
        if (!(*pch >= L'a' && *pch <= L'z') && !(*pch >= L'A' && *pch <= L'Z') && !(*pch >= L'0' && *pch <= L'9') &&
            *pch != L'-')
            return FALSE;
    }
    return pch != psz && pch - psz < ID_CCH;
}

/* The ids are parted by semicolons, in order of the alphabet. Returns what comes after the first of them. */
static const WCHAR *TakeId(const WCHAR *pszIds, WCHAR *pszOut)
{
    UINT cch = 0;

    while (pszIds[cch] != L'\0' && pszIds[cch] != L';')
        cch++;

    /* One that is too long is no id. */
    pszOut[0] = L'\0';
    if (cch < ID_CCH)
        Str_Copy(pszOut, cch + 1, pszIds);
    return pszIds[cch] == L';' ? pszIds + cch + 1 : pszIds + cch;
}

/*
 * How sure it is that this id opens the page itself. All those of a page are
 * given, and some are of a part of it or of another page that has the same
 * setting: for Sound the first one is "apps-volume", the mixer.
 */
static UINT RateId(const WCHAR *pszId, const WCHAR *pszIds, const WCHAR *pszPage)
{
    UINT cchId = (UINT)lstrlenW(pszId);
    UINT nRating = 0;
    WCHAR szOther[ID_CCH];
    const WCHAR *psz;

    /* "SettingsPageStorageSenseStorageOverview" has "storagesense" in its name. */
    if (cchId >= PAGE_LETTERS && StrStrIW(pszPage, pszId) != NULL)
        nRating += 1000;

    /* "sound" has "sound-devices" and "sound-properties" below it. */
    while (*pszIds != L'\0')
    {
        pszIds = TakeId(pszIds, szOther);
        if (StrCmpNIW(szOther, pszId, (int)cchId) == 0 && szOther[cchId] == L'-')
            nRating += 10;
    }

    /* A short one is rather a page than a part of one. */
    for (psz = pszId; *psz != L'\0' && *psz != L'-'; psz++)
        ;
    return nRating + (*psz == L'\0');
}

/* The first place that has ids; a setting can be on more than one page. */
static BOOL GetAddress(STRETCH sEntry, WCHAR *pszField, WCHAR *pszOut, UINT cchOut)
{
    WCHAR szPage[ID_CCH];
    WCHAR szId[ID_CCH];
    WCHAR szBest[ID_CCH];
    UINT nBest = 0;
    STRETCH sPath;
    const WCHAR *psz;

    while (TakeNext(&sEntry, "<Path>", "</Path>", &sPath))
    {
        if (!GetField(&sPath, "<PolicyIds>", "</PolicyIds>", pszField, FIELD_BYTES))
            continue;
        GetField(&sPath, "<PageID>", "</PageID>", szPage, ARRAYSIZE(szPage));

        szBest[0] = L'\0';
        for (psz = pszField; *psz != L'\0'; )
        {
            UINT nRating;

            psz = TakeId(psz, szId);
            if (!IsId(szId))
                continue;

            nRating = RateId(szId, pszField, szPage);
            if (szBest[0] != L'\0' && nRating <= nBest)
                continue;
            nBest = nRating;
            Str_Copy(szBest, ARRAYSIZE(szBest), szId);
        }

        if (szBest[0] == L'\0')
            continue;
        Str_Copy(pszOut, cchOut, APP_SETTINGS);
        Str_Cat(pszOut, cchOut, szBest);
        return TRUE;
    }
    return FALSE;
}

/* ---- One file ---- */

/* More than one element can hold such words; what does not fit is left out. */
static void AddWords(const STRETCH *psEntry, const char *pszBegin, const char *pszEnd, WORKPLACE *pw,
    PFNLOADWORDS pfnLoad)
{
    UINT cch = (UINT)lstrlenW(pw->szWords);

    if (!GetField(psEntry, pszBegin, pszEnd, pw->szField, ARRAYSIZE(pw->szField)) || cch + 2 >= SETTING_WORDS)
        return;

    if (cch > 0)
        pw->szWords[cch++] = L';';
    pw->szWords[cch] = L'\0';
    if (!pfnLoad(pw->szField, pw->szWords + cch, SETTING_WORDS - cch))
        pw->szWords[cch] = L'\0';
}

UINT SetModern_ReadText(SETLIST *psl, const char *pText, UINT cb, PFNLOADWORDS pfnLoad)
{
    WORKPLACE *pw = Mem_Alloc(sizeof(*pw));
    WCHAR szAddress[ID_CCH + 16];
    STRETCH sFile, sEntry;
    UINT cFound = 0;

    if (pw == NULL)
        return 0;

    sFile.p = pText;
    sFile.pEnd = pText + cb;
    while (TakeNext(&sFile, "<SearchableContent", "</SearchableContent>", &sEntry))
    {
        if (!GetAddress(sEntry, pw->szField, szAddress, ARRAYSIZE(szAddress)))
            continue;
        cFound++;

        if (!GetField(&sEntry, "<Description>", "</Description>", pw->szField, ARRAYSIZE(pw->szField)) ||
            !pfnLoad(pw->szField, pw->szName, ARRAYSIZE(pw->szName)))
            continue;
        StrTrimW(pw->szName, L" \t\r\n");

        /* Many are there twice, for two versions of Settings; to load words is what takes the time here. */
        if (SetList_Has(psl, pw->szName))
            continue;

        pw->szWords[0] = L'\0';
        AddWords(&sEntry, "<HighKeywords>", "</HighKeywords>", pw, pfnLoad);
        AddWords(&sEntry, "<Keywords>", "</Keywords>", pw, pfnLoad);
        SetList_Add(psl, pw->szName, pw->szWords, szAddress, NULL, 0);
    }

    Mem_Free(pw);
    return cFound;
}

/* ---- Of this Windows ---- */

typedef HRESULT (WINAPI *PFNLOADINDIRECT)(PCWSTR pszSource, PWSTR pszOut, UINT cchOut, void **ppvReserved);

/* Only what a package of Windows has the words for. "@" and the name of a DLL would load that one. */
static BOOL LoadWords(const WCHAR *pszName, WCHAR *pszOut, UINT cchOut)
{
    /* By name: Windows 2000 does not have it, and has no such file either. */
    PFNLOADINDIRECT pfn = (PFNLOADINDIRECT)(void *)GetProcAddress(GetModuleHandleW(L"shlwapi.dll"),
        "SHLoadIndirectString");

    pszOut[0] = L'\0';
    if (pszName[0] != L'@')
    {
        Str_Copy(pszOut, cchOut, pszName);
        return TRUE;
    }
    return pfn != NULL && StrCmpNW(pszName, L"@{", 2) == 0 && SUCCEEDED(pfn(pszName, pszOut, cchOut, NULL)) &&
        pszOut[0] != L'\0' && pszOut[0] != L'@';
}

static UINT ReadOne(SETLIST *psl, const WCHAR *pszPath)
{
    HANDLE hFile = CreateFileW(pszPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
        FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    DWORD cbHigh = 0, cb, cbRead = 0;
    UINT cFound = 0;
    char *pText = NULL;

    if (hFile == INVALID_HANDLE_VALUE)
        return 0;

    cb = GetFileSize(hFile, &cbHigh);
    if (cbHigh == 0 && cb > 0 && cb <= FILE_BYTES)
        pText = Mem_Alloc(cb);
    if (pText != NULL && ReadFile(hFile, pText, cb, &cbRead, NULL) && cbRead <= cb)
        cFound = SetModern_ReadText(psl, pText, cbRead, LoadWords);

    Mem_Free(pText);
    CloseHandle(hFile);
    return cFound;
}

void SetModern_Read(SETLIST *psl)
{
    WCHAR szFolder[MAX_PATH];
    WCHAR szPath[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;
    UINT cch = GetSystemWindowsDirectoryW(szFolder, ARRAYSIZE(szFolder));
    BOOL fFound = FALSE;

    if (cch == 0 || cch >= ARRAYSIZE(szFolder) ||
        !Path_Join(szFolder, ARRAYSIZE(szFolder), szFolder, L"ImmersiveControlPanel\\Settings") ||
        !Path_Join(szPath, ARRAYSIZE(szPath), szFolder, L"AllSystemSettings*.xml"))
        return;

    hFind = FindFirstFileW(szPath, &fd);
    if (hFind == INVALID_HANDLE_VALUE)
        return;

    do
    {
        if (Path_Join(szPath, ARRAYSIZE(szPath), szFolder, fd.cFileName))
            fFound = ReadOne(psl, szPath) > 0;
    }
    while (!fFound && FindNextFileW(hFind, &fd));
    FindClose(hFind);
}
