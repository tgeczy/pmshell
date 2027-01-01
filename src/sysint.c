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
#include "groupreg.h"
#include "arrange.h"
#include "pasteitems.h"
#include "aliassound.h"
#include "frame.h"
#include "hotkeys.h"
#include "adminstart.h"
#include "allusers.h"
#include "appfiles.h"
#include "appwait.h"
#include "apphost.h"
#include "apps.h"
#include "appwindows.h"
#include "explorerwin.h"
#include "folderlist.h"
#include "foldertalk.h"
#include "launchkeys.h"
#include "logonreg.h"
#include "media.h"
#include "mediakeys.h"
#include "dictation.h"
#include "diskwatch.h"
#include "drives.h"
#include "environ.h"
#include "inputpanel.h"
#include "frontpass.h"
#include "handover.h"
#include "language.h"
#include "network.h"
#include "openreg.h"
#include "places.h"
#include "rundlg.h"
#include "screens.h"
#include "setfind.h"
#include "shellplace.h"
#include "startsound.h"
#include "tasks.h"
#include "toast.h"
#include "toastact.h"
#include "wifi.h"
#include "util.h"
#include "volume.h"
#include "waitingupdates.h"
#include "web.h"
#include "whichwindows.h"
#include "winkey.h"

static int RealShowMessage(HWND hwndOwner, const WCHAR *pszText, const WCHAR *pszTitle, UINT uFlags)
{
    return MessageBoxW(hwndOwner, pszText, pszTitle, uFlags);
}

static BOOL Start(HWND hwndOwner, const WCHAR *pszPath, UINT fHow, ULONG fMask)
{
    SHELLEXECUTEINFOW sei;

    ZeroMemory(&sei, sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.hwnd = hwndOwner;
    sei.fMask = fMask;
    sei.lpVerb = (fHow & LAUNCH_ADMIN) ? L"runas" : NULL;
    sei.lpFile = pszPath;
    sei.nShow = (fHow & LAUNCH_MINIMIZED) ? SW_SHOWMINNOACTIVE : SW_SHOWNORMAL;

    if (!(fHow & LAUNCH_MINIMIZED))
        FrontPass_Give();
    return ShellExecuteExW(&sei);
}

static BOOL RealLaunch(HWND hwndOwner, const WCHAR *pszPath, UINT fHow)
{
    return Start(hwndOwner, pszPath, fHow, 0);
}

static BOOL RealTryLaunch(HWND hwndOwner, const WCHAR *pszPath, BOOL fAsAdministrator)
{
    return Start(hwndOwner, pszPath, fAsAdministrator ? LAUNCH_ADMIN : LAUNCH_NORMAL, SEE_MASK_FLAG_NO_UI) || GetLastError() == ERROR_CANCELLED;
}

/*
 * By its place, as the shell does for a double click: the command is known
 * only to the folder the setting is in, and its name cannot be looked up.
 */
static BOOL RealOpenSetting(HWND hwndOwner, const WCHAR *pszPath, const void *pidl)
{
    SHELLEXECUTEINFOW sei;

    (void)pszPath;
    ZeroMemory(&sei, sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_INVOKEIDLIST;
    sei.hwnd = hwndOwner;
    sei.lpIDList = (void *)pidl;
    sei.nShow = SW_SHOWNORMAL;

    FrontPass_Give();
    return ShellExecuteExW(&sei);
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

    if (nHow == EXITWIN_UPDATEOFF || nHow == EXITWIN_UPDATERESTART)
        return WaitingUpdates_Are();
    if (nHow == EXITWIN_LOCK)
        return !LogonReg_IsLockOff();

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

    return pfnSetSuspendState != NULL && Rights_Enable(SE_SHUTDOWN_NAME) &&
        pfnSetSuspendState(fHibernate, FALSE, FALSE);
}

/* Nothing is forced: a program with unsaved work can still stop it. */
static BOOL RealLeaveWindows(int nHow)
{
    const DWORD dwReason = SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_MINOR_OTHER | SHTDN_REASON_FLAG_PLANNED;

    switch (nHow)
    {
    case EXITWIN_SHUTDOWN:
        return Rights_Enable(SE_SHUTDOWN_NAME) && ExitWindowsEx(EWX_SHUTDOWN | EWX_POWEROFF, dwReason);

    case EXITWIN_RESTART:
        return Rights_Enable(SE_SHUTDOWN_NAME) && ExitWindowsEx(EWX_REBOOT, dwReason);

    case EXITWIN_SIGNOUT:
        return ExitWindowsEx(EWX_LOGOFF, dwReason);

    case EXITWIN_LOCK:
        return LockWorkStation();

    case EXITWIN_SLEEP:
        return RealSuspend(FALSE);

    case EXITWIN_HIBERNATE:
        return RealSuspend(TRUE);

    case EXITWIN_UPDATEOFF:
    case EXITWIN_UPDATERESTART:
        return WaitingUpdates_Leave(nHow == EXITWIN_UPDATERESTART);
    }

    return FALSE;
}

/* ---- Being the shell ---- */

#define COMMAND_MAX     1024

/* Waits for the program to end, but no longer than msWait. Any thread may call this. */
static BOOL StartAndWait(const WCHAR *pszCommand, DWORD msWait)
{
    WCHAR *pszLine = (WCHAR *)Mem_Alloc(2 * COMMAND_MAX * sizeof(WCHAR));
    WCHAR *pszProgram = pszLine + COMMAND_MAX;
    WCHAR szFolder[MAX_PATH];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    SHELLEXECUTEINFOW sei;
    HANDLE hProcess = NULL;
    BOOL fStarted;

    if (pszLine == NULL)
        return FALSE;

    if (FAILED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, szFolder)))
        szFolder[0] = L'\0';

    Str_Copy(pszLine, COMMAND_MAX, pszCommand);
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);

    fStarted = CreateProcessW(NULL, pszLine, NULL, NULL, FALSE, 0, NULL, szFolder[0] ? szFolder : NULL, &si, &pi);
    if (fStarted)
    {
        CloseHandle(pi.hThread);
        hProcess = pi.hProcess;
    }
    else
    {
        /* The shell knows more: documents, registered names, programs that ask for elevation. */
        ZeroMemory(&sei, sizeof(sei));
        sei.cbSize = sizeof(sei);
        sei.fMask = SEE_MASK_FLAG_NO_UI | (msWait != 0 ? SEE_MASK_NOCLOSEPROCESS : 0u);
        sei.lpParameters = Path_SplitCommand(pszCommand, pszProgram, COMMAND_MAX);
        sei.lpFile = pszProgram;
        sei.lpDirectory = szFolder;
        sei.nShow = SW_SHOWNORMAL;
        fStarted = ShellExecuteExW(&sei);
        if (fStarted && msWait != 0)
            hProcess = sei.hProcess;
    }

    if (hProcess != NULL)
    {
        if (msWait != 0)
            WaitForSingleObject(hProcess, msWait);
        CloseHandle(hProcess);
    }

    Mem_Free(pszLine);
    return fStarted;
}

