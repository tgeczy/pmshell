/*
 * GROUPREG.C
 *   Reads the groups of Windows NT out of the registry.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "groupreg.h"
#include "sysint.h"
#include "util.h"

#define VALUE_MOST      0x100000

HKEY GroupReg_Open(BOOL fShared)
{
    HKEY hKey;

    if (RegOpenKeyExW(fShared ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER,
        fShared ? L"SOFTWARE\\Program Groups" : L"UNICODE Program Groups", 0,
        KEY_READ | (fShared ? KEY_WOW64_64KEY : 0), &hKey) != ERROR_SUCCESS)
        return NULL;
    return hKey;
}

/* The bytes of one group; NULL if it has none. */
static BYTE *ReadValue(HKEY hKey, const WCHAR *pszGroup, UINT *pcb)
{
    HKEY hGroup;
    DWORD dwType, cb = 0;
    BYTE *pb = NULL;

    *pcb = 0;
    if (RegOpenKeyExW(hKey, pszGroup, 0, KEY_READ, &hGroup) != ERROR_SUCCESS)
        return NULL;
    if (RegQueryValueExW(hGroup, NULL, NULL, &dwType, NULL, &cb) == ERROR_SUCCESS && dwType == REG_BINARY &&
        cb > 0 && cb <= VALUE_MOST)
        pb = Mem_Alloc(cb);

    /* It may be another one by now: what has come is what counts. */
    if (pb != NULL && (RegQueryValueExW(hGroup, NULL, NULL, &dwType, pb, &cb) != ERROR_SUCCESS || dwType != REG_BINARY))
    {
        Mem_Free(pb);
        pb = NULL;
    }
    RegCloseKey(hGroup);
    *pcb = pb != NULL ? cb : 0;
    return pb;
}

BOOL GroupReg_AddGroups(GROUPSOURCE *ps)
{
    WCHAR szGroup[MAX_PATH];
    BOOL fShared, fDone = TRUE;

    for (fShared = FALSE; fDone && fShared <= TRUE; fShared++)
    {
        HKEY hKey = g_sysint.OpenOldGroups(fShared);
        DWORD i, cch = ARRAYSIZE(szGroup);

        for (i = 0; fDone && hKey != NULL &&
            RegEnumKeyExW(hKey, i, szGroup, &cch, NULL, NULL, NULL, NULL) == ERROR_SUCCESS; i++, cch = ARRAYSIZE(szGroup))
        {
            UINT cb;
            BYTE *pb = ReadValue(hKey, szGroup, &cb);

            fDone = GroupSource_AddBytes(ps, szGroup, pb, cb, fShared);
        }
        if (hKey != NULL)
            RegCloseKey(hKey);
    }
    return fDone;
}
