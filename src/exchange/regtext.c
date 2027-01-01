/*
 * REGTEXT.C
 *   Takes the old groups out of a .reg file.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "regtext.h"
#include "util.h"

static const char c_szOld[] = "REGEDIT4";
static const WCHAR c_szNew[] = L"Windows Registry Editor";

static BOOL IsWide(const BYTE *pb, UINT cb)
{
    return cb >= 2 && pb[0] == 0xFF && pb[1] == 0xFE;
}

BOOL RegText_IsOne(const BYTE *pb, UINT cb)
{
    if (IsWide(pb, cb))
        return cb >= 2 + sizeof(c_szNew) && StrCmpNW((const WCHAR *)(pb + 2), c_szNew, ARRAYSIZE(c_szNew) - 1) == 0;
    return cb >= sizeof(c_szOld) && StrCmpNA((const char *)pb, c_szOld, sizeof(c_szOld) - 1) == 0;
}

/* All of it, with a zero at the end. */
static WCHAR *ToWide(const BYTE *pb, UINT cb)
{
    WCHAR *psz;
    int cch;

    if (IsWide(pb, cb))
    {
        psz = Mem_Alloc(cb + sizeof(WCHAR));
        if (psz != NULL)
            CopyMemory(psz, pb + 2, (cb - 2) & ~1u);
        return psz;
    }
    cch = MultiByteToWideChar(CP_ACP, 0, (const char *)pb, (int)cb, NULL, 0);
    psz = cch > 0 ? Mem_Alloc(((SIZE_T)cch + 1) * sizeof(WCHAR)) : NULL;
    if (psz != NULL)
        MultiByteToWideChar(CP_ACP, 0, (const char *)pb, (int)cb, psz, cch);
    return psz;
}

/* The name of the group if this is the key of one, or NULL. */
static const WCHAR *GroupOfKey(const WCHAR *pszKey, BOOL *pfShared)
{
    static const struct { const WCHAR *psz; BOOL fShared; } c_a[] = {
        { L"HKEY_CURRENT_USER\\UNICODE Program Groups\\", FALSE },
        { L"HKEY_CURRENT_USER\\Program Groups\\", FALSE },
        { L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Program Groups\\", TRUE },
    };
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_a); i++)
    {
        int cch = lstrlenW(c_a[i].psz);

        if (StrCmpNIW(pszKey, c_a[i].psz, cch) != 0)
            continue;
        *pfShared = c_a[i].fShared;
        return pszKey[cch] != L'\0' && StrChrW(pszKey + cch, L'\\') == NULL ? pszKey + cch : NULL;
    }
    return NULL;
}

static int Digit(WCHAR ch)
{
    if (ch >= L'0' && ch <= L'9')
        return ch - L'0';
    ch |= 0x20;
    return ch >= L'a' && ch <= L'f' ? ch - L'a' + 10 : -1;
}

/*
 * 50,4d,55,... over as many lines as end in a backslash. NULL if there is
 * anything else in it, or no memory; *ppszEnd is where it has stopped.
 */
static BYTE *ReadHex(const WCHAR *psz, UINT *pcb, const WCHAR **ppszEnd)
{
    const WCHAR *pszAt = psz;
    UINT cb = 1, i = 0;
    BOOL fGood = FALSE;
    BYTE *pb;

    while (*pszAt != L'\0' && (Digit(*pszAt) >= 0 || StrChrW(L", \t\\\r\n", *pszAt) != NULL))
        cb += *pszAt++ == L',' ? 1 : 0;
    pb = Mem_Alloc(cb);

    while (pb != NULL)
    {
        while (*psz == L' ' || *psz == L'\t')
            psz++;
        if (Digit(psz[0]) < 0 || Digit(psz[1]) < 0 || i == cb)
            break;
        pb[i++] = (BYTE)(Digit(psz[0]) << 4 | Digit(psz[1]));
        psz += 2;
        if (*psz != L',')
        {
            fGood = *psz == L'\0' || *psz == L'\r' || *psz == L'\n';
            break;
        }
        psz++;
        while (*psz == L' ' || *psz == L'\t')
            psz++;
        if (*psz == L'\\')
            for (psz++; *psz == L'\r' || *psz == L'\n'; )
                psz++;
    }

    *ppszEnd = psz;
    *pcb = i;
    if (!fGood)
    {
        Mem_Free(pb);
        pb = NULL;
    }
    return pb;
}

