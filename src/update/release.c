/*
 * RELEASE.C
 *   Which release of PMShell is the newest one for this computer.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "json.h"
#include "release.h"
#include "util.h"

#define PART_MAX    1023    /* each of the three numbers has ten bits */

static const WCHAR c_szName[] = L"pmshell-";
static const WCHAR c_szNews[] = L"In short";     /* a heading in the notes */
static const WCHAR c_szDigest[] = L"sha256:";

DWORD Release_ParseVersion(const WCHAR *psz, const WCHAR *pszEnd)
{
    DWORD dwVersion = 0;
    int i;

    for (i = 0; i < 3; i++)
    {
        DWORD dwPart = 0;

        if (i > 0 && *psz++ != L'.')
            return 0;
        if (*psz < L'0' || *psz > L'9')
            return 0;
        for (; *psz >= L'0' && *psz <= L'9'; psz++)
        {
            dwPart = dwPart * 10 + (DWORD)(*psz - L'0');
            if (dwPart > PART_MAX)
                return 0;
        }
        dwVersion = dwVersion << 10 | dwPart;
    }

    return lstrcmpiW(psz, pszEnd) == 0 ? dwVersion : 0;
}

static void ReadDigest(const JSON *pjsAsset, WCHAR *pszOut)
{
    WCHAR szDigest[ARRAYSIZE(c_szDigest) + SHA256_CCH];

    if (Json_GetString(pjsAsset, "digest", szDigest, ARRAYSIZE(szDigest)) &&
        StrCmpNIW(szDigest, c_szDigest, ARRAYSIZE(c_szDigest) - 1) == 0 &&
        lstrlenW(szDigest) == ARRAYSIZE(c_szDigest) - 1 + SHA256_CCH - 1)
    {
        Str_Copy(pszOut, SHA256_CCH, szDigest + ARRAYSIZE(c_szDigest) - 1);
        CharLowerW(pszOut);
    }
}

/* FALSE for a file that is not our zip, or not all there yet. */
static BOOL ReadAsset(const JSON *pjsAsset, const WCHAR *pszEnd, RELEASE *pr)
{
    WCHAR szName[64];
    WCHAR szState[16];

    ZeroMemory(pr, sizeof(*pr));
    if (!Json_GetString(pjsAsset, "name", szName, ARRAYSIZE(szName)) ||
        StrCmpNIW(szName, c_szName, ARRAYSIZE(c_szName) - 1) != 0)
        return FALSE;

    pr->dwVersion = Release_ParseVersion(szName + ARRAYSIZE(c_szName) - 1, pszEnd);
    if (pr->dwVersion == 0)
        return FALSE;
    Str_Copy(pr->szVersion, min(ARRAYSIZE(pr->szVersion),
        (UINT)(lstrlenW(szName) - (ARRAYSIZE(c_szName) - 1) - lstrlenW(pszEnd) + 1)), szName + ARRAYSIZE(c_szName) - 1);

    if (Json_GetString(pjsAsset, "state", szState, ARRAYSIZE(szState)) && lstrcmpW(szState, L"uploaded") != 0)
        return FALSE;

    ReadDigest(pjsAsset, pr->szDigest);
    return Json_GetNumber(pjsAsset, "size", &pr->cbZip) && pr->cbZip > 0 &&
        Json_GetString(pjsAsset, "browser_download_url", pr->szUrl, ARRAYSIZE(pr->szUrl)) &&
        StrCmpNIW(pr->szUrl, RELEASE_DOWNLOADS, ARRAYSIZE(RELEASE_DOWNLOADS) - 1) == 0;
}

/* The latest zip of this kind in a release. FALSE if it has none, or is not published. */
static BOOL ReadRelease(const JSON *pjsRelease, const WCHAR *pszKind, RELEASE *pr)
{
    WCHAR szEnd[16];
    JSON jsAssets, jsAsset;
    RELEASE release;

    ZeroMemory(pr, sizeof(*pr));
    if (Json_IsTrue(pjsRelease, "draft") || !Json_GetMember(pjsRelease, "assets", &jsAssets))
        return FALSE;

    wnsprintfW(szEnd, ARRAYSIZE(szEnd), L"-%s.zip", pszKind);
    ZeroMemory(&jsAsset, sizeof(jsAsset));
    while (Json_NextElement(&jsAssets, &jsAsset))
    {
        if (ReadAsset(&jsAsset, szEnd, &release) && release.dwVersion > pr->dwVersion)
            *pr = release;
    }
    return pr->dwVersion != 0;
}

