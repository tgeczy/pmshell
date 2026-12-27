/*
 * TASKS.C
 *   The windows a user would call open programs.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "tasks.h"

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

static BOOL IsTask(HWND hwnd)
{
    LONG lExStyle = GetWindowLongW(hwnd, GWL_EXSTYLE);
    HWND hwndOwner = GetWindow(hwnd, GW_OWNER);

    if (!IsWindowVisible(hwnd) || GetWindowTextLengthW(hwnd) == 0)
        return FALSE;

    /* A program may ask for its window to be listed, whatever else it is. */
    if (!(lExStyle & WS_EX_APPWINDOW))
    {
        if (lExStyle & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE))
            return FALSE;

        /* A dialog is reached through the window it belongs to, if that is in the list. */
        if (hwndOwner != NULL && IsTask(hwndOwner))
            return FALSE;
    }

    return !IsCloaked(hwnd);
}

static BOOL CALLBACK AddTask(HWND hwnd, LPARAM lParam)
{
    TASKLIST *ptl = (TASKLIST *)lParam;

    if (IsTask(hwnd))
        ptl->phwnd[ptl->c++] = hwnd;

    return ptl->c < ptl->cMax;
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
