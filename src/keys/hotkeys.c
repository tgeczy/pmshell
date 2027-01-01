/*
 * HOTKEYS.C
 *   The keys that work in every program when PMShell is the shell.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "hotkeys.h"
#include "appwatch.h"
#include "desktop.h"
#include "desks.h"
#include "apphost.h"
#include "itemops.h"
#include "notify.h"
#include "numberkeys.h"
#include "screensdlg.h"
#include "search.h"
#include "settings.h"
#include "shortcutkeys.h"
#include "switcher.h"
#include "dictation.h"
#include "inputpanel.h"
#include "minimized.h"
#include "sysint.h"
#include "traydlg.h"
#include "util.h"
#include "volumebox.h"
#include "winkey.h"
#include "winx.h"

/*
 * For keys that must not come again while they are held down: their second
 * press takes the first one back, or opens one window more each time.
 */
#define ONCE_MODIFIERS  (MOD_WIN | MOD_NOREPEAT)
#define HELD_MS         1500    /* longer than a held key takes to come again */

/* idsName is what the user hears if another program has it; 0 where that may be Windows itself, which then answers. */
static const struct {
    int  id;
    UINT fModifiers;
    UINT vkKey;
    UINT idsName;
} c_aKeys[] = {
    { HOTKEY_RUN,         ONCE_MODIFIERS,        'R',       IDS_KEY_RUN },
    { HOTKEY_FILEMANAGER, ONCE_MODIFIERS,        'E',       IDS_KEY_FILEMANAGER },
    { HOTKEY_TRAYICONS,   MOD_WIN,               'B',       IDS_KEY_TRAYICONS },
    { HOTKEY_TRAYNOTES,   MOD_WIN,               'N',       IDS_KEY_TRAYNOTES },
    { HOTKEY_MINIMIZED,   MOD_WIN,               'T',       IDS_KEY_MINIMIZED },
    { HOTKEY_PMSHELL,     MOD_WIN,               'M',       IDS_KEY_PMSHELL },
    { HOTKEY_SETTINGS,    MOD_WIN,               'I',       IDS_KEY_SETTINGS },
    { HOTKEY_WINX,        ONCE_MODIFIERS,        'X',       IDS_KEY_WINX },
    { HOTKEY_DESKTOP,     ONCE_MODIFIERS,        'D',       IDS_KEY_DESKTOP },
    { HOTKEY_SCREENS,     MOD_WIN,               'P',       0 },
    { HOTKEY_TASKS,       MOD_WIN,               VK_TAB,    0 },
    { HOTKEY_TASKLIST,    MOD_CONTROL,           VK_ESCAPE, 0 },
    { HOTKEY_FIND,        ONCE_MODIFIERS,        'S',       0 },
    { HOTKEY_FINDFILE,    ONCE_MODIFIERS,        'F',       0 },
    { HOTKEY_FINDANY,     ONCE_MODIFIERS,        'Q',       0 },
    { HOTKEY_SYSTEM,      ONCE_MODIFIERS,        VK_PAUSE,  0 },
    { HOTKEY_LANGUAGE,    ONCE_MODIFIERS,        VK_SPACE,  0 },
    { HOTKEY_EMOJI,       ONCE_MODIFIERS,        VK_OEM_PERIOD, 0 },
    { HOTKEY_EMOJITOO,    ONCE_MODIFIERS,        VK_OEM_1,  0 },
    { HOTKEY_CLIPBOARD,   ONCE_MODIFIERS,        'V',       0 },
    { HOTKEY_DICTATION,   ONCE_MODIFIERS,        'H',       0 },
    { HOTKEY_SWITCH,      MOD_ALT,               VK_TAB,    IDS_KEY_SWITCH },
    { HOTKEY_SWITCHBACK,  MOD_ALT | MOD_SHIFT,   VK_TAB,    IDS_KEY_SWITCHBACK },
    { HOTKEY_SWITCHSTAY,  MOD_ALT | MOD_CONTROL, VK_TAB,    IDS_KEY_SWITCHSTAY },
};

/* The panels of apps, where there are any. */
static BOOL IsForPanel(int id)
{
    return id == HOTKEY_EMOJI || id == HOTKEY_EMOJITOO || id == HOTKEY_CLIPBOARD;
}

static UINT s_fOwed;         /* a bit for each of c_aKeys that what runs apps has */

/* As a notification: a box would stand in the way at every sign-in. */
void HotKeys_TellHeld(const WCHAR *pszKeys)
{
    NOTE note;

    ZeroMemory(&note, sizeof(note));
    Str_Copy(note.szTitle, ARRAYSIZE(note.szTitle), Str_Load(IDS_APPTITLE));
    wnsprintfW(note.szText, ARRAYSIZE(note.szText), Str_Load(IDS_KEYSHELD), pszKeys);
    Notify_ShowToast(&note);
}

