/*
 * APPHOST.C
 *   Settings and the apps of the Microsoft Store without Explorer.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "apphost.h"
#include "inputpanel.h"
#include "sysint.h"
#include "tasks.h"
#include "util.h"

#include <tlhelp32.h>

static const WCHAR c_szHost[] = L"ShellAppRuntime.exe";

BOOL AppHost_IsProgram(const WCHAR *pszFileName)
{
    return lstrcmpiW(pszFileName, c_szHost) == 0;
}

BOOL AppHost_Owns(HWND hwnd)
{
    WCHAR szProgram[MAX_PATH];

    Window_GetProgram(hwnd, szProgram, ARRAYSIZE(szProgram));
    return AppHost_IsProgram(szProgram);
}

/* A 32-bit program is shown another System32, and finds the real one as Sysnative. */
static BOOL FindHost(WCHAR *pszOut, UINT cchOut)
{
    static const WCHAR *const c_apszFolders[] = { L"System32", L"Sysnative" };
    WCHAR szWindows[MAX_PATH];
    UINT i;

    if (GetWindowsDirectoryW(szWindows, ARRAYSIZE(szWindows)) == 0)
        return FALSE;

    for (i = 0; i < ARRAYSIZE(c_apszFolders); i++)
    {
        Path_Join(pszOut, cchOut, szWindows, c_apszFolders[i]);
        Path_Join(pszOut, cchOut, pszOut, c_szHost);
        if (GetFileAttributesW(pszOut) != INVALID_FILE_ATTRIBUTES)
            return TRUE;
    }

    return FALSE;
}

BOOL AppHost_IsThere(void)
{
    WCHAR szHost[MAX_PATH];

    return FindHost(szHost, ARRAYSIZE(szHost));
}

/* ---- Opening, on a thread of its own ---- */

#define HOST_START_MS   10000       /* the most the host may take to be there */
#define HOST_POLL_MS    100
#define HOST_KEYS_MS    1000
#define HOST_SETTLE_MS  300         /* from there until apps can be opened */
#define FRONT_MS        2000        /* the most until the program that was in front is there again */
#define OPEN_TRIES      3
#define LATE_MS         2500        /* one may still come after Windows gave it up */
#define OPENING_MS      10000       /* the most an app may take to show its window */

static LONG  s_cOpening;            /* threads on their way */
static LONG  s_fBusy;               /* one of them is starting the host, or it is being ended */
static DWORD s_dwLast;              /* when the last one was done */
static LONG  s_cHeld;               /* those that need the host without being an app */
static DWORD s_dwLetGo;             /* when the last of them was done, and how long the host stays after that */
static DWORD s_dwKeep;
static WCHAR s_szLast[MAX_PATH];    /* the app asked for last; the threads keep off it */

/* The host's, or Explorer's when PMShell runs beside it. PMShell itself takes no shell window. */
static BOOL IsUp(void)
{
    HWND hwndShell = GetShellWindow();
    DWORD idProcess = 0;

    GetWindowThreadProcessId(hwndShell, &idProcess);
    return hwndShell != NULL && idProcess != GetCurrentProcessId();
}

APPHOSTSTATE AppHost_GetState(void)
{
    if (IsUp())
        return APPHOST_UP;
    return InterlockedExchangeAdd(&s_cOpening, 0) > 0 || InterlockedExchangeAdd(&s_cHeld, 0) > 0 ? APPHOST_COMING : APPHOST_GONE;
}

/* The frame takes the keys, for they come to the thread that took them. It is not waited for if it is busy. */
static void TellHostKeys(BOOL fHost)
{
    DWORD_PTR dwResult;

    SendMessageTimeoutW(g_hwndFrame, WM_HOSTKEYS, (WPARAM)fHost, 0, SMTO_ABORTIFHUNG, HOST_KEYS_MS, &dwResult);
}