BOOL Release_FindNewest(const char *pchJson, DWORD cbJson, const WCHAR *pszKind, RELEASE *pr)
{
    JSON jsList, jsRelease;
    RELEASE release;

    ZeroMemory(pr, sizeof(*pr));
    ZeroMemory(&jsRelease, sizeof(jsRelease));
    if (!Json_Open(pchJson, cbJson, &jsList))
        return FALSE;

    /* The list is in the order they were made, which need not be that of the versions. */
    while (Json_NextElement(&jsList, &jsRelease))
    {
        if (ReadRelease(&jsRelease, pszKind, &release) && release.dwVersion > pr->dwVersion)
            *pr = release;
    }
    return pr->dwVersion != 0;
}

/* A line such as "## In short". */
static BOOL IsNewsHeading(const WCHAR *psz)
{
    while (*psz == L'#' || *psz == L' ')
        psz++;
    if (StrCmpNIW(psz, c_szNews, ARRAYSIZE(c_szNews) - 1) != 0)
        return FALSE;

    psz += ARRAYSIZE(c_szNews) - 1;
    while (*psz == L' ' || *psz == L'\r')
        psz++;
    return *psz == L'\n' || *psz == L'\0';
}

/* What stands under that heading, cut out of the notes; NULL if there is nothing. */
static WCHAR *CutNews(WCHAR *pszNotes)
{
    WCHAR *pszNews = NULL;
    WCHAR *pszLine = pszNotes;

    while (pszLine != NULL && *pszLine != L'\0')
    {
        WCHAR *pszEnd = StrChrW(pszLine, L'\n');
        WCHAR *pszNext = pszEnd != NULL ? pszEnd + 1 : NULL;

        if (*pszLine == L'#' && pszNews != NULL)
            *pszLine = L'\0';
        else if (*pszLine == L'#' && IsNewsHeading(pszLine))
            pszNews = pszNext;
        pszLine = *pszLine != L'\0' ? pszNext : NULL;
    }

    if (pszNews != NULL)
        StrTrimW(pszNews, L" \r\n");
    return pszNews != NULL && pszNews[0] != L'\0' ? pszNews : NULL;
}

void Release_GetNews(const char *pchJson, DWORD cbJson, const WCHAR *pszKind, DWORD dwVersion,
    WCHAR *pszOut, UINT cchOut)
{
    JSON jsList, jsRelease, jsNotes;
    RELEASE release;

    pszOut[0] = L'\0';
    ZeroMemory(&jsRelease, sizeof(jsRelease));
    if (!Json_Open(pchJson, cbJson, &jsList))
        return;

    while (Json_NextElement(&jsList, &jsRelease))
    {
        WCHAR *pszNotes;
        WCHAR *pszNews;
        UINT cch;

        if (!ReadRelease(&jsRelease, pszKind, &release) || release.dwVersion <= dwVersion ||
            !Json_GetMember(&jsRelease, "body", &jsNotes))
            continue;

        /* It never has more characters than bytes. */
        cch = (UINT)(jsNotes.pchEnd - jsNotes.pch) + 1;
        pszNotes = Mem_Alloc(cch * sizeof(WCHAR));
        if (pszNotes == NULL)
            return;
        if (Json_GetString(&jsRelease, "body", pszNotes, cch) && (pszNews = CutNews(pszNotes)) != NULL)
        {
            StrCatBuffW(pszOut, pszOut[0] != L'\0' ? L"\n\nPMShell " : L"PMShell ", (int)cchOut);
            StrCatBuffW(pszOut, release.szVersion, (int)cchOut);
            StrCatBuffW(pszOut, L"\n", (int)cchOut);
            StrCatBuffW(pszOut, pszNews, (int)cchOut);
        }
        Mem_Free(pszNotes);
    }
}

BOOL Release_IsNews(const RELEASE *pr, DWORD dwVersion, const WCHAR *pszDigest)
{
    if (pr->dwVersion != dwVersion)
        return pr->dwVersion > dwVersion;

    return pszDigest[0] != L'\0' && pr->szDigest[0] != L'\0' && lstrcmpiW(pr->szDigest, pszDigest) != 0;
}
