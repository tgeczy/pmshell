/*
 * HOTKEYS.C
 *   The keys that work in every program when PMShell is the shell.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "hotkeys.h"
#include "apphost.h"
#include "itemops.h"
#include "settings.h"
#include "switcher.h"
#include "sysint.h"
#include "traydlg.h"
#include "winkey.h"

static const struct {
    int  id;
    UINT fModifiers;
    UINT vkKey;
} c_aKeys[] = {
    { HOTKEY_RUN,         MOD_WIN,               'R' },
    { HOTKEY_FILEMANAGER, MOD_WIN,               'E' },
    { HOTKEY_TRAYICONS,   MOD_WIN,               'B' },
    { HOTKEY_TRAYNOTES,   MOD_WIN,               'N' },
    { HOTKEY_PMSHELL,     MOD_WIN,               'M' },
    { HOTKEY_SETTINGS,    MOD_WIN,               'I' },
    { HOTKEY_SWITCH,      MOD_ALT,               VK_TAB },
    { HOTKEY_SWITCHBACK,  MOD_ALT | MOD_SHIFT,   VK_TAB },
    { HOTKEY_SWITCHSTAY,  MOD_ALT | MOD_CONTROL, VK_TAB },
};

void HotKeys_Take(BOOL fTake)
{
    BOOL fHasSwitcher = g_sysint.HasSwitcher();
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aKeys); i++)
    {
        if (fTake && c_aKeys[i].vkKey == VK_TAB && fHasSwitcher)
            continue;

        g_sysint.TakeHotKey(c_aKeys[i].id, c_aKeys[i].fModifiers, c_aKeys[i].vkKey, fTake);
    }

    g_sysint.WatchWinKey(fTake && (g_settings.fWinKey || g_sysint.HasAppHost()));
}

void HotKeys_UpdateWinKey(void)
{
    /* With apps comes Microsoft's Start menu, which the key must not open; see apphost.h. */
    g_sysint.WatchWinKey(g_sysint.IsShell() && (g_settings.fWinKey || g_sysint.HasAppHost()));
}

void HotKeys_On(int idHotKey)
{
    switch (idHotKey)
    {
    case HOTKEY_RUN:
        /* No owner: the dialog of a minimized window would be hidden with it. */
        g_sysint.ShowRunDialog(NULL);
        break;

    case HOTKEY_FILEMANAGER:  Items_OpenFileManager(g_hwndFrame);  break;
    case HOTKEY_SWITCH:       Switcher_Step(1, FALSE);             break;
    case HOTKEY_SWITCHBACK:   Switcher_Step(-1, FALSE);            break;
    case HOTKEY_SWITCHSTAY:   Switcher_Step(1, TRUE);              break;
    case HOTKEY_TRAYICONS:    TrayDlg_ShowIcons(NULL);             break;
    case HOTKEY_TRAYNOTES:    TrayDlg_ShowNotes(NULL);             break;
    case HOTKEY_PMSHELL:      WinKey_On();                         break;
    case HOTKEY_SETTINGS:     g_sysint.OpenApp(APP_SETTINGS);      break;
    case HOTKEY_SWITCHCANCEL: Switcher_Cancel();                   break;
    }
}