BOOL RegText_AddGroups(GROUPSOURCE *ps, const BYTE *pb, UINT cb)
{
    WCHAR *pszAll = ToWide(pb, cb), *psz = pszAll;
    WCHAR szGroup[MAX_PATH] = L"";          /* the one whose contents have not come yet */
    BOOL fShared = FALSE, fDone = pszAll != NULL;
    UINT cbValue;

    while (fDone && *psz != L'\0')
    {
        int cch = StrCSpnW(psz, L"\r\n");

        if (psz[0] == L'[')
        {
            WCHAR szKey[2 * MAX_PATH], *pszEnd;
            const WCHAR *pszGroup;

            if (szGroup[0] != L'\0')
                fDone = GroupSource_AddBytes(ps, szGroup, NULL, 0, fShared);
            szGroup[0] = L'\0';

            /* Up to the last bracket: a name may have some of its own. */
            Str_Copy(szKey, (UINT)min((UINT)cch, ARRAYSIZE(szKey)), psz + 1);
            pszEnd = StrRChrW(szKey, NULL, L']');
            if (pszEnd != NULL)
                *pszEnd = L'\0';
            pszGroup = GroupOfKey(szKey, &fShared);
            if (pszGroup != NULL)
                Str_Copy(szGroup, ARRAYSIZE(szGroup), pszGroup);
        }
        else if (szGroup[0] != L'\0' && StrCmpNIW(psz, L"@=hex:", 6) == 0)
        {
            const WCHAR *pszEnd;
            BYTE *pbValue = ReadHex(psz + 6, &cbValue, &pszEnd);

            fDone = GroupSource_AddBytes(ps, szGroup, pbValue, pbValue != NULL ? cbValue : 0, fShared);
            szGroup[0] = L'\0';
            psz += pszEnd - psz;
            cch = StrCSpnW(psz, L"\r\n");
        }
        psz += cch;
        while (*psz == L'\r' || *psz == L'\n')
            psz++;
    }
    if (fDone && szGroup[0] != L'\0')
        fDone = GroupSource_AddBytes(ps, szGroup, NULL, 0, fShared);
    Mem_Free(pszAll);
    return fDone;
}

/* ---- Writing ---- */

typedef struct REGOUT {
    HANDLE hFile;
    BOOL   fWide;
    BOOL   fGood;
} REGOUT;

static void Put(REGOUT *po, const WCHAR *psz)
{
    char sz[1024];
    DWORD cb, cbDone = 0;

    if (po->fWide)
        po->fGood &= WriteFile(po->hFile, psz, lstrlenW(psz) * sizeof(WCHAR), &cbDone, NULL);
    else
    {
        cb = (DWORD)WideCharToMultiByte(CP_ACP, 0, psz, -1, sz, sizeof(sz), NULL, NULL);
        po->fGood &= cb > 0 && WriteFile(po->hFile, sz, cb - 1, &cbDone, NULL);
    }
}

static BOOL IsPlain(const WCHAR *psz)
{
    while (*psz >= L' ' && *psz < 0x7F)
        psz++;
    return *psz == L'\0';
}

/* 25 bytes on a line, as regedit does it. */
static void PutHex(REGOUT *po, const BYTE *pb, UINT cb)
{
    static const WCHAR c_szDigits[] = L"0123456789abcdef";
    WCHAR szLine[3 * 25 + 8], *psz = szLine;
    UINT i;

    Put(po, L"@=hex:");
    for (i = 0; i < cb; i++)
    {
        *psz++ = c_szDigits[pb[i] >> 4];
        *psz++ = c_szDigits[pb[i] & 15];
        if (i + 1 < cb)
            *psz++ = L',';
        if (i % 25 == 24 || i + 1 == cb)
        {
            *psz = L'\0';
            Put(po, szLine);
            Put(po, i + 1 < cb ? L"\\\r\n  " : L"\r\n\r\n");
            psz = szLine;
        }
    }
}

BOOL RegText_Write(const WCHAR *pszFile, const REGGROUP *pGroups, UINT cGroups, UINT uNumber)
{
    WCHAR sz[2 * MAX_PATH];
    REGOUT out;
    UINT i;

    out.hFile = CreateFileW(pszFile, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (out.hFile == INVALID_HANDLE_VALUE)
        return FALSE;
    out.fGood = TRUE;

    /* The old form is read by Windows NT 4 as well, but its letters are those of the computer. */
    out.fWide = FALSE;
    for (i = 0; i < cGroups; i++)
        out.fWide |= !IsPlain(pGroups[i].szName);
    Put(&out, out.fWide ? L"\xFEFFWindows Registry Editor Version 5.00\r\n\r\n" : L"REGEDIT4\r\n\r\n");

    for (i = 0; i < cGroups; i++)
    {
        wnsprintfW(sz, ARRAYSIZE(sz), L"[HKEY_CURRENT_USER\\UNICODE Program Groups\\%s]\r\n", pGroups[i].szName);
        Put(&out, sz);
        PutHex(&out, pGroups[i].pb, pGroups[i].cb);
    }
    Put(&out, L"[HKEY_CURRENT_USER\\Software\\Microsoft\\Windows NT\\CurrentVersion\\Program Manager\\UNICODE Groups]\r\n");
    for (i = 0; i < cGroups; i++)
    {
        /* No name of a folder has a quote or a backslash in it. */
        wnsprintfW(sz, ARRAYSIZE(sz), L"\"Group%u\"=\"%s\"\r\n", uNumber + i, pGroups[i].szName);
        Put(&out, sz);
    }
    Put(&out, L"\r\n");
    CloseHandle(out.hFile);
    if (!out.fGood)
        DeleteFileW(pszFile);
    return out.fGood;
}
