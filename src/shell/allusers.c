/*
 * ALLUSERS.C
 *   PMShell as the shell of every account on this computer.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "allusers.h"
#include "logon.h"
#include "rights.h"
#include "util.h"

static const WCHAR c_szOurs[] = L"SOFTWARE\\PMShell";
static const WCHAR c_szForAll[] = L"ShellForAllUsers";
static const WCHAR c_szProfiles[] = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\ProfileList";
static const WCHAR c_szWinlogon[] = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon";
static const WCHAR c_szShell[] = L"Shell";

/* Where the registry of someone who is not signed in is shown for the moment. */
static const WCHAR c_szGuest[] = L"PMShell-one-account";

/* Those of people. The others belong to Windows itself. */
static const WCHAR *const c_apszPeople[] = { L"S-1-5-21-", L"S-1-12-1-" };

/* A 32-bit PMShell is to see the same as a 64-bit one. */
#define VIEW    KEY_WOW64_64KEY

static LONG ReadText(HKEY hKey, const WCHAR *pszName, WCHAR *pszOut, UINT cchOut)
{
    DWORD cb = (cchOut - 1) * sizeof(WCHAR);
    DWORD dwType = 0;
    LONG lResult;

    ZeroMemory(pszOut, cchOut * sizeof(WCHAR));
    lResult = RegQueryValueExW(hKey, pszName, NULL, &dwType, (BYTE *)pszOut, &cb);
    if (lResult == ERROR_SUCCESS && dwType != REG_SZ && dwType != REG_EXPAND_SZ)
        lResult = ERROR_INVALID_DATA;
    if (lResult != ERROR_SUCCESS)
        pszOut[0] = L'\0';
    return lResult;
}

static BOOL WriteText(HKEY hKey, const WCHAR *pszName, const WCHAR *pszText)
{
    return RegSetValueExW(hKey, pszName, 0, REG_SZ, (const BYTE *)pszText,
        (DWORD)(lstrlenW(pszText) + 1) * sizeof(WCHAR)) == ERROR_SUCCESS;
}

BOOL AllUsers_GetShell(WCHAR *pszCommand, UINT cchCommand)
{
    HKEY hKey;

    pszCommand[0] = L'\0';
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, c_szOurs, 0, KEY_QUERY_VALUE | VIEW, &hKey) != ERROR_SUCCESS)
        return FALSE;
    ReadText(hKey, c_szForAll, pszCommand, cchCommand);
    RegCloseKey(hKey);
    return pszCommand[0] != L'\0';
}

/* What F3 shows, and what the next PMShell knows of it. */
static BOOL Note(const WCHAR *pszCommand)
{
    HKEY hKey;
    BOOL fDone;

    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, c_szOurs, 0, NULL, 0, KEY_SET_VALUE | VIEW, NULL, &hKey, NULL) != ERROR_SUCCESS)
        return FALSE;
    if (pszCommand != NULL)
        fDone = WriteText(hKey, c_szForAll, pszCommand);
    else
    {
        LONG lResult = RegDeleteValueW(hKey, c_szForAll);

        fDone = lResult == ERROR_SUCCESS || lResult == ERROR_FILE_NOT_FOUND;
    }
    RegCloseKey(hKey);
    return fDone;
}

/* One account, whose part of the registry is under this key. */
static BOOL SetIn(HKEY hUser, const WCHAR *pszCommand)
{
    WCHAR szNow[MAX_PATH + 16];
    BOOL fDone = TRUE;
    BOOL fOurs;
    HKEY hKey;

    if (RegCreateKeyExW(hUser, c_szWinlogon, 0, NULL, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, NULL, &hKey, NULL) != ERROR_SUCCESS)
        return FALSE;

    ReadText(hKey, c_szShell, szNow, ARRAYSIZE(szNow));
    fOurs = StrStrIW(szNow, LOGON_SHELLSWITCH) != NULL;
    if (pszCommand == NULL)
        fDone = !fOurs || RegDeleteValueW(hKey, c_szShell) == ERROR_SUCCESS;
    else if (fOurs || szNow[0] == L'\0' || StrStrIW(szNow, L"explorer.exe") != NULL)
        fDone = WriteText(hKey, c_szShell, pszCommand);

    RegFlushKey(hKey);
    RegCloseKey(hKey);
    return fDone;
}

