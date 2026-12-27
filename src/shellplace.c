/*
 * SHELLPLACE.C
 *   The shell's place, on Windows XP.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "shellplace.h"
#include "openreg.h"
#include "util.h"

typedef BOOL (WINAPI *SETSHELLWINDOWPROC)(HWND hwnd);

static const WCHAR c_szPlaceClass[] = L"PMShellPlace";

static HWND s_hwndPlace;
static BOOL s_fWasSeparate;

static void PutSettingBack(void)
{
    if (!s_fWasSeparate)
        OpenReg_SetSeparateFolders(FALSE);
}

static LRESULT CALLBACK PlaceWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_ENDSESSION:
        /* Windows may end the program before anything else is done. */
        if (wParam)
            PutSettingBack();
        return 0;

    case WM_DESTROY:
        PutSettingBack();
        s_hwndPlace = NULL;
        return 0;
    }

    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

void ShellPlace_Take(BOOL fTake)
{
    SETSHELLWINDOWPROC pfnSetShellWindow;
    WNDCLASSW wc;

    if (!fTake)
    {
        if (s_hwndPlace != NULL)
            DestroyWindow(s_hwndPlace);
        return;
    }

    if (s_hwndPlace != NULL || Windows_IsAtLeast(6, 0) || GetShellWindow() != NULL)
        return;

    pfnSetShellWindow = (SETSHELLWINDOWPROC)(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetShellWindow");
    if (pfnSetShellWindow == NULL)
        return;

    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = PlaceWndProc;
    wc.hInstance = g_hInst;
    wc.lpszClassName = c_szPlaceClass;
    RegisterClassW(&wc);

    /* Not the frame: Windows keeps the shell window behind all others. */
    s_hwndPlace = CreateWindowExW(WS_EX_TOOLWINDOW, c_szPlaceClass, NULL, WS_POPUP, 0, 0, 0, 0, NULL, NULL, g_hInst, NULL);
    if (s_hwndPlace == NULL)
        return;

    s_fWasSeparate = OpenReg_SetSeparateFolders(TRUE);
    if (!pfnSetShellWindow(s_hwndPlace))
        DestroyWindow(s_hwndPlace);
}
