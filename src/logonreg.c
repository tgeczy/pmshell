/*
 * LOGONREG.C
 *   What the registry holds about signing in.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "logonreg.h"
#include "util.h"

#define COMMAND_MAX     1024

static const WCHAR c_szWinlogon[] = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon";
static const WCHAR c_szShell[] = L"Shell";
static const WCHAR c_szRun[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const WCHAR c_szApproved[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\";

/* The Run keys, and where Task Manager notes which of their programs are off. */
static const struct {
    BOOL         fMachine;
    REGSAM       samView;
    const WCHAR *pszApproved;
} c_aRunKeys[] = {
    { TRUE,  KEY_WOW64_64KEY, L"Run" },
    { TRUE,  KEY_WOW64_32KEY, L"Run32" },
    { FALSE, 0,               L"Run" },
};

/* Explorer's marks for the Run keys and for the Startup folders, under the number of the session. */
static const WCHAR c_szSessions[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\SessionInfo";
static const WCHAR *const c_apszMarks[] = { L"RunStuffHasBeenRun", L"StartupHasBeenRun" };

static HKEY Hive(BOOL fMachine)
{
    return fMachine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
}

/* ---- The shell ---- */

BOOL LogonReg_GetShell(WCHAR *pszOut, UINT cchOut)
{
    DWORD cb = cchOut * sizeof(WCHAR);

    pszOut[0] = L'\0';
    return SHGetValueW(HKEY_CURRENT_USER, c_szWinlogon, c_szShell, NULL, pszOut, &cb) == ERROR_SUCCESS &&
        pszOut[0] != L'\0';
}

BOOL LogonReg_SetShell(const WCHAR *pszCommand)
{
    HKEY hKey;
    LONG lResult = pszCommand != NULL ?
        RegCreateKeyExW(HKEY_CURRENT_USER, c_szWinlogon, 0, NULL, 0, KEY_SET_VALUE | KEY_QUERY_VALUE, NULL, &hKey, NULL) :
        RegOpenKeyExW(HKEY_CURRENT_USER, c_szWinlogon, 0, KEY_SET_VALUE | KEY_QUERY_VALUE, &hKey);

    if (lResult != ERROR_SUCCESS)
        return pszCommand == NULL && lResult == ERROR_FILE_NOT_FOUND;

    if (pszCommand != NULL)
        lResult = RegSetValueExW(hKey, c_szShell, 0, REG_SZ, (const BYTE *)pszCommand,
            (DWORD)(lstrlenW(pszCommand) + 1) * sizeof(WCHAR));
    else
        lResult = RegDeleteValueW(hKey, c_szShell);

    /* On disk now: this has to hold even if the computer is switched off next. It needs the right to read. */
    RegFlushKey(hKey);
    RegCloseKey(hKey);
    return lResult == ERROR_SUCCESS || (pszCommand == NULL && lResult == ERROR_FILE_NOT_FOUND);
}

/* ---- What starts with Windows ---- */

/* Task Manager keeps a few bytes for each program; the first is odd when it is off. */
static BOOL IsOn(BOOL fMachine, const WCHAR *pszList, const WCHAR *pszName)
{
    WCHAR szKey[MAX_PATH];
    HKEY hKey;
    BYTE ab[64];
    DWORD cb = sizeof(ab);
    BOOL fOn = TRUE;

    Str_Copy(szKey, ARRAYSIZE(szKey), c_szApproved);
    Str_Cat(szKey, ARRAYSIZE(szKey), pszList);

    if (RegOpenKeyExW(Hive(fMachine), szKey, 0, KEY_QUERY_VALUE | (fMachine ? KEY_WOW64_64KEY : 0), &hKey) != ERROR_SUCCESS)
        return TRUE;

    if (RegQueryValueExW(hKey, pszName, NULL, NULL, ab, &cb) == ERROR_SUCCESS && cb > 0)
        fOn = (ab[0] & 1) == 0;

    RegCloseKey(hKey);
    return fOn;
}

BOOL LogonReg_IsStartupItemOn(BOOL fCommon, const WCHAR *pszFileName)
{
    return IsOn(fCommon, L"StartupFolder", pszFileName);
}

/* A 32-bit Windows has one machine key, which both views would show. */
static BOOL Is64BitWindows(void)
{
    SYSTEM_INFO si;

    GetNativeSystemInfo(&si);
    return si.wProcessorArchitecture != PROCESSOR_ARCHITECTURE_INTEL;
}

BOOL LogonReg_GetRunCommand(UINT iCommand, WCHAR *pszOut, UINT cchOut)
{
    UINT i;

    pszOut[0] = L'\0';

    for (i = 0; i < ARRAYSIZE(c_aRunKeys); i++)
    {
        HKEY hKey;
        DWORD cValues = 0;

        if (c_aRunKeys[i].samView == KEY_WOW64_32KEY && !Is64BitWindows())
            continue;

        if (RegOpenKeyExW(Hive(c_aRunKeys[i].fMachine), c_szRun, 0,
            KEY_QUERY_VALUE | c_aRunKeys[i].samView, &hKey) != ERROR_SUCCESS)
            continue;

        RegQueryInfoKeyW(hKey, NULL, NULL, NULL, NULL, NULL, NULL, &cValues, NULL, NULL, NULL, NULL);

        if (iCommand < cValues)
        {
            WCHAR szName[MAX_PATH];
            WCHAR szCommand[COMMAND_MAX];
            DWORD cchName = ARRAYSIZE(szName);
            DWORD cb = sizeof(szCommand) - sizeof(WCHAR);
            DWORD dwType = 0;

            ZeroMemory(szCommand, sizeof(szCommand));

            if (RegEnumValueW(hKey, iCommand, szName, &cchName, NULL, &dwType, (BYTE *)szCommand, &cb) == ERROR_SUCCESS &&
                (dwType == REG_SZ || dwType == REG_EXPAND_SZ) &&
                IsOn(c_aRunKeys[i].fMachine, c_aRunKeys[i].pszApproved, szName) &&
                ExpandEnvironmentStringsW(szCommand, pszOut, cchOut) > cchOut)
                pszOut[0] = L'\0';

            RegCloseKey(hKey);
            return TRUE;
        }

        iCommand -= cValues;
        RegCloseKey(hKey);
    }

    return FALSE;
}

/* The keys are volatile: Windows keeps them in memory only, until the user signs out. */
void LogonReg_ClaimStartup(void)
{
    WCHAR szKey[MAX_PATH];
    DWORD idSession;
    UINT i;

    if (!ProcessIdToSessionId(GetCurrentProcessId(), &idSession))
        return;

    for (i = 0; i < ARRAYSIZE(c_apszMarks); i++)
    {
        HKEY hKey;

        wnsprintfW(szKey, ARRAYSIZE(szKey), L"%s\\%u\\%s", c_szSessions, idSession, c_apszMarks[i]);
        if (RegCreateKeyExW(HKEY_CURRENT_USER, szKey, 0, NULL, REG_OPTION_VOLATILE, KEY_QUERY_VALUE,
            NULL, &hKey, NULL) == ERROR_SUCCESS)
            RegCloseKey(hKey);
    }
}