/* The same for someone who is not signed in: their part is a file. */
static BOOL SetInFile(const WCHAR *pszFolder, const WCHAR *pszCommand)
{
    WCHAR szFolder[MAX_PATH];
    WCHAR szFile[MAX_PATH];
    HKEY hUser;
    BOOL fDone = FALSE;

    if (ExpandEnvironmentStringsW(pszFolder, szFolder, ARRAYSIZE(szFolder)) > ARRAYSIZE(szFolder) ||
        !Path_Join(szFile, ARRAYSIZE(szFile), szFolder, L"NTUSER.DAT"))
        return FALSE;

    /* An account that was deleted, and only its entry is left. */
    if (GetFileAttributesW(szFile) == INVALID_FILE_ATTRIBUTES)
        return TRUE;

    if (RegLoadKeyW(HKEY_USERS, c_szGuest, szFile) != ERROR_SUCCESS)
        return FALSE;
    if (RegOpenKeyExW(HKEY_USERS, c_szGuest, 0, KEY_READ, &hUser) == ERROR_SUCCESS)
    {
        fDone = SetIn(hUser, pszCommand);
        RegCloseKey(hUser);
    }
    return RegUnLoadKeyW(HKEY_USERS, c_szGuest) == ERROR_SUCCESS && fDone;
}

static BOOL IsPerson(const WCHAR *pszSid)
{
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_apszPeople); i++)
    {
        if (StrCmpNIW(pszSid, c_apszPeople[i], lstrlenW(c_apszPeople[i])) == 0)
            return TRUE;
    }
    return FALSE;
}

static BOOL SetForPerson(HKEY hProfiles, const WCHAR *pszSid, const WCHAR *pszCommand)
{
    WCHAR szFolder[MAX_PATH];
    BOOL fDone = FALSE;
    HKEY hKey;

    if (RegOpenKeyExW(HKEY_USERS, pszSid, 0, KEY_READ, &hKey) == ERROR_SUCCESS)
        fDone = SetIn(hKey, pszCommand);
    else if (RegOpenKeyExW(hProfiles, pszSid, 0, KEY_QUERY_VALUE | VIEW, &hKey) == ERROR_SUCCESS)
        fDone = ReadText(hKey, L"ProfileImagePath", szFolder, ARRAYSIZE(szFolder)) == ERROR_SUCCESS &&
            SetInFile(szFolder, pszCommand);
    else
        return FALSE;

    RegCloseKey(hKey);
    return fDone;
}

/* What a new account is made from. Its name in the registry is another one on Windows XP. */
static BOOL SetForNewOnes(HKEY hProfiles, const WCHAR *pszCommand)
{
    WCHAR szFolder[MAX_PATH];
    WCHAR szAll[MAX_PATH];
    WCHAR szName[MAX_PATH];

    if (ReadText(hProfiles, L"Default", szFolder, ARRAYSIZE(szFolder)) == ERROR_SUCCESS)
        return SetInFile(szFolder, pszCommand);

    return ReadText(hProfiles, L"ProfilesDirectory", szAll, ARRAYSIZE(szAll)) == ERROR_SUCCESS &&
        ReadText(hProfiles, L"DefaultUserProfile", szName, ARRAYSIZE(szName)) == ERROR_SUCCESS &&
        Path_Join(szFolder, ARRAYSIZE(szFolder), szAll, szName) && SetInFile(szFolder, pszCommand);
}

BOOL AllUsers_SetShell(const WCHAR *pszCommand)
{
    WCHAR szSid[128];
    HKEY hProfiles;
    BOOL fAll;
    DWORD i;

    Rights_Enable(SE_BACKUP_NAME);
    Rights_Enable(SE_RESTORE_NAME);
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, c_szProfiles, 0, KEY_READ | VIEW, &hProfiles) != ERROR_SUCCESS)
        return FALSE;

    /* The note first: if one account fails, F3 still shows that there is something to take back. */
    fAll = pszCommand == NULL || Note(pszCommand);
    if (fAll)
    {
        fAll = SetForNewOnes(hProfiles, pszCommand);
        for (i = 0; RegEnumKeyW(hProfiles, i, szSid, ARRAYSIZE(szSid)) == ERROR_SUCCESS; i++)
        {
            if (IsPerson(szSid) && !SetForPerson(hProfiles, szSid, pszCommand))
                fAll = FALSE;
        }
        if (pszCommand == NULL && fAll)
            fAll = Note(NULL);
    }
    RegCloseKey(hProfiles);
    return fAll;
}
