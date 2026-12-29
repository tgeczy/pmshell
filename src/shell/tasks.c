/*
 * TASKS.C
 *   The windows a user would call open programs.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "tasks.h"
#include "desks.h"
#include "util.h"

/* Newer than Windows XP, so it is looked for and not linked to. */
#define DWM_CLOAKED     14

typedef HRESULT (WINAPI *DWMGETATTRIBUTEPROC)(HWND hwnd, DWORD dwAttribute, void *pv, DWORD cb);

typedef struct TASKLIST {
    HWND *phwnd;
    UINT  cMax;
    UINT  c;
} TASKLIST;

/* Windows 8 and later keep windows that count as visible and are not shown. */
static BOOL IsCloaked(HWND hwnd)
{
    static DWMGETATTRIBUTEPROC s_pfnGetAttribute;
    static BOOL s_fLooked;
    DWORD dwCloaked = 0;

    if (!s_fLooked)
    {
        HMODULE hDwm = LoadLibraryW(L"dwmapi.dll");

        if (hDwm != NULL)
            s_pfnGetAttribute = (DWMGETATTRIBUTEPROC)(void *)GetProcAddress(hDwm, "DwmGetWindowAttribute");
        s_fLooked = TRUE;
    }

    return s_pfnGetAttribute != NULL &&
        SUCCEEDED(s_pfnGetAttribute(hwnd, DWM_CLOAKED, &dwCloaked, sizeof(dwCloaked))) && dwCloaked != 0;
}

/* A dialog's own dialogs have it for an owner, so this goes all the way up. */
static BOOL HasOwnerInList(HWND hwnd)
{
    while ((hwnd = GetWindow(hwnd, GW_OWNER)) != NULL)
    {
        if (Tasks_IsTask(hwnd))
            return TRUE;
    }

    return FALSE;
}

static BOOL HasSize(HWND hwnd)
{
    RECT rc;

    return GetWindowRect(hwnd, &rc) && !IsRectEmpty(&rc);
}

void Tasks_GetName(HWND hwnd, WCHAR *pszOut, UINT cchOut)
{
    pszOut[0] = L'\0';
    GetWindowTextW(hwnd, pszOut, (int)cchOut);
    if (pszOut[0] == L'\0')
    {
        Window_GetProgram(hwnd, pszOut, cchOut);
        PathRemoveExtensionW(pszOut);
    }
}

BOOL Tasks_IsTask(HWND hwnd)
{
    LONG lExStyle = GetWindowLongW(hwnd, GWL_EXSTYLE);

    if (!IsWindowVisible(hwnd))
        return FALSE;

    /* Without a title it is no window for the user, unless it says so itself. */
    if (GetWindowTextLengthW(hwnd) == 0 && (!(lExStyle & WS_EX_APPWINDOW) || !HasSize(hwnd)))
        return FALSE;

    /* A program may ask for its window to be listed, whatever else it is. */
    if (!(lExStyle & WS_EX_APPWINDOW))
    {
        if (lExStyle & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE))
            return FALSE;

        /* A dialog is reached through the window it belongs to, if that is in the list. */
        if (HasOwnerInList(hwnd))
            return FALSE;
    }

    return !IsCloaked(hwnd);
}

static BOOL CALLBACK AddTask(HWND hwnd, LPARAM lParam)
{
    TASKLIST *ptl = (TASKLIST *)lParam;

    if (Tasks_IsTask(hwnd))
        ptl->phwnd[ptl->c++] = hwnd;

    return ptl->c < ptl->cMax;
}

static BOOL IsOfClass(HWND hwnd, const WCHAR *pszClass)
{
    WCHAR szClass[64];

    return GetClassNameW(hwnd, szClass, ARRAYSIZE(szClass)) != 0 && lstrcmpiW(szClass, pszClass) == 0;
}

/* One that has just started may have no title yet, so that is not asked for. */
static BOOL CALLBACK LookForApp(HWND hwnd, LPARAM lParam)
{
    if (!IsOfClass(hwnd, L"ApplicationFrameWindow") || !IsWindowVisible(hwnd) || IsCloaked(hwnd))
        return TRUE;

    *(HWND *)lParam = hwnd;
    return FALSE;
}

HWND Tasks_FindApp(void)
{
    HWND hwndApp = NULL;

    EnumWindows(LookForApp, (LPARAM)&hwndApp);
    return hwndApp;
}

/* What an app shows is a window of its own process inside the frame. */
static BOOL CALLBACK LookForSettingsInside(HWND hwnd, LPARAM lParam)
{
    WCHAR szProgram[MAX_PATH];

    Window_GetProgram(hwnd, szProgram, ARRAYSIZE(szProgram));
    if (lstrcmpiW(szProgram, L"SystemSettings.exe") != 0)
        return TRUE;

    *(BOOL *)lParam = TRUE;
    return FALSE;
}

static BOOL CALLBACK LookForSettings(HWND hwnd, LPARAM lParam)
{
    HWND hwndApp = NULL;
    BOOL fSettings = FALSE;

    /* It may be open on another desktop. */
    if (IsOfClass(hwnd, L"ApplicationFrameWindow") && Desks_GetOf(hwnd) != 0)
        hwndApp = hwnd;
    else if (LookForApp(hwnd, (LPARAM)&hwndApp))
        return TRUE;

    EnumChildWindows(hwndApp, LookForSettingsInside, (LPARAM)&fSettings);
    if (!fSettings)
        return TRUE;

    *(HWND *)lParam = hwndApp;
    return FALSE;
}

HWND Tasks_FindSettings(void)
{
    HWND hwndSettings = NULL;

    EnumWindows(LookForSettings, (LPARAM)&hwndSettings);
    return hwndSettings;
}

static BOOL CALLBACK LookForAppAway(HWND hwnd, LPARAM lParam)
{
    if (!IsOfClass(hwnd, L"ApplicationFrameWindow") || Desks_GetOf(hwnd) == 0)
        return TRUE;

    *(BOOL *)lParam = TRUE;
    return FALSE;
}

BOOL Tasks_HasApp(void)
{
    BOOL fAway = FALSE;
    HWND hwndFront = GetForegroundWindow();

    /* Panels, like the one for emoji, have no frame. They close when something else comes to the front. */
    if (hwndFront != NULL && IsOfClass(hwndFront, L"Windows.UI.Core.CoreWindow"))
        return TRUE;

    if (Tasks_FindApp() != NULL)
        return TRUE;

    EnumWindows(LookForAppAway, (LPARAM)&fAway);
    return fAway;
}

/* Windows that always stay on top come first by nature; the one in use belongs there. */
static void PutFirst(TASKLIST *ptl, HWND hwnd)
{
    UINT i;

    for (i = 0; i < ptl->c; i++)
    {
        if (ptl->phwnd[i] == hwnd)
        {
            for (; i > 0; i--)
                ptl->phwnd[i] = ptl->phwnd[i - 1];
            ptl->phwnd[0] = hwnd;
            return;
        }
    }
}

UINT Tasks_List(HWND *phwnd, UINT cMax)
{
    HWND hwndFront = GetForegroundWindow();
    TASKLIST tl;

    tl.phwnd = phwnd;
    tl.cMax = cMax;
    tl.c = 0;
    EnumWindows(AddTask, (LPARAM)&tl);

    if (hwndFront == NULL)
        hwndFront = GetActiveWindow();

    if (hwndFront != NULL)
    {
        PutFirst(&tl, GetAncestor(hwndFront, GA_ROOTOWNER));
        PutFirst(&tl, hwndFront);
    }

    return tl.c;
}
