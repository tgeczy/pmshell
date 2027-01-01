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
#include "desks.h"
#include "diskwatch.h"
#include "follow.h"
#include "frame.h"
#include "group.h"
#include "icons.h"
#include "search.h"
#include "settings.h"
#include "startmenu.h"
#include "switcher.h"
#include "minimized.h"
#include "editkeys.h"
#include "tabs.h"
#include "toolbar.h"
#include "tray.h"
#include "workspace.h"
#include "sysint.h"

HINSTANCE g_hInst;
HWND      g_hwndFrame;
HWND      g_hwndMDI;

static HACCEL s_hAccel;
static HHOOK  s_hHook;

/*
 * A dialog that belongs to no window, such as the tray icons or Run, leaves
 * PMShell free to be used behind it. But the messages then go through the
 * loop of the dialog, where none of PMShell's own keys would work.
 */
static LRESULT CALLBACK OnDialogMessage(int nCode, WPARAM wParam, LPARAM lParam)
{
    MSG *pmsg = (MSG *)lParam;

    if (nCode == MSGF_DIALOGBOX && pmsg->message >= WM_KEYFIRST && pmsg->message <= WM_KEYLAST &&
        (pmsg->hwnd == g_hwndFrame || IsChild(g_hwndFrame, pmsg->hwnd)))
    {
        App_ProcessMessage(pmsg);
        return TRUE;
    }

    if (nCode == MSGF_DIALOGBOX && Tabs_ProcessMessage(pmsg))
        return TRUE;

    return CallNextHookEx(s_hHook, nCode, wParam, lParam);
}

BOOL App_Init(void)
{
    INITCOMMONCONTROLSEX icc;

    g_hInst = GetModuleHandleW(NULL);

    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_TAB_CLASSES | ICC_HOTKEY_CLASS | ICC_STANDARD_CLASSES |
        ICC_PROGRESS_CLASS;
    InitCommonControlsEx(&icc);

    if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)))
        return FALSE;

    Settings_Load();
    StartMenu_Init();

    s_hAccel = LoadAcceleratorsW(g_hInst, MAKEINTRESOURCEW(IDA_ACCELS));
    if (s_hAccel == NULL || !GroupWnd_Register() || !Frame_Create())
        return FALSE;

    g_sysint.UpdateEnvironment();

    EditKeys_Start();
    s_hHook = SetWindowsHookExW(WH_MSGFILTER, OnDialogMessage, NULL, GetCurrentThreadId());

    Workspace_Load();
    Follow_Start();
    Frame_Show();
    return TRUE;
}

void App_ProcessMessage(MSG *pmsg)
{
    int nKey;

    if (Switcher_PreTranslate(pmsg) || Minimized_PreTranslate(pmsg))
        return;

    nKey = Toolbar_PreTranslate(pmsg);
    if (nKey == KEY_NORMAL)
        nKey = Search_PreTranslate(pmsg);

    if (nKey == KEY_CONSUMED)
        return;

    if (Icons_PreTranslate(pmsg))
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
    Desks_ShowAll();
    DiskWatch_Stop();
    Tray_Stop();

    if (s_hHook != NULL)
        UnhookWindowsHookEx(s_hHook);

    if (g_hwndFrame != NULL && IsWindow(g_hwndFrame))
        DestroyWindow(g_hwndFrame);

    CoUninitialize();
}
