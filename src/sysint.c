/*
 * SYSINT.C
 *   Where PMShell reaches outside itself. The way to the Run dialog
 *   comes from Program Manager II.
 *
 * Copyright (c) 2024 Vortesys, Brady McDermott
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "sysint.h"
#include "util.h"

/* shell32 exports the Run dialog by number only. */
#define SHELL32_RUNFILEDLG      61

/* Works the starting folder out from the file name that is typed. */
#define RFF_CALCDIRECTORY       0x0004

typedef void (WINAPI *RUNFILEDLGPROC)(HWND hwndOwner, HICON hIcon, LPCWSTR pszDirectory,
    LPCWSTR pszTitle, LPCWSTR pszDescription, DWORD dwFlags);

static int RealShowMessage(HWND hwndOwner, const WCHAR *pszText, const WCHAR *pszTitle, UINT uFlags)
{
    return MessageBoxW(hwndOwner, pszText, pszTitle, uFlags);
}

static BOOL RealLaunch(HWND hwndOwner, const WCHAR *pszPath, BOOL fAsAdministrator)
{
    SHELLEXECUTEINFOW sei;

    ZeroMemory(&sei, sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.hwnd = hwndOwner;
    sei.lpVerb = fAsAdministrator ? L"runas" : NULL;
    sei.lpFile = pszPath;
    sei.nShow = SW_SHOWNORMAL;

    return ShellExecuteExW(&sei);
}

/* A path list for the shell's file operations ends in two zeros. */
static void MakePathList(WCHAR *pszList, UINT cchList, const WCHAR *pszPath)
{
    Str_Copy(pszList, cchList - 1, pszPath);
    pszList[lstrlenW(pszList) + 1] = L'\0';
}

static BOOL RealFileOperation(HWND hwndOwner, int nOperation, const WCHAR *pszFile, const WCHAR *pszToFolder)
{
    WCHAR szFrom[MAX_PATH + 2];
    WCHAR szTo[MAX_PATH + 2];
    SHFILEOPSTRUCTW fo;

    MakePathList(szFrom, ARRAYSIZE(szFrom), pszFile);

    ZeroMemory(&fo, sizeof(fo));
    fo.hwnd = hwndOwner;
    fo.pFrom = szFrom;
    fo.fFlags = FOF_ALLOWUNDO;

    if (nOperation == FILEOP_DELETE)
    {
        /* PMShell has asked the user already. */
        fo.wFunc = FO_DELETE;
        fo.fFlags |= FOF_NOCONFIRMATION;
    }
    else
    {
        MakePathList(szTo, ARRAYSIZE(szTo), pszToFolder);
        fo.wFunc = (nOperation == FILEOP_MOVE) ? FO_MOVE : FO_COPY;
        fo.pTo = szTo;
    }

    return SHFileOperationW(&fo) == 0 && !fo.fAnyOperationsAborted;
}

static void RealShowProperties(HWND hwndOwner, const WCHAR *pszPath)
{
    SHObjectProperties(hwndOwner, SHOP_FILEPATH, pszPath, NULL);
}

static void RealShowRunDialog(HWND hwndOwner)
{
    HMODULE hShell32 = LoadLibraryW(L"shell32.dll");
    RUNFILEDLGPROC pfnRunFileDlg;

    if (hShell32 == NULL)
        return;

    pfnRunFileDlg = (RUNFILEDLGPROC)(void *)GetProcAddress(hShell32, MAKEINTRESOURCEA(SHELL32_RUNFILEDLG));
    if (pfnRunFileDlg != NULL)
        pfnRunFileDlg(hwndOwner, NULL, NULL, NULL, NULL, RFF_CALCDIRECTORY);

    FreeLibrary(hShell32);
}

static void RealShowAbout(HWND hwndOwner)
{
    ShellAboutW(hwndOwner, Str_Load(IDS_APPTITLE), Str_Load(IDS_ABOUT),
        LoadIconW(g_hInst, MAKEINTRESOURCEW(IDI_APP)));
}

/* ---- Leaving Windows ---- */

typedef BOOLEAN (WINAPI *ISPWRALLOWEDPROC)(void);
typedef BOOLEAN (WINAPI *SETSUSPENDSTATEPROC)(BOOLEAN fHibernate, BOOLEAN fForce, BOOLEAN fNoWakeEvents);

static FARPROC GetPowerProc(const char *pszName)
{
    static HMODULE s_hPowrProf;

    if (s_hPowrProf == NULL)
        s_hPowrProf = LoadLibraryW(L"powrprof.dll");

    return s_hPowrProf ? GetProcAddress(s_hPowrProf, pszName) : NULL;
}

/* Turning the computer off is a right that has to be switched on first. */
static BOOL EnableShutdownPrivilege(void)
{
    TOKEN_PRIVILEGES tp;
    HANDLE hToken;
    BOOL fEnabled = FALSE;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken))
        return FALSE;

    if (LookupPrivilegeValueW(NULL, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid))
    {
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

        /* It reports success even when the account does not have the right. */
        fEnabled = AdjustTokenPrivileges(hToken, FALSE, &tp, 0, NULL, NULL) &&
            GetLastError() == ERROR_SUCCESS;
    }

    CloseHandle(hToken);
    return fEnabled;
}

