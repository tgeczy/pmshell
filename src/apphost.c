/*
 * APPHOST.C
 *   Settings and the apps of the Microsoft Store without Explorer.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "apphost.h"
#include "util.h"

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
#define HOST_SETTLE_MS  300         /* from there until apps can be opened */
#define OPEN_TRIES      3

static LONG  s_cOpening;            /* threads on their way */
static LONG  s_fStarting;           /* one of them is starting the host */
static WCHAR s_szLast[MAX_PATH];    /* the app asked for last; the threads keep off it */

/* The host's, or Explorer's when PMShell runs beside it. PMShell itself takes no shell window. */
static BOOL IsUp(void)
{
    HWND hwndShell = GetShellWindow();
    DWORD idProcess = 0;

    GetWindowThreadProcessId(hwndShell, &idProcess);
    return hwndShell != NULL && idProcess != GetCurrentProcessId();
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

    Sleep(HOST_SETTLE_MS);
    return TRUE;
}

/* Two apps asked for at once do not start two hosts: the second waits for the first. */
static BOOL HaveHost(void)
{
    BOOL fUp;

    while (InterlockedExchange(&s_fStarting, TRUE))
        Sleep(HOST_POLL_MS);

    fUp = IsUp() || StartHost();
    InterlockedExchange(&s_fStarting, FALSE);
    return fUp;
}

static BOOL Open(const WCHAR *pszWhat)
{
    SHELLEXECUTEINFOW sei;

    ZeroMemory(&sei, sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC;
    sei.lpFile = pszWhat;
    sei.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&sei);
}

/* pv is the app's path, and the thread's to free. */
static DWORD WINAPI OpenAppThread(void *pv)
{
    WCHAR *pszApp = (WCHAR *)pv;
    BOOL fOpen = FALSE;
    UINT iTry;

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    if (HaveHost())
    {
        for (iTry = 0; iTry < OPEN_TRIES && !fOpen; iTry++)
        {
            if (iTry > 0)
                Sleep(HOST_SETTLE_MS);
            fOpen = Open(pszApp);
        }
    }

    if (!fOpen && lstrcmpW(pszApp, APP_SETTINGS) == 0)
        fOpen = Open(L"control.exe");

    CoUninitialize();
    Mem_Free(pszApp);
    InterlockedDecrement(&s_cOpening);

    if (!fOpen)
        PostMessageW(g_hwndFrame, WM_APPFAILED, 0, 0);
    return 0;
}

void AppHost_OpenApp(const WCHAR *pszApp)
{
    WCHAR *pszCopy;
    HANDLE hThread;

    /* The key pressed again while it is on its way. */
    if (InterlockedExchangeAdd(&s_cOpening, 0) > 0 && lstrcmpW(s_szLast, pszApp) == 0)
        return;

    /* The app is another program, and may come to the front in our place. */
    AllowSetForegroundWindow(ASFW_ANY);

    Str_Copy(s_szLast, ARRAYSIZE(s_szLast), pszApp);
    pszCopy = Str_Dup(pszApp);
    InterlockedIncrement(&s_cOpening);

    hThread = pszCopy != NULL ? CreateThread(NULL, 0, OpenAppThread, pszCopy, 0, NULL) : NULL;
    if (hThread != NULL)
    {
        CloseHandle(hThread);
        return;
    }

    InterlockedDecrement(&s_cOpening);
    Mem_Free(pszCopy);
    PostMessageW(g_hwndFrame, WM_APPFAILED, 0, 0);
}
