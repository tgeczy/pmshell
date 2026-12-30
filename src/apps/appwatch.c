/*
 * APPWATCH.C
 *   Starts the host of the apps for an app that waits for it, and ends it
 *   when no app is open any more.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "appwatch.h"
#include "desks.h"
#include "apphost.h"
#include "hotkeys.h"
#include "resource.h"
#include "settings.h"
#include "sysint.h"
#include "tasks.h"
#include "util.h"

#define WATCH_MS        400
#define MAX_VAIN        2           /* an app that did this often is only helped if it waits long, */
#define MAX_VAIN_LONG   4           /* and after this not at all */
#define MAX_KNOWN       32

/* An app that had to wait for the host, known by a number made of its name. */
typedef struct WAITER {
    DWORD dwName;
    UINT  cVain;                    /* times the host was ended and no app had shown a window */
} WAITER;

static UINT    s_cIdle;
static WAITER  s_aWaiters[MAX_KNOWN];
static WAITER *s_pLast;             /* the last one that was helped, or NULL */
static BOOL    s_fShown;            /* an app has shown a window since */

/* What was in front when an app was asked for, and the app above all others, until the new window is there. */
static BOOL  s_fToFront;
static BOOL  s_fJustAsked;
static UINT  s_cWaited;
static HWND  s_hwndBefore;
static HWND  s_hwndOtherApp;

/* Settings that are open already only change their page: no new window comes. */
static BOOL  s_fSettings;

static void NoteFront(void)
{
    s_fToFront = TRUE;
    s_fJustAsked = TRUE;
    s_cWaited = 0;
    s_hwndBefore = g_sysint.GetFront();
    s_hwndOtherApp = Tasks_FindApp();
    s_fSettings = FALSE;
}

void AppWatch_Open(const WCHAR *pszApp)
{
    NoteFront();
    s_fSettings = StrCmpNIW(pszApp, APP_SETTINGS, lstrlenW(APP_SETTINGS)) == 0;
    g_sysint.OpenApp(pszApp);
}

void AppWatch_Start(void)
{
    WCHAR szApp[MAX_PATH];
    BOOL fLong;

    /* The first look takes note of what is there already; nobody waits for that any more. */
    s_cIdle = 0;
    g_sysint.FindWaitingApp(szApp, ARRAYSIZE(szApp), &fLong);
    SetTimer(g_hwndFrame, IDT_APPWATCH, WATCH_MS, NULL);
}

static WAITER *GetWaiter(const WCHAR *pszApp)
{
    static UINT s_iNext;
    WAITER *pw;
    DWORD dwName = 0;
    UINT i;

    HashData((BYTE *)pszApp, (DWORD)lstrlenW(pszApp) * sizeof(WCHAR), (BYTE *)&dwName, sizeof(dwName));
    for (i = 0; i < MAX_KNOWN; i++)
    {
        if (s_aWaiters[i].dwName == dwName)
            return &s_aWaiters[i];
    }

    /* The one that has been known longest makes place. */
    pw = &s_aWaiters[s_iNext];
    s_iNext = (s_iNext + 1) % MAX_KNOWN;
    pw->dwName = dwName;
    pw->cVain = 0;
    return pw;
}

/*
 * An app that never shows a window is given up, or the host would come and
 * go for ever. But it may be opened in earnest later, and then it waits for
 * longer than its work in the background takes.
 */
static void HelpWaitingApp(void)
{
    WCHAR szApp[MAX_PATH];
    WAITER *pw;
    BOOL fLong;

    if (!g_sysint.FindWaitingApp(szApp, ARRAYSIZE(szApp), &fLong))
        return;

    /* If it was not given up, it has been helped the first time. */
    pw = GetWaiter(szApp);
    if (fLong ? pw->cVain < MAX_VAIN || pw->cVain >= MAX_VAIN_LONG : pw->cVain >= MAX_VAIN)
        return;

    s_pLast = pw;
    s_fShown = FALSE;
    NoteFront();
    g_sysint.HelpApp(szApp);
}

/*
 * It was opened from a program that PMShell knows nothing of, or from a
 * message of PMShell's own, after which the program before it is in front
 * again. In both cases its window comes up behind that one. Left there if
 * the user has gone elsewhere since.
 */
static void BringToFront(void)
{
    HWND hwndSettings;
    HWND hwndApp;
    HWND hwndFront;

    if (!s_fToFront)
        return;

    if (++s_cWaited > APPWATCH_FRONT_TICKS)
    {
        s_fToFront = FALSE;
        return;
    }

    hwndSettings = s_fSettings ? g_sysint.FindSettings() : NULL;
    hwndApp = hwndSettings != NULL ? hwndSettings : Tasks_FindApp();

    /* The message is gone only now, and so soon nobody has gone anywhere. */
    hwndFront = g_sysint.GetFront();
    if (s_fJustAsked && hwndFront != hwndApp)
        s_hwndBefore = hwndFront;
    s_fJustAsked = FALSE;

    if (hwndApp == NULL || (hwndApp == s_hwndOtherApp && hwndApp != hwndSettings))
        return;

    s_fToFront = FALSE;
    if (hwndFront == NULL || hwndFront == s_hwndBefore || AppHost_Owns(hwndFront))
        Desks_SwitchTo(hwndApp);
}

/* Not to one that the user has just minimized, or that has hidden itself. */
static BOOL CanGoBackTo(HWND hwnd)
{
    return hwnd != NULL && IsWindow(hwnd) && !IsIconic(hwnd) && (IsWindowVisible(hwnd) || Desks_GetOf(hwnd) != 0);
}

/* An app that is slow, or never shows a window, leaves the user on the host's empty desktop. */
static void LeaveHost(void)
{
    static HWND s_hwndLast;         /* what was in front before that */

    if (!g_sysint.IsAppHostInFront())
        s_hwndLast = g_sysint.GetFront();
    else if (!g_sysint.IsAppComing())
        Desks_SwitchTo(CanGoBackTo(s_hwndLast) ? s_hwndLast : g_hwndFrame);
}

static void EndHost(void)
{
    s_cIdle = 0;
    if (s_pLast != NULL)
        s_pLast->cVain = s_fShown ? 0 : s_pLast->cVain + 1;
    s_pLast = NULL;
    g_sysint.EndAppHost(FALSE);
}

BOOL AppWatch_OnTimer(UINT_PTR idTimer)
{
    BOOL fApp;

    if (idTimer != IDT_APPWATCH)
        return FALSE;

    HotKeys_Retry();
    Desks_RetryKeys();
    HelpWaitingApp();

    fApp = Tasks_HasApp();
    s_fShown |= fApp;
    BringToFront();
    LeaveHost();

    if (fApp || g_settings.fBackgroundApps || !g_sysint.IsAppHostIdle())
        s_cIdle = 0;
    else if (++s_cIdle >= APPWATCH_IDLE_TICKS)
        EndHost();

    return TRUE;
}
