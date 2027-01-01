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

/* "Group3"="Games": without its group Program Manager would complain of it at every start. */
static void DeleteLine(const WCHAR *pszGroup)
{
    WCHAR szName[64], szValue[MAX_PATH];
    HKEY hKey;
    DWORD i;

    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Program Manager\\UNICODE Groups",
        0, KEY_QUERY_VALUE | KEY_SET_VALUE, &hKey) != ERROR_SUCCESS)
        return;
    for (i = 0; ; i++)
    {
        DWORD cchName = ARRAYSIZE(szName), dwType, cb = sizeof(szValue) - sizeof(WCHAR);
        LONG lResult;

        ZeroMemory(szValue, sizeof(szValue));       /* it need not end with a zero */
        lResult = RegEnumValueW(hKey, i, szName, &cchName, NULL, &dwType, (BYTE *)szValue, &cb);
        if (lResult == ERROR_MORE_DATA)
            continue;
        if (lResult != ERROR_SUCCESS)
            break;
        if (dwType == REG_SZ && lstrcmpiW(szValue, pszGroup) == 0)
        {
            RegDeleteValueW(hKey, szName);
            break;
        }
    }
    RegCloseKey(hKey);
}

BOOL GroupReg_Delete(const WCHAR *pszGroup, const BYTE *pb, UINT cb)
{
    HKEY hKey;
    BYTE *pbNow;
    UINT cbNow;
    BOOL fDone;

    if (pszGroup[0] == L'\0' || StrChrW(pszGroup, L'\\') != NULL ||
        RegOpenKeyExW(HKEY_CURRENT_USER, L"UNICODE Program Groups", 0, KEY_READ | KEY_WRITE, &hKey) != ERROR_SUCCESS)
        return FALSE;

    pbNow = ReadValue(hKey, pszGroup, &cbNow);
    fDone = pbNow != NULL && cbNow == cb && StrCmpNA((const char *)pb, (const char *)pbNow, 4) == 0;
    while (fDone && cbNow-- > 0)
        fDone = pbNow[cbNow] == pb[cbNow];

    /* One with keys below it is not one of Program Manager, and Windows refuses. */
    fDone = fDone && RegDeleteKeyW(hKey, pszGroup) == ERROR_SUCCESS;
    Mem_Free(pbNow);
    RegCloseKey(hKey);
    if (fDone)
        DeleteLine(pszGroup);
    return fDone;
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
