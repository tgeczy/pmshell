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
#include <mmsystem.h>
#include "sysint.h"
#include "hotkeys.h"
#include "apphost.h"
#include "apps.h"
#include "logonreg.h"
#include "openreg.h"
#include "shellplace.h"
#include "toast.h"
#include "util.h"
#include "winkey.h"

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

static BOOL Start(HWND hwndOwner, const WCHAR *pszPath, BOOL fAsAdministrator, ULONG fMask)
{
    SHELLEXECUTEINFOW sei;

    ZeroMemory(&sei, sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.hwnd = hwndOwner;
    sei.fMask = fMask;
    sei.lpVerb = fAsAdministrator ? L"runas" : NULL;
    sei.lpFile = pszPath;
    sei.nShow = SW_SHOWNORMAL;

    return ShellExecuteExW(&sei);
}

static BOOL RealLaunch(HWND hwndOwner, const WCHAR *pszPath, BOOL fAsAdministrator)
{
    return Start(hwndOwner, pszPath, fAsAdministrator, 0);
}

static BOOL RealTryLaunch(HWND hwndOwner, const WCHAR *pszPath, BOOL fAsAdministrator)
{
    return Start(hwndOwner, pszPath, fAsAdministrator, SEE_MASK_FLAG_NO_UI) || GetLastError() == ERROR_CANCELLED;
}

/* A path list for the shell's file operations ends in two zeros. */
static void MakePathList(WCHAR *pszList, UINT cchList, const WCHAR *pszPath)
{
    Str_Copy(pszList, cchList - 1, pszPath);
    pszList[lstrlenW(pszList) + 1] = L'\0';
}

static BOOL RealFileOperation(HWND hwndOwner, int nOperation, const WCHAR *pszFile, const WCHAR *pszTo)
{
    WCHAR szFrom[MAX_PATH + 2];
    WCHAR szTo[MAX_PATH + 2];
    SHFILEOPSTRUCTW fo;

    /*
     * The shell may show its progress window even for a rename, and a screen
     * reader reads it out. It is asked only if this fails: it can ask for
     * administrator rights, and says what is wrong.
     */
    if (nOperation == FILEOP_RENAME && MoveFileW(pszFile, pszTo))
    {
        SHChangeNotify(PathIsDirectoryW(pszTo) ? SHCNE_RENAMEFOLDER : SHCNE_RENAMEITEM, SHCNF_PATHW, pszFile, pszTo);
        return TRUE;
    }

    MakePathList(szFrom, ARRAYSIZE(szFrom), pszFile);

    ZeroMemory(&fo, sizeof(fo));
    fo.hwnd = hwndOwner;
    fo.pFrom = szFrom;
    fo.fFlags = FOF_ALLOWUNDO;

    if (nOperation == FILEOP_DESTROY)
    {
        fo.wFunc = FO_DELETE;
        fo.fFlags = FOF_NOCONFIRMATION;
    }
    else if (nOperation == FILEOP_DELETE)
    {
        /* PMShell has asked already, but not about a thing too big for the Recycle Bin. */
        fo.wFunc = FO_DELETE;
        fo.fFlags |= FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING;
    }
    else
    {
        MakePathList(szTo, ARRAYSIZE(szTo), pszTo);
        fo.wFunc = (nOperation == FILEOP_MOVE) ? FO_MOVE : (nOperation == FILEOP_COPY) ? FO_COPY : FO_RENAME;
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

    if (hwndShell == NULL || AppHost_Owns(hwndShell))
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

/* ---- Being the shell ---- */

static BOOL RealStartCommand(const WCHAR *pszCommand)
{
    static WCHAR s_szCommand[1024];
    static WCHAR s_szProgram[1024];
    WCHAR szFolder[MAX_PATH];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    SHELLEXECUTEINFOW sei;

    if (FAILED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, szFolder)))
        szFolder[0] = L'\0';

    Str_Copy(s_szCommand, ARRAYSIZE(s_szCommand), pszCommand);
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);

    if (CreateProcessW(NULL, s_szCommand, NULL, NULL, FALSE, 0, NULL, szFolder[0] ? szFolder : NULL, &si, &pi))
    {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return TRUE;
    }

    /* The shell knows more: documents, registered names, programs that ask for elevation. */
    ZeroMemory(&sei, sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_FLAG_NO_UI;
    sei.lpParameters = Path_SplitCommand(pszCommand, s_szProgram, ARRAYSIZE(s_szProgram));
    sei.lpFile = s_szProgram;
    sei.lpDirectory = szFolder;
    sei.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&sei);
}

/* What Explorer says when it is up: the second one in Windows 8 and later. The welcome screen of XP waits for the last. */
static void RealShellIsReady(void)
{
    static const WCHAR *const c_apszEvents[] = {
        L"ShellReadyEvent", L"ShellDesktopSwitchEvent", L"msgina: ShellReadyEvent" };
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_apszEvents); i++)
    {
        HANDLE hEvent = OpenEventW(EVENT_MODIFY_STATE, FALSE, c_apszEvents[i]);

        if (hEvent != NULL)
        {
            SetEvent(hEvent);
            CloseHandle(hEvent);
        }
    }
}

