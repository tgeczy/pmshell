/*
 * HANDOVER.C
 *   The step from this PMShell to the new version.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "frame.h"
#include "handover.h"
#include "util.h"

/* Long, for an old computer whose virus scanner reads the new files first. One that ends is noticed at once. */
#define READY_MS    120000
#define END_MS      10000

/* The number of the old one, and "c" if PMShell is the shell of the next sign-in. */
static const WCHAR c_szVariable[] = L"PMSHELL_HANDOVER";

static BOOL   s_fChosen;
static HANDLE s_hReady;
static UINT   s_uErrorMode;

static HANDLE OpenReady(DWORD idOld, BOOL fMake)
{
    WCHAR szName[48];

    wnsprintfW(szName, ARRAYSIZE(szName), L"PMShellReady-%u", idOld);
    return fMake ? CreateEventW(NULL, TRUE, FALSE, szName) : OpenEventW(EVENT_MODIFY_STATE, FALSE, szName);
}

/* It has a window that can be seen: it may only wait for an answer to a question of its own. */
static BOOL IsInUse(DWORD idProcess)
{
    HWND hwnd = Frame_Find();
    DWORD idOwner = 0;

    if (hwnd != NULL)
        GetWindowThreadProcessId(hwnd, &idOwner);
    return idOwner == idProcess && IsWindowVisible(hwnd);
}

BOOL Handover_Start(const WCHAR *pszCommand, BOOL fChosen)
{
    WCHAR szCommand[MAX_PATH + 16];
    WCHAR szValue[16];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    HANDLE ahWait[2];
    DWORD dwWhich;
    BOOL fUp;

    ahWait[0] = OpenReady(GetCurrentProcessId(), TRUE);
    if (ahWait[0] == NULL)
        return FALSE;

    wnsprintfW(szValue, ARRAYSIZE(szValue), L"%u%s", GetCurrentProcessId(), fChosen ? L"c" : L"");
    SetEnvironmentVariableW(c_szVariable, szValue);
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    Str_Copy(szCommand, ARRAYSIZE(szCommand), pszCommand);
    fUp = CreateProcessW(NULL, szCommand, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    SetEnvironmentVariableW(c_szVariable, NULL);
    if (!fUp)
    {
        CloseHandle(ahWait[0]);
        return FALSE;
    }

    AllowSetForegroundWindow(pi.dwProcessId);
    ahWait[1] = pi.hProcess;
    dwWhich = WaitForMultipleObjects(ARRAYSIZE(ahWait), ahWait, FALSE, READY_MS);
    fUp = dwWhich == WAIT_OBJECT_0 || (dwWhich == WAIT_TIMEOUT && IsInUse(pi.dwProcessId));

    /* It hangs, and its files are to make way for the old ones. */
    if (!fUp && dwWhich == WAIT_TIMEOUT && TerminateProcess(pi.hProcess, 1))
        WaitForSingleObject(pi.hProcess, END_MS);

    CloseHandle(ahWait[0]);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return fUp;
}

BOOL Handover_IsAwaited(void)
{
    return GetEnvironmentVariableW(c_szVariable, NULL, 0) != 0;
}

BOOL Handover_LookBack(void)
{
    WCHAR szValue[32];
    DWORD cch = GetEnvironmentVariableW(c_szVariable, szValue, ARRAYSIZE(szValue));

    if (cch == 0 || cch >= ARRAYSIZE(szValue))
        return FALSE;

    /* Programs started from here have nothing to do with it. */
    SetEnvironmentVariableW(c_szVariable, NULL);
    s_fChosen = StrChrW(szValue, L'c') != NULL;
    s_hReady = OpenReady((DWORD)StrToIntW(szValue), FALSE);
    if (s_hReady == NULL)
        return FALSE;

    /* The old one waits for the end of a crashed one, not for the user to close a box about it. */
    s_uErrorMode = SetErrorMode(0);
    SetErrorMode(s_uErrorMode | SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    return TRUE;
}

BOOL Handover_WasChosen(void)
{
    return s_fChosen;
}

void Handover_TellReady(void)
{
    if (s_hReady == NULL)
        return;

    SetEvent(s_hReady);
    CloseHandle(s_hReady);
    s_hReady = NULL;
    SetErrorMode(s_uErrorMode);
}
