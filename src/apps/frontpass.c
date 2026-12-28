/*
 * FRONTPASS.C
 *   Lets what is being opened come to the front.
 *
 *   On a thread of its own: opening a file can keep the caller busy for
 *   just the time in which the key comes.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "frontpass.h"

#define GIVE_FOR        5000    /* milliseconds */
#define GIVE_EVERY      10
#define GIVE_AT_LEAST   500     /* the list something was chosen from may close first, and show another program */

static volatile LONG  s_fGiving;
static volatile DWORD s_dwStart;

static BOOL IsOursInFront(void)
{
    HWND hwnd = GetForegroundWindow();
    DWORD idProcess = 0;

    if (hwnd == NULL)
        return TRUE;

    GetWindowThreadProcessId(hwnd, &idProcess);
    return idProcess == GetCurrentProcessId();
}

static DWORD WINAPI GiveThread(void *pv)
{
    DWORD dwSince;

    UNREFERENCED_PARAMETER(pv);
    for (;;)
    {
        dwSince = GetTickCount() - s_dwStart;
        if (dwSince >= GIVE_FOR || (dwSince >= GIVE_AT_LEAST && !IsOursInFront()))
            break;

        /* Refused where another program is in front; then there is nothing to give. */
        AllowSetForegroundWindow(ASFW_ANY);
        Sleep(GIVE_EVERY);
    }

    InterlockedExchange(&s_fGiving, FALSE);
    return 0;
}

void FrontPass_Give(void)
{
    HANDLE hThread;

    s_dwStart = GetTickCount();
    AllowSetForegroundWindow(ASFW_ANY);
    if (InterlockedExchange(&s_fGiving, TRUE))
        return;

    hThread = CreateThread(NULL, 0, GiveThread, NULL, 0, NULL);
    if (hThread != NULL)
        CloseHandle(hThread);
    else
        InterlockedExchange(&s_fGiving, FALSE);
}
