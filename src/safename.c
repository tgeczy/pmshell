/*
 * SAFENAME.C
 *   Names for files, out of names from elsewhere.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "safename.h"

#include <shlwapi.h>

static BOOL IsDevice(const WCHAR *psz)
{
    static const WCHAR *const c_apsz[] = { L"CON", L"PRN", L"AUX", L"NUL", L"CONIN$", L"CONOUT$", L"CLOCK$" };
    int i, cch = StrCSpnW(psz, L". ");

    for (i = 0; i < (int)ARRAYSIZE(c_apsz); i++)
        if (cch == lstrlenW(c_apsz[i]) && StrCmpNIW(psz, c_apsz[i], cch) == 0)
            return TRUE;
    return cch == 4 && (StrCmpNIW(psz, L"COM", 3) == 0 || StrCmpNIW(psz, L"LPT", 3) == 0);
}

void SafeName_Make(WCHAR *pszName, UINT cch)
{
    WCHAR *psz;
    int cchName = lstrlenW(pszName), i;

    for (psz = pszName; *psz != L'\0'; psz++)
        if (*psz < L' ' || StrChrW(L"\\/:*?\"<>|", *psz) != NULL)
            *psz = L'_';

    /* Windows drops these at the end; "." and ".." are nothing but them. */
    for (i = cchName; i > 0 && (pszName[i - 1] == L'.' || pszName[i - 1] == L' '); i--)
        pszName[i - 1] = L'_';

    if (IsDevice(pszName) && (UINT)cchName + 1 < cch)
    {
        MoveMemory(pszName + 1, pszName, (cchName + 1) * sizeof(WCHAR));
        pszName[0] = L'_';
    }
}