/* Only one thread at a time comes here, see HaveHost. */
static BOOL StartHost(void)
{
    static HANDLE s_hHost;
    WCHAR szHost[MAX_PATH];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    UINT cWaited;

    if (!FindHost(szHost, ARRAYSIZE(szHost)))
        return FALSE;

    /* One that was too slow the last time may still be on its way. */
    if (s_hHost == NULL || WaitForSingleObject(s_hHost, 0) == WAIT_OBJECT_0)
    {
        if (s_hHost != NULL)
            CloseHandle(s_hHost);
        s_hHost = NULL;

        ZeroMemory(&si, sizeof(si));
        si.cb = sizeof(si);
        TellHostKeys(TRUE);
        if (!CreateProcessW(szHost, NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
            return FALSE;
        CloseHandle(pi.hThread);
        s_hHost = pi.hProcess;
    }

    for (cWaited = 0; !IsUp(); cWaited += HOST_POLL_MS)
    {
        if (cWaited >= HOST_START_MS)
            return FALSE;
        Sleep(HOST_POLL_MS);
    }

    /*
     * Its desktop comes to the front, and a screen reader may begin to read
     * it. It stays all the same: with it hidden the app opens behind the
     * other windows.
     */
    Sleep(HOST_SETTLE_MS);
    return TRUE;
}

/* The host is started and ended by one thread at a time. */
static void TakeTurn(void)
{
    while (InterlockedExchange(&s_fBusy, TRUE))
        Sleep(HOST_POLL_MS);
}

/* Two apps asked for at once do not start two hosts: the second waits for the first. */
static BOOL HaveHost(void)
{
    BOOL fUp;

    TakeTurn();
    fUp = IsUp() || StartHost();
    InterlockedExchange(&s_fBusy, FALSE);
    return fUp;
}

BOOL AppHost_IsInFront(void)
{
    HWND hwndFront = GetForegroundWindow();

    return hwndFront != NULL && hwndFront == GetShellWindow() && AppHost_Owns(hwndFront);
}

/* As HaveHost, for what the user has not opened here: the host's desktop does not keep the keyboard from the program in front. */
static BOOL HaveHostBehind(void)
{
    HWND hwndFront = GetForegroundWindow();
    UINT cWaited;

    /* Asked in turn even if it is there: it may just be on its way out. */
    if (!HaveHost())
        return FALSE;

    if (hwndFront != NULL && IsWindow(hwndFront) && AppHost_IsInFront())
    {
        g_sysint.SwitchTo(hwndFront);
        for (cWaited = 0; cWaited < FRONT_MS && GetForegroundWindow() != hwndFront; cWaited += HOST_POLL_MS)
            Sleep(HOST_POLL_MS);
    }
    return TRUE;
}

BOOL AppHost_Hold(void)
{
    InterlockedIncrement(&s_cHeld);
    return HaveHostBehind();
}

void AppHost_LetGo(DWORD dwKeep)
{
    s_dwLetGo = GetTickCount();
    s_dwKeep = dwKeep;
    InterlockedDecrement(&s_cHeld);
}

/* Returns 0, or what Windows says went wrong. */
static DWORD Open(const WCHAR *pszWhat)
{
    SHELLEXECUTEINFOW sei;

    ZeroMemory(&sei, sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC;
    sei.lpFile = pszWhat;
    sei.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&sei))
        return 0;
    return max(GetLastError(), 1);
}

/* It makes no sense to ask again after these. */
static BOOL IsFinal(DWORD dwError)
{
    return dwError == ERROR_FILE_NOT_FOUND || dwError == ERROR_PATH_NOT_FOUND ||
        dwError == ERROR_NO_ASSOCIATION || dwError == ERROR_CANCELLED;
}

BOOL AppHost_MustTell(BOOL fHelped, DWORD dwError, BOOL fCome)
{
    /* The user said no to Windows, and knows. */
    return !fHelped && !fCome && dwError != 0 && dwError != ERROR_CANCELLED;
}

/* TRUE if an app has come up since these were noted, or one that was open has come to the front. */
static BOOL HasCome(HWND hwndBefore, HWND hwndFront)
{
    HWND hwndApp = Tasks_FindApp();

    return hwndApp != NULL && (hwndApp != hwndBefore || (hwndApp != hwndFront && hwndApp == GetForegroundWindow()));
}

/*
 * Asking again for an app that is there would start its song from the
 * beginning. *pfCome is whether it is, whatever Windows said.
 */
static DWORD OpenWithPatience(const WCHAR *pszApp, BOOL *pfCome)
{
    HWND hwndBefore = Tasks_FindApp();
    HWND hwndFront = GetForegroundWindow();
    DWORD dwBegan = GetTickCount();
    DWORD dwError = Open(pszApp);
    UINT cTries = 1;

    while (!(*pfCome = HasCome(hwndBefore, hwndFront)) && dwError != 0 && dwError != ERROR_CANCELLED &&
        GetTickCount() - dwBegan < (DWORD)(IsFinal(dwError) ? LATE_MS : OPENING_MS))
    {
        Sleep(HOST_SETTLE_MS);
        if (cTries < OPEN_TRIES && !IsFinal(dwError) && !HasCome(hwndBefore, hwndFront))
        {
            dwError = Open(pszApp);
            cTries++;
        }
    }

    return dwError;
}

/* What the Control Panel has for a page of Settings; NULL for an app. */
static const WCHAR *GetClassic(const WCHAR *pszApp)
{
    static const struct {
        const WCHAR *pszPage;
        const WCHAR *pszClassic;
    } c_aPages[] = {
        { APP_SETTINGS,                  L"control.exe" },
        { L"ms-settings:appsfeatures",   L"appwiz.cpl" },
        { L"ms-settings:powersleep",     L"powercfg.cpl" },
        { L"ms-settings:about",          L"sysdm.cpl" },
        { L"ms-settings:network-status", L"ncpa.cpl" },
        { L"ms-settings:apps-volume",    L"sndvol.exe" },
    };
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aPages); i++)
    {
        if (lstrcmpW(pszApp, c_aPages[i].pszPage) == 0)
            return c_aPages[i].pszClassic;
    }

    return NULL;
}

