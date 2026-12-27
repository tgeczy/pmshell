/*
 * MEDIA.C
 *   Tells the program that plays something to pause, go on or skip.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "media.h"
#include "winrt.h"

#define ANSWER_WITHIN   3000

/* The functions we use, by their place; see winrt.h. */
enum {
    STATICS_REQUEST         = 6,
    MANAGER_CURRENT         = 6,
    MANAGER_ALL             = 7,
    SESSION_PLAY            = 10,
    SESSION_PAUSE           = 11,
    SESSION_STOP            = 12,
    SESSION_NEXT            = 16,
    SESSION_PREVIOUS        = 17,
    SESSION_PLAYPAUSE       = 20
};

/* In the order of MEDIA_*. */
static const int c_aiFunctions[] = {
    SESSION_PLAYPAUSE, SESSION_PLAY, SESSION_PAUSE, SESSION_STOP, SESSION_NEXT, SESSION_PREVIOUS
};

static const WCHAR c_szManager[] = L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager";
static const GUID c_iidStatics =
    { 0x2050C4EE, 0x11A0, 0x57DE, { 0xAE, 0xD7, 0xC9, 0x7C, 0x70, 0x33, 0x82, 0x45 } };

static void *GetSession(void *pvManager)
{
    void *pvSession = WinRT_Get(pvManager, MANAGER_CURRENT);
    void *pvAll;

    /* Windows does not always name one, though a program plays. */
    if (pvSession == NULL)
    {
        pvAll = WinRT_Get(pvManager, MANAGER_ALL);
        if (WinRT_GetNumber(pvAll, VECTOR_SIZE) > 0)
            pvSession = WinRT_GetByNumber(pvAll, VECTOR_GETAT, 0);
        WinRT_Release(pvAll);
    }

    return pvSession;
}

/* pv is one of MEDIA_*. */
static DWORD WINAPI TellThread(void *pv)
{
    void *pvStatics;
    void *pvOperation;
    void *pvManager;
    void *pvSession;

    if (!WinRT_Begin(WINRT_ANYTHREAD))
        return 0;

    pvStatics = WinRT_GetFactory(c_szManager, &c_iidStatics);
    pvOperation = WinRT_Get(pvStatics, STATICS_REQUEST);
    pvManager = WinRT_GetAnswer(pvOperation, ANSWER_WITHIN, NULL);
    WinRT_Release(pvOperation);

    pvSession = GetSession(pvManager);
    pvOperation = WinRT_Get(pvSession, c_aiFunctions[(INT_PTR)pv]);
    WinRT_Wait(pvOperation, ANSWER_WITHIN, NULL);

    WinRT_Release(pvOperation);
    WinRT_Release(pvSession);
    WinRT_Release(pvManager);
    WinRT_Release(pvStatics);
    WinRT_End();
    return 0;
}

void Media_Tell(int nWhat)
{
    HANDLE hThread = CreateThread(NULL, 0, TellThread, (void *)(INT_PTR)nWhat, 0, NULL);

    if (hThread != NULL)
        CloseHandle(hThread);
}