static BOOL RealStartCommand(const WCHAR *pszCommand)
{
    return StartAndWait(pszCommand, 0);
}

/* One after the other, as with Explorer; but one that never ends must not keep the rest from starting. */
#define ONCE_MS         30000

static BOOL StartOnce(const WCHAR *pszCommand)
{
    return StartAndWait(pszCommand, ONCE_MS);
}

static void RealRunOnce(void)
{
    LogonReg_RunOnce(StartOnce);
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
 * on, build 26100, nobody answers Alt+Tab unless the shell does.
 */
#define BUILD_NOSWITCHER    26100

static UINT RealAskMenu(HMENU hMenu, HWND hwndOwner)
{
    HWND hwndFocus = GetFocus();
    RECT rc;
    UINT nChoice;

    GetWindowRect(hwndFocus != NULL ? hwndFocus : hwndOwner, &rc);

    /* The first line is chosen when the menu opens; without this none is, and Enter would do nothing. */
    PostMessageW(hwndOwner, WM_KEYDOWN, VK_DOWN, 0);
    nChoice = (UINT)TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_LEFTALIGN, rc.left + 20, rc.top + 20, 0,
        hwndOwner, NULL);

    /* Windows does not tell the owner, with that flag. */
    PostMessageW(hwndOwner, WM_EXITMENULOOP, TRUE, 0);
    return nChoice;
}