typedef struct OPENING {
    BOOL  fHelped;              /* another program has opened it */
    WCHAR szApp[1];             /* as long as it is: a web address may be very long */
} OPENING;

/* pv is an OPENING, and the thread's to free. */
static DWORD WINAPI OpenAppThread(void *pv)
{
    OPENING *po = (OPENING *)pv;
    const WCHAR *pszClassic = GetClassic(po->szApp);
    DWORD dwError = ERROR_NOT_READY;
    BOOL fCome = FALSE;
    BOOL fTell;

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    if (po->fHelped ? HaveHostBehind() : HaveHost())
        dwError = OpenWithPatience(po->szApp, &fCome);

    if (pszClassic != NULL && AppHost_MustTell(po->fHelped, dwError, fCome))
        dwError = Open(pszClassic);

    fTell = AppHost_MustTell(po->fHelped, dwError, fCome);

    CoUninitialize();
    Mem_Free(po);
    s_dwLast = GetTickCount();
    InterlockedDecrement(&s_cOpening);

    if (fTell)
        PostMessageW(g_hwndFrame, WM_APPFAILED, dwError, 0);
    return 0;
}

static void Begin(const WCHAR *pszApp, BOOL fHelped)
{
    OPENING *po;
    HANDLE hThread;
    UINT cch;

    /* The key pressed again while it is on its way. */
    if (InterlockedExchangeAdd(&s_cOpening, 0) > 0 && lstrcmpW(s_szLast, pszApp) == 0)
        return;

    /* The app is another program, and may come to the front in our place. */
    AllowSetForegroundWindow(ASFW_ANY);

    Str_Copy(s_szLast, ARRAYSIZE(s_szLast), pszApp);
    cch = (UINT)lstrlenW(pszApp) + 1;
    po = Mem_Alloc(sizeof(*po) + cch * sizeof(WCHAR));
    if (po != NULL)
    {
        po->fHelped = fHelped;
        Str_Copy(po->szApp, cch, pszApp);
    }
    InterlockedIncrement(&s_cOpening);

    hThread = po != NULL ? CreateThread(NULL, 0, OpenAppThread, po, 0, NULL) : NULL;
    if (hThread != NULL)
    {
        CloseHandle(hThread);
        return;
    }

    InterlockedDecrement(&s_cOpening);
    Mem_Free(po);
    if (!fHelped)
        PostMessageW(g_hwndFrame, WM_APPFAILED, ERROR_NOT_ENOUGH_MEMORY, 0);
}

void AppHost_OpenApp(const WCHAR *pszApp)
{
    Begin(pszApp, FALSE);
}

void AppHost_HelpApp(const WCHAR *pszApp)
{
    Begin(pszApp, TRUE);
}

/* ---- Ending it ---- */

#define END_MS          5000        /* the most the host may take to be gone */
#define HELPERS_MS      500         /* some of the others go with it */

/*
 * Windows starts the shell again when the program that has the shell
 * window ends, unless it ends with this code, as Explorer does when it is
 * told to close.
 */
#define HOST_EXITCODE   1

/*
 * What Windows starts for the host and leaves behind. Not ShellHost.exe,
 * which is there from the sign-in on and shows the quick settings, and
 * not RuntimeBroker.exe, which other programs may be using.
 */