/*
 * On Windows XP Explorer plays it, as the sound "Windows Logon" of the
 * Control Panel. Later versions have it in the sign-in screen's files.
 */
static void RealPlayLogonSound(void)
{
    typedef BOOL (WINAPI *PLAYSOUNDPROC)(LPCWSTR pszSound, HMODULE hmod, DWORD fdwSound);
    PLAYSOUNDPROC pfnPlaySound;
    HMODULE hWinMm;

    if (Windows_IsAtLeast(6, 0))
        return;

    /* It stays loaded: the sound goes on after the call. */
    hWinMm = LoadLibraryW(L"winmm.dll");
    pfnPlaySound = hWinMm ? (PLAYSOUNDPROC)(void *)GetProcAddress(hWinMm, "PlaySoundW") : NULL;
    if (pfnPlaySound != NULL)
        pfnPlaySound(L"WindowsLogon", NULL, SND_ALIAS | SND_ASYNC | SND_NODEFAULT);
}

/* A global atom outlives the program that adds it, and goes when the user signs out. */
static BOOL RealIsFirstTimeInSession(void)
{
    static const WCHAR c_szMark[] = L"PMShell has started the startup programs";

    if (GlobalFindAtomW(c_szMark) != 0)
        return FALSE;

    GlobalAddAtomW(c_szMark);
    return TRUE;
}

static BOOL RealTakeHotKey(int idHotKey, UINT fModifiers, UINT vkKey, BOOL fTake)
{
    /* Windows Vista and older know no such flag, and would refuse the key. */
    if (!Windows_IsAtLeast(6, 1))
        fModifiers &= ~(UINT)MOD_NOREPEAT;

    return fTake ? RegisterHotKey(g_hwndFrame, idHotKey, fModifiers, vkKey) : UnregisterHotKey(g_hwndFrame, idHotKey);
}

static BOOL RealIsKeyDown(UINT vkKey)
{
    return GetAsyncKeyState((int)vkKey) < 0;
}

/*
 * Up to Windows 11 23H2 the list is there without Explorer; from 24H2
 * on, build 26100, nobody answers Alt+Tab unless the shell does. Windows
 * gives its true version only through a function that has to be looked for.
 */
#define BUILD_NOSWITCHER    26100

typedef LONG (WINAPI *RTLGETVERSIONPROC)(OSVERSIONINFOW *posvi);

static BOOL RealHasSwitcher(void)
{
    RTLGETVERSIONPROC pfnGetVersion = (RTLGETVERSIONPROC)(void *)GetProcAddress(
        GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
    OSVERSIONINFOW osvi;

    ZeroMemory(&osvi, sizeof(osvi));
    osvi.dwOSVersionInfoSize = sizeof(osvi);
    return pfnGetVersion == NULL || pfnGetVersion(&osvi) != 0 || osvi.dwBuildNumber < BUILD_NOSWITCHER;
}

/* A window with a dialog open is reached through the dialog. */
static BOOL RealIsInFront(void)
{
    DWORD idProcess = 0;

    GetWindowThreadProcessId(GetForegroundWindow(), &idProcess);
    return idProcess == GetCurrentProcessId();
}

static HWND RealGetFront(void)
{
    return GetForegroundWindow();
}

static void RealSwitchTo(HWND hwnd)
{
    HWND hwndPopup = GetLastActivePopup(hwnd);

    if (hwndPopup != NULL && IsWindowVisible(hwndPopup) && IsWindowEnabled(hwndPopup))
        hwnd = hwndPopup;

    /* Restores a minimized window as well, also one of a program with more rights than ours. */
    SwitchToThisWindow(hwnd, TRUE);
}

SYSINT g_sysint = {
    RealShowMessage,
    RealLaunch,
    RealTryLaunch,
    RealFileOperation,
    RealShowProperties,
    RealShowRunDialog,
    RealShowAbout,
    RealIsShell,
    RealCanLeaveWindows,
    RealLeaveWindows,
    LogonReg_GetShell,
    LogonReg_SetShell,
    LogonReg_GetRunCommand,
    LogonReg_IsStartupItemOn,
    RealStartCommand,
    RealShellIsReady,
    RealPlayLogonSound,
    RealIsFirstTimeInSession,
    LogonReg_ClaimStartup,
    RealTakeHotKey,
    RealIsKeyDown,
    WinKey_Watch,
    WinKey_GetHolder,
    Toast_Watch,
    AppHost_IsThere,
    Apps_AreThere,
    Apps_List,
    AppHost_OpenApp,
    AppHost_IsIdle,
    AppHost_End,
    RealHasSwitcher,
    RealSwitchTo,
    RealIsInFront,
    RealGetFront,
    OpenReg_SetFolderOpener,
    OpenReg_SetRunName,
    ShellPlace_Take,
};