static BOOL RealHasSwitcher(void)
{
    OSVERSIONINFOEXW osvi;

    WhichWindows_GetVersion(&osvi);
    return osvi.dwBuildNumber < BUILD_NOSWITCHER;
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

static void RealCloseWindow(HWND hwnd)
{
    DWORD idProcess = 0;

    /* It may have a question first, and that has to come to the front. */
    GetWindowThreadProcessId(hwnd, &idProcess);
    AllowSetForegroundWindow(idProcess);
    PostMessageW(hwnd, WM_SYSCOMMAND, SC_CLOSE, 0);
}

typedef BOOL (WINAPI *SETTASKMANPROC)(HWND hwnd);

/* For this session only, as Explorer does it. Windows hides them only while some window says that it has the list of tasks. */
static void RealHideMinimized(HWND hwndBar)
{
    SETTASKMANPROC pfnSetTaskman = (SETTASKMANPROC)(void *)GetProcAddress(
        GetModuleHandleW(L"user32.dll"), "SetTaskmanWindow");
    MINIMIZEDMETRICS mm;

    if (pfnSetTaskman == NULL || !pfnSetTaskman(hwndBar))
        return;

    mm.cbSize = sizeof(mm);
    if (!SystemParametersInfoW(SPI_GETMINIMIZEDMETRICS, sizeof(mm), &mm, 0) || (mm.iArrange & ARW_HIDE))
        return;

    mm.iArrange |= ARW_HIDE;
    SystemParametersInfoW(SPI_SETMINIMIZEDMETRICS, sizeof(mm), &mm, 0);
}

static BOOL RealGetPower(SYSTEM_POWER_STATUS *psps)
{
    return GetSystemPowerStatus(psps);
}

static BOOL RealShowOther(HWND hwnd, BOOL fShow)
{
    return ShowWindowAsync(hwnd, fShow ? SW_SHOWNA : SW_HIDE);
}

static void RealMinimize(HWND hwnd)
{
    ShowWindowAsync(hwnd, SW_MINIMIZE);
}

static void RealSwitchTo(HWND hwnd)
{
    HWND hwndPopup = GetLastActivePopup(hwnd);
    INPUT input;

    if (hwndPopup != NULL && IsWindowVisible(hwndPopup) && IsWindowEnabled(hwndPopup))
        hwnd = hwndPopup;

    /*
     * Windows allows this only to the program that had the last key or
     * mouse event. This one is a mouse that does not move.
     */
    ZeroMemory(&input, sizeof(input));
    input.type = INPUT_MOUSE;
    SendInput(1, &input, sizeof(input));

    /* Restores a minimized window as well, also one of a program with more rights than ours. */
    SwitchToThisWindow(hwnd, TRUE);
}

static int CALLBACK OnBrowse(HWND hwnd, UINT uMsg, LPARAM lParam, LPARAM lpFolder)
{
    (void)lParam;

    if (uMsg == BFFM_INITIALIZED && ((const WCHAR *)lpFolder)[0] != L'\0')
        SendMessageW(hwnd, BFFM_SETSELECTIONW, TRUE, lpFolder);
    return 0;
}

static BOOL RealBrowseForFolder(HWND hwndOwner, const WCHAR *pszWords, WCHAR *pszFolder)
{
    WCHAR szFolder[MAX_PATH] = L"";
    BROWSEINFOW bi;
    LPITEMIDLIST pidl;
    BOOL fChosen;

    ZeroMemory(&bi, sizeof(bi));
    bi.hwndOwner = hwndOwner;
    bi.lpszTitle = pszWords;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    bi.lpfn = OnBrowse;
    bi.lParam = (LPARAM)pszFolder;

    pidl = SHBrowseForFolderW(&bi);
    if (pidl == NULL)
        return FALSE;

    fChosen = SHGetPathFromIDListW(pidl, szFolder) && szFolder[0] != L'\0';
    if (fChosen)
        Str_Copy(pszFolder, MAX_PATH, szFolder);
    CoTaskMemFree(pidl);
    return fChosen;
}

/* The library only comes when it is wanted. */
static BOOL AskForFile(HWND hwndOwner, UINT idsFilter, UINT idsTitle, DWORD fHow, WCHAR *pszFiles, DWORD cch)
{
    typedef BOOL (WINAPI *OPENDLG)(OPENFILENAMEW *pofn);
    HMODULE hModule = LoadLibraryW(L"comdlg32.dll");
    OPENDLG pfn = hModule != NULL ? (OPENDLG)(void *)GetProcAddress(hModule, "GetOpenFileNameW") : NULL;
    WCHAR szFilter[128], szTitle[64], *psz;
    OPENFILENAMEW ofn;
    BOOL fChosen;

    /* In the resources the parts are between bars: a zero cannot be in them. */
    Str_Copy(szFilter, ARRAYSIZE(szFilter), Str_Load(idsFilter));
    for (psz = szFilter; *psz != L'\0'; psz++)
        if (*psz == L'|')
            *psz = L'\0';
    Str_Copy(szTitle, ARRAYSIZE(szTitle), Str_Load(idsTitle));

    pszFiles[0] = L'\0';
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwndOwner;
    ofn.lpstrFilter = szFilter;
    ofn.lpstrFile = pszFiles;
    ofn.nMaxFile = cch;
    ofn.lpstrTitle = szTitle;
    ofn.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | fHow;
    fChosen = pfn != NULL && pfn(&ofn);
    if (hModule != NULL)
        FreeLibrary(hModule);
    return fChosen;
}

static BOOL RealPickGroupFiles(HWND hwndOwner, WCHAR *pszFiles, DWORD cch)
{
    return AskForFile(hwndOwner, IDS_IMPORT_FILTER, IDS_IMPORT_TITLE, OFN_ALLOWMULTISELECT, pszFiles, cch);
}

static BOOL RealPickPicture(HWND hwndOwner, WCHAR *pszFile)
{
    return AskForFile(hwndOwner, IDS_BACK_FILTER, IDS_BACK_PICKTITLE, 0, pszFile, MAX_PATH);
}

static BOOL RealPickColor(HWND hwndOwner, COLORREF *pcr)
{
    typedef BOOL (WINAPI *CHOOSECOLORPROC)(CHOOSECOLORW *pcc);
    static COLORREF s_acrCustom[16];    /* those the user has put aside there, until PMShell closes */
    HMODULE hModule = LoadLibraryW(L"comdlg32.dll");
    CHOOSECOLORPROC pfn = hModule != NULL ? (CHOOSECOLORPROC)(void *)GetProcAddress(hModule, "ChooseColorW") : NULL;
    CHOOSECOLORW cc;
    BOOL fChosen;

    ZeroMemory(&cc, sizeof(cc));
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = hwndOwner;
    cc.rgbResult = *pcr;
    cc.lpCustColors = s_acrCustom;
    cc.Flags = CC_RGBINIT | CC_ANYCOLOR;
    fChosen = pfn != NULL && pfn(&cc);
    if (fChosen)
        *pcr = cc.rgbResult;
    if (hModule != NULL)
        FreeLibrary(hModule);
    return fChosen;
}

/* Windows 2000 has it by number alone. */
static BOOL RealPickIcon(HWND hwndOwner, WCHAR *pszFile, int *piIcon)
{
    typedef int (WINAPI *PICKICONDLG)(HWND hwnd, WCHAR *pszIconPath, UINT cchIconPath, int *piIconIndex);
    PICKICONDLG pfn = (PICKICONDLG)(void *)GetProcAddress(GetModuleHandleW(L"shell32.dll"), MAKEINTRESOURCEA(62));

    return pfn != NULL && pfn(hwndOwner, pszFile, MAX_PATH, piIcon) != 0;
}

SYSINT g_sysint = {
    RealShowMessage,
    RealLaunch,
    RealTryLaunch,
    RealFileOperation,
    RealShowProperties,
    RunDlg_Show,
    RealIsShell,
    RealCanLeaveWindows,
    RealLeaveWindows,
    LogonReg_GetShell,
    LogonReg_SetShell,
    LogonReg_GetRunCommand,
    LogonReg_IsStartupItemOn,
    LogonReg_HasRunOnce,
    RealRunOnce,
    RealStartCommand,
    RealShellIsReady,
    RealIsFirstTimeInSession,
    LogonReg_ClaimStartup,
    RealTakeHotKey,
    RealIsKeyDown,
    WinKey_Watch,
    WinKey_GetHolder,
    Toast_Watch,
    ToastAct_Get,
    ToastAct_Tell,
    { Wifi_IsThere, Wifi_Begin, Wifi_End, Wifi_Look, Wifi_List, Wifi_Join, Wifi_DropNew, Wifi_Leave, Wifi_Forget },
    RealAskMenu,
    AppHost_IsThere,
    Apps_AreThere,
    Apps_List,
    AppHost_OpenApp,
    AppHost_HelpApp,
    AppFiles_NeedHost,
    AppWait_Find,
    AppHost_IsIdle,
    AppHost_End,
    RealHasSwitcher,
    RealShowOther,
    RealMinimize,
    RealSwitchTo,
    AppWindows_GetOfWindow,
    RealIsInFront,
    RealGetFront,
    RealCloseWindow,
    RealHideMinimized,
    Environ_Update,
    DiskWatch_Start,
    OpenReg_SetFolderOpener,
    OpenReg_SetArchives,
    OpenReg_SetRunName,
    ShellPlace_Take,
    FolderList_Keep,
    ExplorerWin_Read,
    FolderTalk_NameShared,
    StartSound_PlayIfNecessary,
    AliasSound_Play,
    Places_Get,
    MediaKeys_Hear,
    Volume_Press,
    Media_Tell,
    Screens_CanChoose,
    Screens_Get,
    Screens_Set,
    LaunchKeys_FindProgram,
    Network_Get,
    RealGetPower,
    Drives_GetRemovable,
    Language_Next,
    InputPanel_Open,
    InputPanel_HasTouch,
    Dictation_Toggle,
    InputPanel_GetClipboard,
    AppHost_IsInFront,
    AppHost_IsAppComing,
    Tasks_FindSettings,
    RealBrowseForFolder,
    Web_Get,
    Handover_Start,
    Rights_Get,
    Rights_RunAsAdmin,
    AllUsers_GetShell,
    AllUsers_SetShell,
    AdminStart_Update,
    Frame_Restart,
    RealPickIcon,
    RealPickGroupFiles,
    GroupReg_Open,
    GroupReg_Delete,
    PasteItems_ReadClipboard,
    Arrange_Windows,
    RealPickColor,
    RealPickPicture,
    SetFind_Read,
    RealOpenSetting,
};
