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

static LONG  s_fOpening;
static WCHAR s_szApp[MAX_PATH];

/* The host's, or Explorer's when PMShell runs beside it. PMShell itself takes no shell window. */
static BOOL IsUp(void)
{
    HWND hwndShell = GetShellWindow();
    DWORD idProcess = 0;

    GetWindowThreadProcessId(hwndShell, &idProcess);
    return hwndShell != NULL && idProcess != GetCurrentProcessId();
}

static BOOL StartHost(void)
{
    WCHAR szHost[MAX_PATH];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    UINT cWaited;

    if (!FindHost(szHost, ARRAYSIZE(szHost)))
        return FALSE;

    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    if (!CreateProcessW(szHost, NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
        return FALSE;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    for (cWaited = 0; !IsUp(); cWaited += HOST_POLL_MS)
    {
        if (cWaited >= HOST_START_MS)
            return FALSE;
        Sleep(HOST_POLL_MS);
    }

    Sleep(HOST_SETTLE_MS);
    return TRUE;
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

static DWORD WINAPI OpenAppThread(void *pv)
{
    BOOL fOpen = FALSE;
    UINT iTry;

    (void)pv;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    if (IsUp() || StartHost())
    {
        for (iTry = 0; iTry < OPEN_TRIES && !fOpen; iTry++)
        {
            if (iTry > 0)
                Sleep(HOST_SETTLE_MS);
            fOpen = Open(s_szApp);
        }
    }

    if (!fOpen && lstrcmpW(s_szApp, APP_SETTINGS) == 0)
        Open(L"control.exe");

    CoUninitialize();
    InterlockedExchange(&s_fOpening, FALSE);
    return 0;
}

void AppHost_OpenApp(const WCHAR *pszApp)
{
    HANDLE hThread;

    /* The key pressed again while it is on its way. */
    if (InterlockedExchange(&s_fOpening, TRUE))
        return;

    /* The app is another program, and may come to the front in our place. */
    AllowSetForegroundWindow(ASFW_ANY);

    Str_Copy(s_szApp, ARRAYSIZE(s_szApp), pszApp);
    hThread = CreateThread(NULL, 0, OpenAppThread, NULL, 0, NULL);
    if (hThread != NULL)
        CloseHandle(hThread);
    else
        InterlockedExchange(&s_fOpening, FALSE);
}