static void AddHeld(WCHAR *pszHeld, UINT cchHeld, UINT idsName)
{
    if (pszHeld[0] != L'\0')
        Str_Cat(pszHeld, cchHeld, L", ");
    Str_Cat(pszHeld, cchHeld, Str_Load(idsName));
}

/* TRUE if the list on Alt+Tab is ours: chosen so, or Windows has none. */
static BOOL IsSwitcherOurs(void)
{
    return g_settings.nAltTab != ALTTAB_WINDOWS || !g_sysint.HasSwitcher();
}

void HotKeys_UpdateSwitcher(void)
{
    BOOL fTake = g_sysint.IsShell() && IsSwitcherOurs();
    WCHAR szHeld[256] = L"";
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aKeys); i++)
    {
        if (!(c_aKeys[i].fModifiers & MOD_ALT))
            continue;

        /* We may have it already, and Windows gives it only once. */
        g_sysint.TakeHotKey(c_aKeys[i].id, c_aKeys[i].fModifiers, c_aKeys[i].vkKey, FALSE);
        if (fTake && !g_sysint.TakeHotKey(c_aKeys[i].id, c_aKeys[i].fModifiers, c_aKeys[i].vkKey, TRUE))
            AddHeld(szHeld, ARRAYSIZE(szHeld), c_aKeys[i].idsName);
    }

    if (szHeld[0] != L'\0')
        HotKeys_TellHeld(szHeld);
}

void HotKeys_Take(BOOL fTake)
{
    WCHAR szHeld[256] = L"";
    BOOL fSwitcher = IsSwitcherOurs();
    UINT i;

    s_fOwed = 0;

    for (i = 0; i < ARRAYSIZE(c_aKeys); i++)
    {
        if (fTake && (c_aKeys[i].fModifiers & MOD_ALT) && !fSwitcher)
            continue;

        /* Windows 7 and older have no menu there. */
        if (fTake && c_aKeys[i].id == HOTKEY_WINX && !WinX_IsThere())
            continue;

        /* Before Windows 7 there is nothing to choose. */
        if (fTake && c_aKeys[i].id == HOTKEY_SCREENS && !g_sysint.CanChooseScreens())
            continue;

        if (fTake && IsForPanel(c_aKeys[i].id) && !g_sysint.HasAppHost())
            continue;

        /* Windows XP has no speech recognition of its own. */
        if (fTake && c_aKeys[i].id == HOTKEY_DICTATION && !Windows_IsAtLeast(6, 0))
            continue;

        if (g_sysint.TakeHotKey(c_aKeys[i].id, c_aKeys[i].fModifiers, c_aKeys[i].vkKey, fTake) || !fTake)
            continue;

        /* What runs apps has these while it is there. It opens Settings itself, but shows nothing for the others. */
        if ((c_aKeys[i].id == HOTKEY_SETTINGS || c_aKeys[i].id == HOTKEY_WINX || c_aKeys[i].id == HOTKEY_DESKTOP) && g_sysint.HasAppHost())
        {
            s_fOwed |= 1u << i;
            continue;
        }

        if (c_aKeys[i].idsName == 0)
            continue;

        AddHeld(szHeld, ARRAYSIZE(szHeld), c_aKeys[i].idsName);
    }

    if (szHeld[0] != L'\0')
        HotKeys_TellHeld(szHeld);

    Desks_TakeKeys(fTake);
    NumberKeys_Take(fTake);
    g_sysint.WatchWinKey(fTake && (g_settings.nWinKey != WINKEY_NOTHING ||
        g_sysint.HasAppHost()));
}

void HotKeys_Retry(void)
{
    UINT i;

    for (i = 0; s_fOwed != 0 && i < ARRAYSIZE(c_aKeys); i++)
    {
        if ((s_fOwed & (1u << i)) && g_sysint.TakeHotKey(c_aKeys[i].id, c_aKeys[i].fModifiers, c_aKeys[i].vkKey, TRUE))
            s_fOwed &= ~(1u << i);
    }
    NumberKeys_Retry();
}

void HotKeys_UpdateWinKey(void)
{
    /* With apps comes Microsoft's Start menu, which the key must not open; see apphost.h. */
    g_sysint.WatchWinKey(g_sysint.IsShell() && (g_settings.nWinKey != WINKEY_NOTHING ||
        g_sysint.HasAppHost()));
}

/* What Windows+Pause shows: the name and the version of Windows, the processor and the memory. */
static void ShowSystem(void)
{
    if (g_sysint.HasAppHost())
        AppWatch_Open(L"ms-settings:about");
    else
        g_sysint.StartCommand(Windows_IsAtLeast(6, 0) ?
            L"control.exe /name Microsoft.System" : L"control.exe sysdm.cpl");
}

