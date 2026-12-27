/*
 * APP.C
 *   The program as a whole: bringing it up, passing it one message, and
 *   taking it down.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "app.h"
#include "frame.h"
#include "group.h"
#include "search.h"
#include "settings.h"
#include "startmenu.h"
#include "switcher.h"
#include "toolbar.h"
#include "tray.h"
#include "workspace.h"

HINSTANCE g_hInst;
HWND      g_hwndFrame;
HWND      g_hwndMDI;

static HACCEL s_hAccel;

BOOL App_Init(void)
{
    INITCOMMONCONTROLSEX icc;

    g_hInst = GetModuleHandleW(NULL);

    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)))
        return FALSE;

    Settings_Load();
    StartMenu_Init();

    s_hAccel = LoadAcceleratorsW(g_hInst, MAKEINTRESOURCEW(IDA_ACCELS));
    if (s_hAccel == NULL || !GroupWnd_Register() || !Frame_Create())
        return FALSE;

    Workspace_Load();
    Frame_Show();
    return TRUE;
}

void App_ProcessMessage(MSG *pmsg)
{
    int nKey;

    if (Switcher_PreTranslate(pmsg))
        return;

    nKey = Toolbar_PreTranslate(pmsg);
    if (nKey == KEY_NORMAL)
        nKey = Search_PreTranslate(pmsg);

    if (nKey == KEY_CONSUMED)
        return;

    if (Workspace_PreTranslate(pmsg))
        return;

    if (TranslateMDISysAccel(g_hwndMDI, pmsg))
        return;

    if (nKey != KEY_NOACCEL && TranslateAcceleratorW(g_hwndFrame, s_hAccel, pmsg))
        return;

    TranslateMessage(pmsg);
    DispatchMessageW(pmsg);
}

void App_Shutdown(void)
{
    Tray_Stop();

    if (g_hwndFrame != NULL && IsWindow(g_hwndFrame))
        DestroyWindow(g_hwndFrame);

    CoUninitialize();
}
