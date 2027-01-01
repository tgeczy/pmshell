/*
 * PATHVAR.C
 *   The folder of PMShell in PATH.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "pathvar.h"
#include "environ.h"
#include "settings.h"
#include "util.h"

static const WCHAR c_szKey[] = L"Environment";
static const WCHAR c_szPath[] = L"Path";

#define PATH_MOST   2047        /* older versions of Windows drop a longer one */
#define TELL_MS     100         /* for each window that does not answer at once */

/* Up to the semicolon or the end; one between quotes belongs to the name. */
static const WCHAR *FindEnd(const WCHAR *psz)
{
    BOOL fQuoted = FALSE;

    for (; *psz != L'\0' && (fQuoted || *psz != L';'); psz++)
    {
        if (*psz == L'"')
            fQuoted = !fQuoted;
    }
    return psz;
}

static BOOL IsFolder(const WCHAR *pszEntry, SIZE_T cch, const WCHAR *pszFolder)
{
    WCHAR szEntry[MAX_PATH];
    WCHAR szFolder[MAX_PATH];

    if (pszFolder == NULL || cch == 0 || cch >= ARRAYSIZE(szEntry))
        return FALSE;

    Str_Copy(szEntry, (UINT)cch + 1, pszEntry);
    StrTrimW(szEntry, L" \"");
    PathRemoveBackslashW(szEntry);
    Str_Copy(szFolder, ARRAYSIZE(szFolder), pszFolder);
    PathRemoveBackslashW(szFolder);
    return lstrcmpiW(szEntry, szFolder) == 0;
}

WCHAR *PathVar_Change(const WCHAR *pszPath, const WCHAR *pszOld, const WCHAR *pszNew, BOOL *pfAdded)
{
    UINT cchOut = (UINT)lstrlenW(pszPath) + (pszNew != NULL ? (UINT)lstrlenW(pszNew) : 0) + 2;
    WCHAR *pszOut = Mem_Alloc(cchOut * sizeof(WCHAR));
    const WCHAR *psz = pszPath;
    const WCHAR *pszEnd;
    BOOL fThere = FALSE;
    BOOL fFirst = TRUE;
    UINT cch = 0;

    *pfAdded = FALSE;
    if (pszOut == NULL)
        return NULL;

    while (*pszPath != L'\0')
    {
        pszEnd = FindEnd(psz);
        if (!IsFolder(psz, (SIZE_T)(pszEnd - psz), pszOld))
        {
            fThere = fThere || IsFolder(psz, (SIZE_T)(pszEnd - psz), pszNew);
            if (!fFirst)
                pszOut[cch++] = L';';
            CopyMemory(pszOut + cch, psz, (SIZE_T)((const BYTE *)pszEnd - (const BYTE *)psz));
            cch += (UINT)(pszEnd - psz);
            fFirst = FALSE;
        }
        else
            pszOld = NULL;      /* PMShell put in one; a second is the user's */
        if (*pszEnd == L'\0')
            break;
        psz = pszEnd + 1;
    }

    if (pszNew != NULL && !fThere)
    {
        if (cch > 0 && pszOut[cch - 1] != L';')
            Str_Cat(pszOut, cchOut, L";");
        Str_Cat(pszOut, cchOut, pszNew);
        *pfAdded = TRUE;
    }
    return pszOut;
}

/* As it is written there, with %USERPROFILE% and the like. NULL if it cannot be read: then it is not written either. */
static WCHAR *Read(HKEY hKey, DWORD *pdwType)
{
    WCHAR *pszPath;
    DWORD cb = 0;
    LONG lResult = RegQueryValueExW(hKey, c_szPath, NULL, pdwType, NULL, &cb);

    if (lResult == ERROR_FILE_NOT_FOUND)
    {
        *pdwType = REG_EXPAND_SZ;
        return Mem_Alloc(sizeof(WCHAR));
    }
    if (lResult != ERROR_SUCCESS || (*pdwType != REG_SZ && *pdwType != REG_EXPAND_SZ))
        return NULL;

    /* The registry does not promise a zero at the end; the memory has it. */
    pszPath = Mem_Alloc(cb + 2 * sizeof(WCHAR));
    if (pszPath != NULL && RegQueryValueExW(hKey, c_szPath, NULL, pdwType, (BYTE *)pszPath, &cb) != ERROR_SUCCESS)
    {
        Mem_Free(pszPath);
        pszPath = NULL;
    }
    return pszPath;
}

static BOOL Write(HKEY hKey, DWORD dwType, const WCHAR *pszPath)
{
    if (*pszPath == L'\0')
        return RegDeleteValueW(hKey, c_szPath) == ERROR_SUCCESS;

    return RegSetValueExW(hKey, c_szPath, 0, dwType, (const BYTE *)pszPath,
        (DWORD)(lstrlenW(pszPath) + 1) * sizeof(WCHAR)) == ERROR_SUCCESS;
}

/* The programs that are open start others with it from now on, and so does PMShell. */
static void Tell(void)
{
    DWORD_PTR dwAnswer;

    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)c_szKey, SMTO_ABORTIFHUNG, TELL_MS, &dwAnswer);
    Environ_Update();
}

BOOL PathVar_SetFolder(const WCHAR *pszFolder)
{
    WCHAR szOurs[MAX_PATH];
    WCHAR *pszNow;
    WCHAR *pszNew = NULL;
    DWORD dwType = 0;
    BOOL fAdded = FALSE;
    BOOL fDone = FALSE;
    HKEY hKey;

    /* If it has gone since, the user took it out, and it stays out. */
    Settings_GetPathFolder(szOurs, ARRAYSIZE(szOurs));
    if (lstrcmpiW(szOurs, pszFolder != NULL ? pszFolder : L"") == 0)
        return TRUE;

    /* These mean something else in there. */
    if (pszFolder != NULL && StrPBrkW(pszFolder, L";%") != NULL)
        pszFolder = NULL;

    if (RegCreateKeyExW(HKEY_CURRENT_USER, c_szKey, 0, NULL, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, NULL, &hKey, NULL) !=
        ERROR_SUCCESS)
        return FALSE;

    pszNow = Read(hKey, &dwType);
    if (pszNow != NULL)
    {
        if (pszFolder != NULL && lstrlenW(pszNow) + 1 + lstrlenW(pszFolder) > PATH_MOST)
            pszFolder = NULL;
        pszNew = PathVar_Change(pszNow, szOurs[0] != L'\0' ? szOurs : NULL, pszFolder, &fAdded);
    }
    if (pszNew != NULL)
    {
        BOOL fSame = lstrcmpW(pszNow, pszNew) == 0;

        fDone = fSame || Write(hKey, dwType, pszNew);
        if (fDone)
            Settings_SetPathFolder(fAdded ? pszFolder : NULL);
        if (fDone && !fSame)
            Tell();
    }

    Mem_Free(pszNew);
    Mem_Free(pszNow);
    RegCloseKey(hKey);
    return fDone;
}