/*
 * Whoever is the shell owns the shell window, so Windows itself is asked.
 * The registry only tells who will be the shell after the next sign-in,
 * and an explorer.exe that runs may be no more than an open folder.
 */
static BOOL RealIsShell(void)
{
    HWND hwndShell = GetShellWindow();
    DWORD idProcess = 0;

    if (hwndShell == NULL)
        return TRUE;

    GetWindowThreadProcessId(hwndShell, &idProcess);
    return idProcess == GetCurrentProcessId();
}

static BOOL RealCanLeaveWindows(int nHow)
{
    ISPWRALLOWEDPROC pfnAllowed;

    if (nHow != EXITWIN_SLEEP && nHow != EXITWIN_HIBERNATE)
        return TRUE;

    pfnAllowed = (ISPWRALLOWEDPROC)(void *)GetPowerProc(
        nHow == EXITWIN_SLEEP ? "IsPwrSuspendAllowed" : "IsPwrHibernateAllowed");

    return pfnAllowed != NULL && pfnAllowed();
}

static BOOL RealSuspend(BOOLEAN fHibernate)
{
    SETSUSPENDSTATEPROC pfnSetSuspendState =
        (SETSUSPENDSTATEPROC)(void *)GetPowerProc("SetSuspendState");

    return pfnSetSuspendState != NULL && EnableShutdownPrivilege() &&
        pfnSetSuspendState(fHibernate, FALSE, FALSE);
}

/* Nothing is forced: a program with unsaved work can still stop it. */
static BOOL RealLeaveWindows(int nHow)
{
    const DWORD dwReason = SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_MINOR_OTHER | SHTDN_REASON_FLAG_PLANNED;

    switch (nHow)
    {
    case EXITWIN_SHUTDOWN:
        return EnableShutdownPrivilege() && ExitWindowsEx(EWX_SHUTDOWN | EWX_POWEROFF, dwReason);

    case EXITWIN_RESTART:
        return EnableShutdownPrivilege() && ExitWindowsEx(EWX_REBOOT, dwReason);

    case EXITWIN_SIGNOUT:
        return ExitWindowsEx(EWX_LOGOFF, dwReason);

    case EXITWIN_LOCK:
        return LockWorkStation();

    case EXITWIN_SLEEP:
        return RealSuspend(FALSE);

    case EXITWIN_HIBERNATE:
        return RealSuspend(TRUE);
    }

    return FALSE;
}

SYSINT g_sysint = {
    RealShowMessage,
    RealLaunch,
    RealFileOperation,
    RealShowProperties,
    RealShowRunDialog,
    RealShowAbout,
    RealIsShell,
    RealCanLeaveWindows,
    RealLeaveWindows,
};
