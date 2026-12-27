/*
 * ENVIRON.C
 *   The variables that programs are started with.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "environ.h"
#include "util.h"

#define NAME_CCH    256

typedef BOOL (WINAPI *CREATEBLOCKPROC)(void **ppBlock, HANDLE hToken, BOOL fInherit);
typedef BOOL (WINAPI *DESTROYBLOCKPROC)(void *pBlock);

static WCHAR *s_pszzLast;       /* as they were when last read */

/* Splits "Name=Value"; FALSE for what is no variable of the user's, such as "=C:=C:\\Folder". */
static BOOL GetName(const WCHAR *pszEntry, WCHAR *pszName, const WCHAR **ppszValue)
{
    const WCHAR *pszEnd = StrChrW(pszEntry, L'=');

    if (pszEnd == NULL || pszEnd == pszEntry || pszEnd - pszEntry >= NAME_CCH)
        return FALSE;

    Str_Copy(pszName, (UINT)(pszEnd - pszEntry) + 1, pszEntry);
    *ppszValue = pszEnd + 1;
    return TRUE;
}

static const WCHAR *Find(const WCHAR *pszzBlock, const WCHAR *pszName)
{
    WCHAR szName[NAME_CCH];
    const WCHAR *pszValue;

    for (; *pszzBlock != L'\0'; pszzBlock += lstrlenW(pszzBlock) + 1)
    {
        if (GetName(pszzBlock, szName, &pszValue) && lstrcmpiW(szName, pszName) == 0)
            return pszValue;
    }

    return NULL;
}

void Environ_Apply(const WCHAR *pszzBefore, const WCHAR *pszzNow)
{
    WCHAR szName[NAME_CCH];
    const WCHAR *pszValue;
    const WCHAR *pszOld;
    const WCHAR *psz;

    for (psz = pszzNow; *psz != L'\0'; psz += lstrlenW(psz) + 1)
    {
        if (!GetName(psz, szName, &pszValue))
            continue;

        pszOld = Find(pszzBefore, szName);
        if (pszOld == NULL || lstrcmpW(pszOld, pszValue) != 0)
            SetEnvironmentVariableW(szName, pszValue);
    }

    for (psz = pszzBefore; *psz != L'\0'; psz += lstrlenW(psz) + 1)
    {
        if (GetName(psz, szName, &pszValue) && Find(pszzNow, szName) == NULL)
            SetEnvironmentVariableW(szName, NULL);
    }
}

void Environ_Update(void)
{
    HMODULE hUserEnv = LoadLibraryW(L"userenv.dll");
    CREATEBLOCKPROC pfnCreate = hUserEnv ? (CREATEBLOCKPROC)(void *)GetProcAddress(hUserEnv, "CreateEnvironmentBlock") : NULL;
    DESTROYBLOCKPROC pfnDestroy = hUserEnv ? (DESTROYBLOCKPROC)(void *)GetProcAddress(hUserEnv, "DestroyEnvironmentBlock") : NULL;
    HANDLE hToken = NULL;
    void *pBlock = NULL;

    /* The library stays loaded: the block that is kept is its own. */
    if (pfnCreate == NULL || pfnDestroy == NULL ||
        !OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY | TOKEN_DUPLICATE, &hToken))
        return;

    if (pfnCreate(&pBlock, hToken, FALSE) && pBlock != NULL)
    {
        if (s_pszzLast != NULL)
        {
            Environ_Apply(s_pszzLast, (const WCHAR *)pBlock);
            pfnDestroy(s_pszzLast);
        }
        s_pszzLast = (WCHAR *)pBlock;
    }

    CloseHandle(hToken);
}
