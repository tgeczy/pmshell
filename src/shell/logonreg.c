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
static const WCHAR c_szRunPolicy[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer\\Run";
static const WCHAR c_szRunOnce[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce";
static const WCHAR c_szApproved[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\";

/* The Run keys, and where Task Manager notes which of their programs are off; those an administrator has set never are. */
static const struct {
    const WCHAR *pszKey;
    BOOL         fMachine;
    REGSAM       samView;
    const WCHAR *pszApproved;
} c_aRunKeys[] = {
    { c_szRun,       TRUE,  KEY_WOW64_64KEY, L"Run" },
    { c_szRun,       TRUE,  KEY_WOW64_32KEY, L"Run32" },
    { c_szRunPolicy, TRUE,  KEY_WOW64_64KEY, NULL },
    { c_szRunPolicy, FALSE, 0,               NULL },
    { c_szRun,       FALSE, 0,               L"Run" },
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

/* ---- Locking ---- */

/* The policy "Remove Lock Computer" is for a user; the value of Winlogon, which Windows goes by as well, is for all. */
BOOL LogonReg_IsLockOff(void)
{
    static const WCHAR c_szPolicy[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\System";
    static const struct { BOOL fMachine; const WCHAR *pszKey; } c_aPlaces[] = {
        { FALSE, c_szPolicy }, { TRUE, c_szPolicy }, { TRUE, c_szWinlogon }
    };
    BOOL fOff = FALSE;
    UINT i;

    for (i = 0; !fOff && i < ARRAYSIZE(c_aPlaces); i++)
    {
        DWORD dwValue = 0, dwType = 0, cb = sizeof(dwValue);
        HKEY hKey;

        if (RegOpenKeyExW(Hive(c_aPlaces[i].fMachine), c_aPlaces[i].pszKey, 0,
            KEY_QUERY_VALUE | (c_aPlaces[i].fMachine ? KEY_WOW64_64KEY : 0), &hKey) != ERROR_SUCCESS)
            continue;
        fOff = RegQueryValueExW(hKey, L"DisableLockWorkstation", NULL, &dwType, (BYTE *)&dwValue, &cb) == ERROR_SUCCESS &&
            dwType == REG_DWORD && dwValue != 0;
        RegCloseKey(hKey);
    }
    return fOff;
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

        if (RegOpenKeyExW(Hive(c_aRunKeys[i].fMachine), c_aRunKeys[i].pszKey, 0,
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
                (c_aRunKeys[i].pszApproved == NULL ||
                    IsOn(c_aRunKeys[i].fMachine, c_aRunKeys[i].pszApproved, szName)) &&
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

/* ---- What is to run once ---- */

/*
 * Starts the one of that name and takes it out: before it starts, so that
 * one which restarts the computer does not come again for ever. With an
 * exclamation mark before its name it stays until it has started.
 */
static void RunOne(HKEY hKey, const WCHAR *pszName, BOOL (*pfnStart)(const WCHAR *pszCommand))
{
    static WCHAR s_szCommand[COMMAND_MAX];
    static WCHAR s_szExpanded[COMMAND_MAX];
    BOOL fStays = pszName[0] == L'!';
    DWORD cb = sizeof(s_szCommand) - sizeof(WCHAR);
    DWORD dwType = 0;
    DWORD cch;

    /* In safe mode only those with an asterisk. */
    if (GetSystemMetrics(SM_CLEANBOOT) != 0 && pszName[0] != L'*' && !(fStays && pszName[1] == L'*'))
        return;

    ZeroMemory(s_szCommand, sizeof(s_szCommand));
    if (RegQueryValueExW(hKey, pszName, NULL, &dwType, (BYTE *)s_szCommand, &cb) != ERROR_SUCCESS ||
        (dwType != REG_SZ && dwType != REG_EXPAND_SZ) || s_szCommand[0] == L'\0')
        return;

    cch = ExpandEnvironmentStringsW(s_szCommand, s_szExpanded, ARRAYSIZE(s_szExpanded));
    if (cch == 0 || cch > ARRAYSIZE(s_szExpanded))
        return;

    /* What cannot be taken out would run at every sign-in. */
    if (!fStays && RegDeleteValueW(hKey, pszName) != ERROR_SUCCESS)
        return;

    if (pfnStart(s_szExpanded) && fStays)
        RegDeleteValueW(hKey, pszName);
}

/* Their names first: while they run, some go and others may come. */
static void RunKeyOnce(HKEY hKey, BOOL (*pfnStart)(const WCHAR *pszCommand))
{
    WCHAR (*paszNames)[MAX_PATH];
    DWORD cNames = 0;
    DWORD cchName;
    DWORD i;

    if (RegQueryInfoKeyW(hKey, NULL, NULL, NULL, NULL, NULL, NULL, &cNames, NULL, NULL, NULL, NULL) != ERROR_SUCCESS ||
        cNames == 0)
        return;

    paszNames = Mem_Alloc(cNames * sizeof(*paszNames));
    if (paszNames == NULL)
        return;

    for (i = 0; i < cNames; i++)
    {
        cchName = MAX_PATH;
        if (RegEnumValueW(hKey, i, paszNames[i], &cchName, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
            paszNames[i][0] = L'\0';
    }

    for (i = 0; i < cNames; i++)
    {
        if (paszNames[i][0] != L'\0')
            RunOne(hKey, paszNames[i], pfnStart);
    }

    Mem_Free(paszNames);
}

/* The machine's first, as Explorer does. Without the rights of an administrator they cannot be taken out, and wait for one. */
static const struct {
    BOOL   fMachine;
    REGSAM samView;
} c_aOnce[] = { { TRUE, KEY_WOW64_64KEY }, { TRUE, KEY_WOW64_32KEY }, { FALSE, 0 } };

static BOOL OpenOnce(UINT i, HKEY *phKey)
{
    return RegOpenKeyExW(Hive(c_aOnce[i].fMachine), c_szRunOnce, 0,
        KEY_QUERY_VALUE | KEY_SET_VALUE | c_aOnce[i].samView, phKey) == ERROR_SUCCESS;
}

BOOL LogonReg_HasRunOnce(void)
{
    DWORD cValues = 0;
    HKEY hKey;
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aOnce) && cValues == 0; i++)
    {
        if (!OpenOnce(i, &hKey))
            continue;
        RegQueryInfoKeyW(hKey, NULL, NULL, NULL, NULL, NULL, NULL, &cValues, NULL, NULL, NULL, NULL);
        RegCloseKey(hKey);
    }
    return cValues != 0;
}

void LogonReg_RunOnce(BOOL (*pfnStart)(const WCHAR *pszCommand))
{
    HKEY hKey;
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aOnce); i++)
    {
        if (!OpenOnce(i, &hKey))
            continue;
        RunKeyOnce(hKey, pfnStart);
        RegCloseKey(hKey);
    }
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