static const WCHAR *const c_apszHelpers[] = {
    L"StartMenuExperienceHost.exe",
    L"ShellExperienceHost.exe",
    L"ApplicationFrameHost.exe",
    L"TextInputHost.exe",
    L"SearchApp.exe",           /* Windows 10 */
};

static BOOL IsInList(const WCHAR *pszFileName, const WCHAR *const *ppszList, UINT cList)
{
    UINT i;

    for (i = 0; i < cList; i++)
    {
        if (lstrcmpiW(pszFileName, ppszList[i]) == 0)
            return TRUE;
    }

    return FALSE;
}

/*
 * Windows starts these for itself, and they are left alone. The first two
 * do the work of an app in the background, under its name, without a window.
 */
static const WCHAR *const c_apszOfWindows[] = {
    L"backgroundTaskHost.exe",
    L"RuntimeBroker.exe",
    L"LockApp.exe",
    L"SearchHost.exe",
    L"ShellHost.exe",
};

BOOL AppHost_IsHelper(const WCHAR *pszFileName)
{
    return IsInList(pszFileName, c_apszHelpers, ARRAYSIZE(c_apszHelpers)) ||
        IsInList(pszFileName, c_apszOfWindows, ARRAYSIZE(c_apszOfWindows));
}

static BOOL EndProgram(DWORD idProcess)
{
    HANDLE hProcess = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, idProcess);
    BOOL fEnded;

    if (hProcess == NULL)
        return FALSE;

    fEnded = TerminateProcess(hProcess, HOST_EXITCODE) && WaitForSingleObject(hProcess, END_MS) == WAIT_OBJECT_0;
    CloseHandle(hProcess);
    return fEnded;
}

/* Only in this session: another user signed in at the same time has their own. */
static void EndHelpers(void)
{
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W pe;
    DWORD idMine;
    DWORD idTheirs;
    BOOL fMore;

    if (hSnapshot == INVALID_HANDLE_VALUE)
        return;

    if (ProcessIdToSessionId(GetCurrentProcessId(), &idMine))
    {
        pe.dwSize = sizeof(pe);
        for (fMore = Process32FirstW(hSnapshot, &pe); fMore; fMore = Process32NextW(hSnapshot, &pe))
        {
            if (IsInList(pe.szExeFile, c_apszHelpers, ARRAYSIZE(c_apszHelpers)) && ProcessIdToSessionId(pe.th32ProcessID, &idTheirs) && idTheirs == idMine)
                EndProgram(pe.th32ProcessID);
        }
    }

    CloseHandle(hSnapshot);
}

/* pv is not NULL to end it in any case. */
static DWORD WINAPI EndThread(void *pv)
{
    HWND hwndShell;
    DWORD idHost = 0;

    /* The user may be typing on the touch keyboard. */
    if (pv == NULL && InputPanel_IsKeyboardUp())
        return 0;

    TakeTurn();

    /* Asked again here: from now on an app that is asked for waits its turn. */
    hwndShell = GetShellWindow();
    if (hwndShell != NULL && (pv != NULL || AppHost_IsIdle()) && AppHost_Owns(hwndShell))
    {
        GetWindowThreadProcessId(hwndShell, &idHost);
        if (EndProgram(idHost))
        {
            Sleep(HELPERS_MS);
            EndHelpers();
            TellHostKeys(FALSE);
        }
    }

    InterlockedExchange(&s_fBusy, FALSE);
    return 0;
}

static BOOL IsOpening(void)
{
    return InterlockedExchangeAdd(&s_cOpening, 0) > 0 || GetTickCount() - s_dwLast < OPENING_MS;
}

/* EndThread asks this in its own turn, so whether it is somebody's turn does not count. */
BOOL AppHost_IsIdle(void)
{
    HWND hwndShell = GetShellWindow();

    return hwndShell != NULL && !IsOpening() && InterlockedExchangeAdd(&s_cHeld, 0) == 0 &&
        (s_dwKeep == 0 || GetTickCount() - s_dwLetGo >= s_dwKeep) && AppHost_Owns(hwndShell);
}

BOOL AppHost_IsAppComing(void)
{
    /* Also while the host is being started, for whatever that is. */
    return IsOpening() || InterlockedExchangeAdd(&s_fBusy, 0) != 0;
}

void AppHost_End(BOOL fNow)
{
    HANDLE hThread;

    if (fNow)
    {
        EndThread(&s_fBusy);
        return;
    }

    hThread = CreateThread(NULL, 0, EndThread, NULL, 0, NULL);
    if (hThread != NULL)
        CloseHandle(hThread);
}