static void ShowNextLanguage(void)
{
    WCHAR szName[128];

    if (g_sysint.NextLanguage(szName, ARRAYSIZE(szName)))
        VolumeBox_ShowWords(Str_Load(IDS_KEYBOARD), szName);
}

static HHOOK s_hHeld;               /* waits for the key s_vkHeld to be let go */
static UINT  s_vkHeld;

static LRESULT CALLBACK OnKeyWhileHeld(int nCode, WPARAM wParam, LPARAM lParam)
{
    LRESULT lResult = CallNextHookEx(s_hHeld, nCode, wParam, lParam);

    if (nCode == HC_ACTION && (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) && s_hHeld != NULL &&
        ((const KBDLLHOOKSTRUCT *)lParam)->vkCode == s_vkHeld)
    {
        UnhookWindowsHookEx(s_hHeld);
        s_hHeld = NULL;
    }
    return lResult;
}

/*
 * Before Windows 7 a key that is held down comes again and again, but pressed
 * twice it is meant twice. The difference is that it comes up in between, and
 * that is seen by a hook.
 */
BOOL HotKeys_IsRepeat(UINT vkKey)
{
    static DWORD s_dwLast;
    BOOL fAgain = s_hHeld != NULL && s_vkHeld == vkKey && GetTickCount() - s_dwLast < HELD_MS;

    s_dwLast = GetTickCount();
    s_vkHeld = vkKey;
    if (!fAgain && s_hHeld == NULL && !Windows_IsAtLeast(6, 1) && g_sysint.IsKeyDown(vkKey))
        s_hHeld = SetWindowsHookExW(WH_KEYBOARD_LL, OnKeyWhileHeld, g_hInst, 0);
    return fAgain;
}

static void OnNewDesk(void)
{
    if (!HotKeys_IsRepeat(Desks_GetNewKey()))
        Desks_New();
}

void HotKeys_On(int idHotKey)
{
    switch (idHotKey)
    {
    case HOTKEY_RUN:
        /* No owner: the dialog of a minimized window would be hidden with it. */
        g_sysint.ShowRunDialog(NULL);
        break;

    case HOTKEY_FILEMANAGER:
        if (!HotKeys_IsRepeat('E'))
            Items_OpenFolders(g_hwndFrame);
        break;

    case HOTKEY_SWITCH:       Switcher_Step(1, FALSE);             break;
    case HOTKEY_SWITCHBACK:   Switcher_Step(-1, FALSE);            break;
    case HOTKEY_TASKS:
    case HOTKEY_TASKLIST:
    case HOTKEY_SWITCHSTAY:   Switcher_Step(1, TRUE);              break;
    case HOTKEY_FIND:
    case HOTKEY_FINDFILE:
    case HOTKEY_FINDANY:      Search_Show();                       break;
    case HOTKEY_SYSTEM:       ShowSystem();                        break;
    case HOTKEY_LANGUAGE:     ShowNextLanguage();                  break;
    case HOTKEY_EMOJI:
    case HOTKEY_EMOJITOO:     InputPanel_OnKey(INPUTPANEL_EMOJI);     break;
    case HOTKEY_CLIPBOARD:    InputPanel_OnKey(INPUTPANEL_CLIPBOARD); break;
    case HOTKEY_DICTATION:    Dictation_OnKey();                   break;
    case HOTKEY_TRAYICONS:    TrayDlg_ShowIcons(NULL);             break;
    case HOTKEY_TRAYNOTES:    TrayDlg_ShowNotes(NULL);             break;
    case HOTKEY_MINIMIZED:    Minimized_Show();                    break;
    case HOTKEY_PMSHELL:      WinKey_On();                         break;
    case HOTKEY_SETTINGS:     AppWatch_Open(APP_SETTINGS);      break;
    case HOTKEY_WINX:         WinX_Show();                         break;
    case HOTKEY_DESKTOP:      Desktop_Show();                      break;
    case HOTKEY_SCREENS:      ScreensDlg_Show();                   break;
    case HOTKEY_SWITCHCANCEL: Switcher_Cancel();                   break;
    case HOTKEY_DESKNEW:      OnNewDesk();                         break;
    case HOTKEY_DESKLEFT:     Desks_Step(-1);                      break;
    case HOTKEY_DESKRIGHT:    Desks_Step(1);                       break;
    case HOTKEY_DESKCLOSE:    Desks_Close();                       break;
    default:
        if (!NumberKeys_On(idHotKey))
            ShortcutKeys_On(idHotKey);
        break;
    }
}
