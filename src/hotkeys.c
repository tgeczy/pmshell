/*
 * HOTKEYS.C
 *   The keys that work in every program when PMShell is the shell.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "hotkeys.h"
#include "desktop.h"
#include "apphost.h"
#include "itemops.h"
#include "notify.h"
#include "screensdlg.h"
#include "settings.h"
#include "switcher.h"
#include "sysint.h"
#include "traydlg.h"
#include "util.h"
#include "winkey.h"
#include "winx.h"

/* For keys whose second press takes the first one back: held down a moment longer, they would do that by themselves. */
#define ONCE_MODIFIERS  (MOD_WIN | MOD_NOREPEAT)

static const struct {
    int  id;
    UINT fModifiers;
    UINT vkKey;
    UINT idsName;
} c_aKeys[] = {
    { HOTKEY_RUN,         MOD_WIN,               'R',    IDS_KEY_RUN },
    { HOTKEY_FILEMANAGER, MOD_WIN,               'E',    IDS_KEY_FILEMANAGER },
    { HOTKEY_TRAYICONS,   MOD_WIN,               'B',    IDS_KEY_TRAYICONS },
    { HOTKEY_TRAYNOTES,   MOD_WIN,               'N',    IDS_KEY_TRAYNOTES },
    { HOTKEY_PMSHELL,     MOD_WIN,               'M',    IDS_KEY_PMSHELL },
    { HOTKEY_SETTINGS,    MOD_WIN,               'I',    IDS_KEY_SETTINGS },
    { HOTKEY_WINX,        ONCE_MODIFIERS,        'X',    IDS_KEY_WINX },
    { HOTKEY_DESKTOP,     ONCE_MODIFIERS,        'D',    IDS_KEY_DESKTOP },
    { HOTKEY_SCREENS,     MOD_WIN,               'P',    IDS_KEY_SCREENS },
    { HOTKEY_SWITCH,      MOD_ALT,               VK_TAB, IDS_KEY_SWITCH },
    { HOTKEY_SWITCHBACK,  MOD_ALT | MOD_SHIFT,   VK_TAB, IDS_KEY_SWITCHBACK },
    { HOTKEY_SWITCHSTAY,  MOD_ALT | MOD_CONTROL, VK_TAB, IDS_KEY_SWITCHSTAY },
};

static UINT s_fOwed;         /* a bit for each of c_aKeys that what runs apps has */

/* As a notification: a box would stand in the way at every sign-in. */
static void TellHeld(const WCHAR *pszKeys)
{
    NOTE note;

    ZeroMemory(&note, sizeof(note));
    Str_Copy(note.szTitle, ARRAYSIZE(note.szTitle), Str_Load(IDS_APPTITLE));
    wnsprintfW(note.szText, ARRAYSIZE(note.szText), Str_Load(IDS_KEYSHELD), pszKeys);
    Notify_ShowToast(&note);
}

void HotKeys_Take(BOOL fTake)
{
    WCHAR szHeld[256] = L"";
    BOOL fHasSwitcher = g_sysint.HasSwitcher();
    UINT i;

    s_fOwed = 0;

    for (i = 0; i < ARRAYSIZE(c_aKeys); i++)
    {
        if (fTake && c_aKeys[i].vkKey == VK_TAB && fHasSwitcher)
            continue;

        /* Windows 7 and older have no menu there. */
        if (fTake && c_aKeys[i].id == HOTKEY_WINX && !WinX_IsThere())
            continue;

        /* Before Windows 7 there is nothing to choose. */
        if (fTake && c_aKeys[i].id == HOTKEY_SCREENS && !g_sysint.CanChooseScreens())
            continue;

        if (g_sysint.TakeHotKey(c_aKeys[i].id, c_aKeys[i].fModifiers, c_aKeys[i].vkKey, fTake) || !fTake)
            continue;

        /* What runs apps opens Settings itself; it is there when PMShell has been restarted. */
        if (c_aKeys[i].id == HOTKEY_SETTINGS && g_sysint.HasAppHost())
            continue;

        /* It takes these as well, but shows nothing. */
        if (g_sysint.HasAppHost() && (c_aKeys[i].id == HOTKEY_WINX || c_aKeys[i].id == HOTKEY_DESKTOP ||
            c_aKeys[i].id == HOTKEY_SCREENS))
        {
            s_fOwed |= 1u << i;
            continue;
        }

        if (szHeld[0] != L'\0')
            Str_Cat(szHeld, ARRAYSIZE(szHeld), L", ");
        Str_Cat(szHeld, ARRAYSIZE(szHeld), Str_Load(c_aKeys[i].idsName));
    }

    if (szHeld[0] != L'\0')
        TellHeld(szHeld);

    g_sysint.WatchWinKey(fTake && (g_settings.fWinKey || g_sysint.HasAppHost()));
}

void HotKeys_Retry(void)
{
    UINT i;

    for (i = 0; s_fOwed != 0 && i < ARRAYSIZE(c_aKeys); i++)
    {
        if ((s_fOwed & (1u << i)) && g_sysint.TakeHotKey(c_aKeys[i].id, c_aKeys[i].fModifiers, c_aKeys[i].vkKey, TRUE))
            s_fOwed &= ~(1u << i);
    }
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

    case HOTKEY_FILEMANAGER:  Items_OpenFolders(g_hwndFrame);      break;
    case HOTKEY_SWITCH:       Switcher_Step(1, FALSE);             break;
    case HOTKEY_SWITCHBACK:   Switcher_Step(-1, FALSE);            break;
    case HOTKEY_SWITCHSTAY:   Switcher_Step(1, TRUE);              break;
    case HOTKEY_TRAYICONS:    TrayDlg_ShowIcons(NULL);             break;
    case HOTKEY_TRAYNOTES:    TrayDlg_ShowNotes(NULL);             break;
    case HOTKEY_PMSHELL:      WinKey_On();                         break;
    case HOTKEY_SETTINGS:     g_sysint.OpenApp(APP_SETTINGS);      break;
    case HOTKEY_WINX:         WinX_Show();                         break;
    case HOTKEY_DESKTOP:      Desktop_Show();                      break;
    case HOTKEY_SCREENS:      ScreensDlg_Show();                   break;
    case HOTKEY_SWITCHCANCEL: Switcher_Cancel();                   break;
    }
}
