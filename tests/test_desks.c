/*
 * TEST_DESKS.C
 *   More than one desktop. The programs are windows of another thread: what
 *   is on PMShell's own is on every desktop.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "apphost.h"
#include "desks.h"
#include "hotkeys.h"
#include "notify.h"
#include "resource.h"
#include "settings.h"
#include "shell.h"
#include "tasks.h"
#include "tray.h"
#include "volumebox.h"

enum { ALPHA, ALPHA_DIALOG, BETA, ASLEEP, GAMMA, WINDOWS };

#define CROWD 300                       /* more than anybody has open, one would think */

static HWND   s_ahwnd[WINDOWS];
static HWND   s_ahwndCrowd[CROWD];
static BOOL   s_fCrowd;
static BOOL   s_fCrowdMinimized;
static HANDLE s_hReady, s_hThread;
static DWORD  s_idThread;

static HWND OpenWindow(const WCHAR *pszTitle, HWND hwndOwner, BOOL fVisible)
{
    return CreateWindowExW(0, L"STATIC", pszTitle, WS_OVERLAPPEDWINDOW | (fVisible ? WS_VISIBLE : 0),
        0, 0, 100, 100, hwndOwner, NULL, NULL, NULL);
}

static DWORD WINAPI ProgramThread(void *pv)
{
    MSG msg;
    int i;

    /* Else they would open in front of the user. */
    if (!SetThreadDesktop((HDESK)pv))
    {
        SetEvent(s_hReady);
        return 0;
    }

    s_ahwnd[ALPHA] = OpenWindow(L"Alpha", NULL, TRUE);
    s_ahwnd[ALPHA_DIALOG] = OpenWindow(L"Save as", s_ahwnd[ALPHA], TRUE);
    s_ahwnd[BETA] = OpenWindow(L"Beta", NULL, TRUE);
    s_ahwnd[ASLEEP] = OpenWindow(L"In the tray", NULL, FALSE);
    s_ahwnd[GAMMA] = OpenWindow(L"Gamma", NULL, FALSE);
    for (i = 0; s_fCrowd && i < CROWD; i++)
    {
        /* None comes to the front for a moment: for so many that takes longer than the test waits. */
        s_ahwndCrowd[i] = OpenWindow(L"One of many", NULL, FALSE);
        ShowWindow(s_ahwndCrowd[i], s_fCrowdMinimized ? SW_SHOWMINNOACTIVE : SW_SHOWNA);
    }
    PeekMessageW(&msg, NULL, 0, 0, PM_NOREMOVE);
    SetEvent(s_hReady);

    while (GetMessageW(&msg, NULL, 0, 0) > 0)
        DispatchMessageW(&msg);

    for (i = 0; s_fCrowd && i < CROWD; i++)
        DestroyWindow(s_ahwndCrowd[i]);
    for (i = WINDOWS; i-- > 0;)
        DestroyWindow(s_ahwnd[i]);
    return 0;
}

/* A window that comes to the front asks the one that was there, and that may be one of ours. */
static void WaitAnswering(HANDLE hObject)
{
    DWORD dwBegan = GetTickCount();

    while (GetTickCount() - dwBegan < 5000 &&
        MsgWaitForMultipleObjects(1, &hObject, FALSE, 100, QS_ALLINPUT) != WAIT_OBJECT_0)
        Pump();
}

static void Begin(void)
{
    Fixture_Reset();
    g_outside.fIsShell = TRUE;
    ZeroMemory(s_ahwnd, sizeof(s_ahwnd));
    s_hReady = CreateEventW(NULL, FALSE, FALSE, NULL);
    s_hThread = CreateThread(NULL, 0, ProgramThread, GetThreadDesktop(GetCurrentThreadId()), 0, &s_idThread);
    WaitAnswering(s_hReady);
    CHECK(s_ahwnd[ALPHA] != NULL);
    Desks_TakeKeys(TRUE);
}

static void End(void)
{
    Desks_ShowAll();
    Desks_TakeKeys(FALSE);
    PostThreadMessageW(s_idThread, WM_QUIT, 0, 0);
    WaitAnswering(s_hThread);
    CloseHandle(s_hThread);
    CloseHandle(s_hReady);
    Pump();
}

/* The windows do what they are asked in their own time. */
static BOOL IsShown(int iWindow, BOOL fShown)
{
    int i;

    for (i = 0; i < 100 && IsWindowVisible(s_ahwnd[iWindow]) != fShown; i++)
        Sleep(10);
    return IsWindowVisible(s_ahwnd[iWindow]) == fShown;
}

static void OpenGamma(void)
{
    ShowWindowAsync(s_ahwnd[GAMMA], SW_SHOWNA);
    CHECK(IsShown(GAMMA, TRUE));
}

static void Press(int idHotKey)
{
    SendMessageW(g_hwndFrame, WM_HOTKEY, (WPARAM)idHotKey, 0);
    Pump();
}

static HWND List(void)
{
    HWND hwnd = FindWindowW(L"PMShellSwitcher", NULL);

    return hwnd ? FindWindowExW(hwnd, NULL, L"TaskSwitcherWnd", NULL) : NULL;
}

/* The line of the list with this in it, or -1. */
static int FindLine(const WCHAR *pszText)
{
    WCHAR szText[256];
    int i;

    for (i = 0; i < ListView_GetItemCount(List()); i++)
    {
        LVITEMW lvi;

        ZeroMemory(&lvi, sizeof(lvi));
        lvi.pszText = szText;
        lvi.cchTextMax = ARRAYSIZE(szText);
        SendMessageW(List(), LVM_GETITEMTEXTW, (WPARAM)i, (LPARAM)&lvi);
        if (lstrcmpW(szText, pszText) == 0)
            return i;
    }
    return -1;
}

static int CountCrowd(BOOL fShown)
{
    int c = 0;
    int i;

    for (i = 0; i < CROWD; i++)
        c += IsWindowVisible(s_ahwndCrowd[i]) == fShown;
    return c;
}

static BOOL IsCrowdShown(BOOL fShown)
{
    int i;

    for (i = 0; i < 200 && CountCrowd(fShown) < CROWD; i++)
        Sleep(10);
    return CountCrowd(fShown) == CROWD;
}

static void however_many_windows_there_are_all_of_them_come_back(void)
{
    s_fCrowd = TRUE;
    Begin();
    CHECK(IsCrowdShown(TRUE));

    Press(HOTKEY_DESKNEW);
    CHECK(IsCrowdShown(FALSE));
    CHECK(IsShown(ALPHA, FALSE));
    Press(HOTKEY_DESKLEFT);
    CHECK(IsCrowdShown(TRUE));
    CHECK(IsShown(ALPHA, TRUE));

    End();
    s_fCrowd = FALSE;
}

static void a_new_desktop_is_empty_and_the_windows_are_on_the_one_before(void)
{
    Begin();
    ShowWindowAsync(s_ahwnd[BETA], SW_SHOWMINNOACTIVE);
    Sleep(50);

    Press(HOTKEY_DESKNEW);
    CHECK_INT(Desks_Count(), 2);
    CHECK_INT(Desks_Current(), 2);
    CHECK(IsShown(ALPHA, FALSE));
    CHECK(IsShown(ALPHA_DIALOG, FALSE));
    CHECK(IsShown(BETA, FALSE));
    CHECK(IsWindowVisible(g_hwndFrame));
    CHECK(g_outside.hwndSwitchedTo == g_hwndFrame);

    /* What its program has hidden stays so, and a minimized one is minimized. */
    OpenGamma();
    Press(HOTKEY_DESKLEFT);
    CHECK_INT(Desks_Current(), 1);
    CHECK(IsShown(ALPHA, TRUE));
    CHECK(IsShown(ALPHA_DIALOG, TRUE));
    CHECK(IsShown(BETA, TRUE));
    CHECK(IsIconic(s_ahwnd[BETA]));
    CHECK(IsShown(GAMMA, FALSE));
    CHECK(!IsWindowVisible(s_ahwnd[ASLEEP]));
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[ALPHA]);

    /* It goes round. */
    Press(HOTKEY_DESKLEFT);
    CHECK_INT(Desks_Current(), 2);
    CHECK(IsShown(GAMMA, TRUE));
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[GAMMA]);
    End();
}

static HWND DeskList(void)
{
    HWND hwnd = FindWindowW(L"PMShellSwitcher", NULL);

    return hwnd ? FindWindowExW(hwnd, NULL, WC_LISTVIEWW, NULL) : NULL;
}

static void PressIn(HWND hwnd, UINT vkKey)
{
    SendMessageW(hwnd, WM_KEYDOWN, vkKey, 0);
    Pump();
}

/* Not the uppermost: Windows puts the window of an app further down when it is hidden. */
static void going_back_leads_to_the_window_that_was_in_front(void)
{
    Begin();
    g_outside.hwndFront = s_ahwnd[ALPHA];
    Press(HOTKEY_DESKNEW);
    g_outside.hwndFront = g_hwndFrame;
    Press(HOTKEY_DESKLEFT);
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[ALPHA]);

    /* Only once: the next time it was PMShell itself. */
    Press(HOTKEY_DESKRIGHT);
    Press(HOTKEY_DESKLEFT);
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[BETA]);

    /* The same for whoever leaves by way of the list. */
    g_outside.hwndFront = s_ahwnd[ALPHA];
    Press(HOTKEY_TASKS);
    g_outside.hwndFront = FindWindowW(L"PMShellSwitcher", NULL);
    PressIn(DeskList(), VK_RIGHT);
    PressIn(DeskList(), VK_RETURN);
    CHECK_INT(Desks_Current(), 2);
    g_outside.hwndFront = g_hwndFrame;
    Press(HOTKEY_DESKLEFT);
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[ALPHA]);
    End();
}

/* It is still to be seen when the user is back already, and does not go to the other desktop for that. */
static void a_program_that_is_slow_to_hide_stays_on_its_desktop(void)
{
    Begin();
    g_outside.hwndSlow = s_ahwnd[ALPHA];
    Press(HOTKEY_DESKNEW);
    CHECK(GetPropW(s_ahwnd[ALPHA], L"PMShell.Desk") != NULL);
    Press(HOTKEY_DESKLEFT);
    CHECK_INT(Desks_Current(), 1);
    CHECK(GetPropW(s_ahwnd[ALPHA], L"PMShell.Desk") == NULL);
    End();
}

static BOOL IsDesk(int iDesk, UINT fState)
{
    return (ListView_GetItemState(DeskList(), iDesk, fState) & fState) == fState;
}

static void the_list_that_stays_begins_with_the_desktops(void)
{
    Begin();

    /* With one there is nothing to choose. */
    Press(HOTKEY_TASKS);
    CHECK(List() != NULL && DeskList() == NULL && GetFocus() == List());
    PressIn(List(), VK_ESCAPE);

    Press(HOTKEY_DESKNEW);
    OpenGamma();
    CHECK(IsShown(BETA, FALSE));

    /* Alt+Tab is for this one. */
    g_outside.fAltDown = TRUE;
    Press(HOTKEY_SWITCH);
    Sleep(130);
    Pump();
    CHECK(DeskList() == NULL);
    CHECK(FindLine(L"Gamma") >= 0);
    CHECK_INT(FindLine(L"Alpha"), -1);
    PressIn(List(), VK_ESCAPE);
    g_outside.fAltDown = FALSE;

    /* The one the user is on is selected, and its windows are listed. */
    Press(HOTKEY_TASKS);
    CHECK_INT(ListView_GetItemCount(DeskList()), 2);
    CHECK(GetFocus() == DeskList());
    CHECK(IsDesk(1, LVIS_FOCUSED | LVIS_SELECTED));
    CHECK(FindLine(L"Gamma") >= 0);
    CHECK_INT(FindLine(L"Alpha"), -1);

    /* An arrow only goes to the other one. Enter selects it, and goes on to its windows. */
    PressIn(DeskList(), VK_LEFT);
    CHECK(IsDesk(0, LVIS_FOCUSED));
    CHECK(!IsDesk(0, LVIS_SELECTED));
    CHECK(FindLine(L"Gamma") >= 0);
    PressIn(DeskList(), VK_RETURN);
    CHECK(IsDesk(0, LVIS_FOCUSED | LVIS_SELECTED));
    CHECK(!IsDesk(1, LVIS_SELECTED));
    CHECK(GetFocus() == List());
    CHECK_INT(ListView_GetNextItem(List(), -1, LVNI_FOCUSED), 0);
    CHECK_INT(FindLine(L"Gamma"), -1);
    CHECK(FindLine(L"Beta") >= 0);
    CHECK_INT(FindLine(L"In the tray"), -1);
    CHECK_INT(Desks_Current(), 2);

    /* Tab goes round them and the button. The list looks after a moment which windows have gone. */
    PressIn(List(), VK_TAB);
    PressIn(GetFocus(), VK_TAB);
    CHECK(GetFocus() == DeskList());
    PressIn(DeskList(), VK_TAB);
    CHECK(GetFocus() == List());
    Sleep(60);
    Pump();
    CHECK(FindLine(L"Alpha") >= 0);

    /* Enter goes there. */
    ListView_SetItemState(List(), FindLine(L"Alpha"), LVIS_FOCUSED, LVIS_FOCUSED);
    PressIn(List(), VK_RETURN);
    CHECK_INT(Desks_Current(), 1);
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[ALPHA]);
    CHECK(IsShown(ALPHA, TRUE));
    CHECK(IsShown(GAMMA, FALSE));

    /* To one with nothing on it one goes at once. */
    Press(HOTKEY_DESKNEW);
    Press(HOTKEY_DESKRIGHT);
    CHECK_INT(Desks_Current(), 1);
    Press(HOTKEY_TASKS);
    PressIn(DeskList(), VK_END);
    PressIn(DeskList(), VK_RETURN);
    CHECK(List() == NULL);
    CHECK_INT(Desks_Current(), 3);

    /* Also if its windows have gone while they were listed. */
    Press(HOTKEY_TASKS);
    PressIn(DeskList(), VK_LEFT);
    PressIn(DeskList(), VK_RETURN);
    CHECK(GetFocus() == List());
    PostMessageW(s_ahwnd[GAMMA], WM_CLOSE, 0, 0);
    Sleep(150);
    Pump();
    CHECK(GetFocus() == DeskList());
    PressIn(DeskList(), VK_RETURN);
    CHECK_INT(Desks_Current(), 2);

    /* A list of three desktops is out of date when one is closed. */
    Press(HOTKEY_TASKS);
    Press(HOTKEY_DESKCLOSE);
    CHECK(DeskList() == NULL);
    End();
}

static HWND NewButton(void)
{
    HWND hwnd = FindWindowW(L"PMShellSwitcher", NULL);

    return hwnd ? FindWindowExW(hwnd, NULL, L"BUTTON", NULL) : NULL;
}

static void a_new_desktop_is_made_from_the_list_that_stays(void)
{
    int nMost = g_settings.nDesksMost;

    /* With one desktop there is none, and Alt+W does nothing. */
    Begin();
    Press(HOTKEY_TASKS);
    CHECK(List() != NULL && NewButton() == NULL);
    Key(VK_TAB, 0);
    SendMessageW(List(), WM_SYSCHAR, L'w', 0);
    CHECK_INT(Desks_Count(), 1);
    PressIn(List(), VK_ESCAPE);

    Press(HOTKEY_DESKNEW);
    OpenGamma();

    /* After the two lists, and Shift+Tab goes the other way round. */
    Press(HOTKEY_TASKS);
    CHECK_STR(AccessibleName(NewButton()), L"New desktop");
    Key(VK_TAB, 0);
    CHECK(GetFocus() == List());
    Key(VK_TAB, 0);
    CHECK(GetFocus() == NewButton());
    Key(VK_TAB, 0);
    CHECK(GetFocus() == DeskList());
    Key(VK_TAB, WITH_SHIFT);
    CHECK(GetFocus() == NewButton());
    Key(VK_TAB, WITH_SHIFT);
    CHECK(GetFocus() == List());

    /* Enter on it makes one, and the way back leads to what was in front, not to the list. */
    PressIn(List(), VK_ESCAPE);
    Press(HOTKEY_DESKLEFT);
    g_outside.hwndFront = s_ahwnd[ALPHA];
    Press(HOTKEY_TASKS);
    g_outside.hwndFront = FindWindowW(L"PMShellSwitcher", NULL);
    SetFocus(NewButton());
    Key(VK_RETURN, 0);
    CHECK(List() == NULL);
    CHECK_INT(Desks_Count(), 3);
    CHECK_INT(Desks_Current(), 3);
    g_outside.hwndFront = g_hwndFrame;
    Press(HOTKEY_DESKRIGHT);
    CHECK_INT(Desks_Current(), 1);
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[ALPHA]);

    /* So does Alt+W in a list. At the limit there is no button. */
    g_settings.nDesksMost = 4;
    Press(HOTKEY_TASKS);
    SendMessageW(DeskList(), WM_SYSCHAR, L'w', 0);
    Pump();
    CHECK_INT(Desks_Current(), 4);
    Press(HOTKEY_TASKS);
    CHECK(DeskList() != NULL && NewButton() == NULL);
    PressIn(DeskList(), VK_ESCAPE);
    g_settings.nDesksMost = nMost;
    End();
}

static void the_windows_of_a_closed_desktop_stay_open(void)
{
    Begin();
    Press(HOTKEY_DESKNEW);
    Press(HOTKEY_DESKNEW);
    OpenGamma();
    Press(HOTKEY_DESKLEFT);
    CHECK(IsShown(GAMMA, FALSE));

    /* The second of three: what was on the third is on the second then. */
    Press(HOTKEY_DESKCLOSE);
    CHECK_INT(Desks_Count(), 2);
    CHECK_INT(Desks_Current(), 1);
    CHECK(IsShown(ALPHA, TRUE));
    CHECK_INT(Desks_GetOf(s_ahwnd[GAMMA]), 2);

    /* The first: the other one comes to it. */
    Press(HOTKEY_DESKCLOSE);
    CHECK_INT(Desks_Count(), 1);
    CHECK(IsShown(GAMMA, TRUE));
    CHECK(IsShown(BETA, TRUE));
    End();
}

/* Of the one that crashed there is only the mark on the windows. */
static void no_window_is_lost_when_pmshell_crashes_or_ends(void)
{
    Begin();
    SetPropW(s_ahwnd[ASLEEP], L"PMShell.Desk", (HANDLE)(UINT_PTR)0x103);
    Shell_Arrived();
    CHECK(IsShown(ASLEEP, TRUE));
    CHECK(GetPropW(s_ahwnd[ASLEEP], L"PMShell.Desk") == NULL);

    Press(HOTKEY_DESKNEW);
    CHECK(IsShown(ALPHA, FALSE));
    Shell_GiveUp();
    CHECK(IsShown(ALPHA, TRUE));
    CHECK_INT(Desks_Count(), 1);

    /* The keys are Explorer's then. */
    Press(HOTKEY_DESKNEW);
    HotKeys_Take(FALSE);
    Shell_GiveUp();
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKNEW] == 0);
    End();
}

/* As Settings does it, or a program that is started a second time. */
static void a_hidden_window_that_comes_to_the_front_is_gone_to(void)
{
    Begin();
    Press(HOTKEY_DESKNEW);
    OpenGamma();
    CHECK(IsShown(ALPHA_DIALOG, FALSE));

    g_outside.hwndFront = s_ahwnd[BETA];
    Desks_OnFront(s_ahwnd[ALPHA]);          /* out of date */
    CHECK_INT(Desks_Current(), 2);

    /* So soon it is only Windows, which looks for another one while they are being hidden. */
    g_outside.hwndSwitchedTo = NULL;
    Desks_OnFront(s_ahwnd[BETA]);
    CHECK_INT(Desks_Current(), 2);
    CHECK(g_outside.hwndSwitchedTo == g_hwndFrame);

    Sleep(520);
    Desks_OnFront(s_ahwnd[BETA]);
    CHECK_INT(Desks_Current(), 1);
    CHECK(IsShown(BETA, TRUE));
    CHECK(IsShown(GAMMA, FALSE));

    /* A question of a hidden window comes up by itself. */
    Press(HOTKEY_DESKRIGHT);
    CHECK(IsShown(ALPHA_DIALOG, FALSE));
    RemovePropW(s_ahwnd[ALPHA_DIALOG], L"PMShell.Desk");
    ShowWindowAsync(s_ahwnd[ALPHA_DIALOG], SW_SHOWNA);
    CHECK(IsShown(ALPHA_DIALOG, TRUE));
    Sleep(520);
    g_outside.hwndFront = s_ahwnd[ALPHA_DIALOG];
    Desks_OnFront(s_ahwnd[ALPHA_DIALOG]);
    CHECK_INT(Desks_Current(), 1);
    CHECK(IsShown(ALPHA, TRUE));
    CHECK(IsShown(ALPHA_DIALOG, TRUE));
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[ALPHA_DIALOG]);
    End();
}

static void a_window_that_cannot_be_hidden_is_on_every_desktop(void)
{
    Begin();
    g_outside.hwndCannotHide = s_ahwnd[BETA];
    Press(HOTKEY_DESKNEW);
    CHECK(IsShown(ALPHA, FALSE));
    CHECK(IsWindowVisible(s_ahwnd[BETA]));
    CHECK_INT(Desks_GetOf(s_ahwnd[BETA]), 0);
    CHECK(GetPropW(s_ahwnd[BETA], L"PMShell.Desk") == NULL);
    End();
}

/* With one desktop the arrows are for whoever wants them. */
static void the_arrows_are_taken_only_with_a_second_desktop(void)
{
    Begin();
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKNEW] == (MOD_WIN | MOD_CONTROL | MOD_NOREPEAT));
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKLEFT] == 0);
    Press(HOTKEY_DESKNEW);
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKLEFT] == (MOD_WIN | MOD_CONTROL | MOD_NOREPEAT));

    /* Another program has it: that is said, once. */
    g_outside.idKeyHeld = HOTKEY_DESKLEFT;
    g_settings.nDeskKeys = DESKKEYS_WINCTRLALT;
    Desks_TakeKeys(TRUE);
    Desks_TakeKeys(TRUE);
    CHECK(Notify_Get(0) != NULL && StrStrW(Notify_Get(0)->szText, L"Windows+Ctrl+Alt+") != NULL);
    CHECK(Notify_Get(1) == NULL || StrStrW(Notify_Get(1)->szText, L"Windows+Ctrl+Alt+") == NULL);
    g_outside.idKeyHeld = 0;
    Desks_TakeKeys(TRUE);
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKLEFT] == (MOD_WIN | MOD_CONTROL | MOD_ALT | MOD_NOREPEAT));
    g_settings.nDeskKeys = DESKKEYS_WINCTRLSHIFT;
    Desks_TakeKeys(TRUE);
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKLEFT] == (MOD_WIN | MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT));
    CHECK_INT(Desks_GetNewKey(), 'D');
    g_settings.nDeskKeys = DESKKEYS_NONE;
    Desks_TakeKeys(TRUE);
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKNEW] == 0);
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKLEFT] == 0);
    g_settings.nDeskKeys = DESKKEYS_WINCTRL;
    Desks_TakeKeys(TRUE);

    Press(HOTKEY_DESKCLOSE);
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKLEFT] == 0);
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKNEW] != 0);
    End();
}

/* What runs apps would take the arrows for itself as it starts, and keep them from us. */
static void the_arrows_are_taken_before_the_host_of_apps_starts(void)
{
    Begin();
    SendMessageW(g_hwndFrame, WM_HOSTKEYS, TRUE, 0);
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKLEFT] == (MOD_WIN | MOD_CONTROL | MOD_NOREPEAT));
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKCLOSE] != 0);
    SendMessageW(g_hwndFrame, WM_HOSTKEYS, FALSE, 0);
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKLEFT] == 0);

    /* It was there first: they are asked for again until it has gone. */
    g_outside.idKeyHeld = HOTKEY_DESKLEFT;
    Press(HOTKEY_DESKNEW);
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKLEFT] == 0);
    g_outside.idKeyHeld = 0;
    SendMessageW(g_hwndFrame, WM_TIMER, IDT_APPWATCH, 0);
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKLEFT] != 0);
    End();
}

static void settings_open_on_another_desktop_are_gone_to(void)
{
    Begin();
    Press(HOTKEY_DESKNEW);
    CHECK_INT(Desks_Current(), 2);
    g_outside.hwndSettings = s_ahwnd[ALPHA];
    g_outside.hwndFront = g_hwndFrame;
    Press(HOTKEY_SETTINGS);
    SendMessageW(g_hwndFrame, WM_TIMER, IDT_APPWATCH, 0);
    CHECK_INT(Desks_Current(), 1);
    CHECK(IsShown(ALPHA, TRUE));
    End();
}

static HWND Strip(void)
{
    return FindWindowW(L"PMShellMinimized", NULL);
}

static HWND StripList(void)
{
    return GetDlgItem(Strip(), IDC_MINIMIZED);
}

/* c windows are in it, after a moment; with none there is nothing to be seen. */
static BOOL HasIcons(int c)
{
    int i;

    for (i = 0; i < 100; i++)
    {
        Pump();
        if (SendMessageW(StripList(), LB_GETCOUNT, 0, 0) == c && !IsWindowVisible(Strip()) == (c == 0))
            return TRUE;
        Sleep(20);
    }

    return FALSE;
}

static void DoubleClick(HWND hwnd, int x, int y)
{
    SendMessageW(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
    SendMessageW(hwnd, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
    SendMessageW(hwnd, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(x, y));
    SendMessageW(hwnd, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
    Pump();
}

/* Found by a user with a touch screen: a finger on the icons had nothing read out, and between them it fell through. */
static void a_finger_finds_each_minimized_window(void)
{
    RECT rc, rcStrip;
    int i;

    Begin();
    Tray_Start();
    CHECK(Strip() != NULL && HasIcons(0));
    ShowWindowAsync(s_ahwnd[ALPHA], SW_SHOWMINNOACTIVE);
    CHECK(HasIcons(1));
    ShowWindowAsync(s_ahwnd[BETA], SW_SHOWMINNOACTIVE);
    CHECK(HasIcons(2));

    /* All of each place belongs to its window: the corners too, and what is between the picture and the name. */
    for (i = 0; i < 2; i++)
    {
        const WCHAR *pszName = i == 0 ? L"Alpha, minimized, 1 of 2" : L"Beta, minimized, 2 of 2";

        SendMessageW(StripList(), LB_GETITEMRECT, (WPARAM)i, (LPARAM)&rc);
        CHECK(rc.right - rc.left >= GetSystemMetrics(SM_CXICONSPACING));
        CHECK_STR(AccessibleNameAt(StripList(), rc.left + 1, rc.top + 1), pszName);
        CHECK_STR(AccessibleNameAt(StripList(), rc.right - 2, rc.bottom - 2), pszName);
        CHECK_STR(AccessibleNameAt(StripList(), (rc.left + rc.right) / 2, GetSystemMetrics(SM_CYICON) + 5), pszName);
    }

    /* Nothing of the window is beside them. */
    GetClientRect(Strip(), &rcStrip);
    CHECK_INT(rcStrip.right, rc.right);

    DoubleClick(StripList(), 10, 10);
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[ALPHA]);
    CHECK(AccessibleAct(StripList(), 2));
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[BETA]);

    /* Those of another desktop are there. */
    Press(HOTKEY_DESKNEW);
    CHECK(HasIcons(0));
    Press(HOTKEY_DESKLEFT);
    CHECK(HasIcons(2));
    ShowWindowAsync(s_ahwnd[ALPHA], SW_SHOWNOACTIVATE);
    CHECK(HasIcons(1));
    Tray_Stop();
    CHECK(Strip() == NULL);
    End();
}

static const WCHAR *ChosenInStrip(void)
{
    static WCHAR s_szText[200];

    s_szText[0] = L'\0';
    SendMessageW(StripList(), LB_GETTEXT, (WPARAM)SendMessageW(StripList(), LB_GETCURSEL, 0, 0), (LPARAM)s_szText);
    return s_szText;
}

static void windows_t_goes_to_the_minimized_windows(void)
{
    WCHAR szText[200];

    Begin();
    Tray_Start();
    CHECK(HasIcons(0));

    /* With none there it says so, and nobody is sent anywhere. */
    g_outside.hwndFront = s_ahwnd[GAMMA];
    g_outside.hwndSwitchedTo = NULL;
    Press(HOTKEY_MINIMIZED);
    CHECK(g_outside.hwndSwitchedTo == NULL);
    CHECK(FindWindowExW(FindWindowW(VOLUMEBOX_CLASS, L"Minimized windows"), NULL, L"STATIC", L"none") != NULL);

    ShowWindowAsync(s_ahwnd[ALPHA], SW_SHOWMINNOACTIVE);
    CHECK(HasIcons(1));
    ShowWindowAsync(s_ahwnd[BETA], SW_SHOWMINNOACTIVE);
    CHECK(HasIcons(2));
    ShowWindowAsync(s_ahwnd[GAMMA], SW_SHOWNOACTIVATE);

    Press(HOTKEY_MINIMIZED);
    CHECK(GetFocus() == StripList());
    CHECK_STR(ChosenInStrip(), L"Alpha, minimized, 1 of 2");
    PressIn(StripList(), VK_RIGHT);
    CHECK_STR(ChosenInStrip(), L"Beta, minimized, 2 of 2");
    PressIn(StripList(), VK_UP);
    CHECK_STR(ChosenInStrip(), L"Alpha, minimized, 1 of 2");
    SendMessageW(StripList(), WM_CHAR, 'b', 0);
    CHECK_STR(ChosenInStrip(), L"Beta, minimized, 2 of 2");

    /* One that changes its title meanwhile has the new one as soon as the user has gone on. */
    SetWindowTextW(s_ahwnd[ALPHA], L"Alpha 2");
    SendMessageW(Strip(), WM_TIMER, 1, 0);
    SendMessageW(Strip(), WM_TIMER, 1, 0);
    SendMessageW(Strip(), WM_ACTIVATE, WA_INACTIVE, 0);
    SendMessageW(Strip(), WM_TIMER, 1, 0);
    SendMessageW(StripList(), LB_GETTEXT, 0, (LPARAM)szText);
    CHECK_STR(szText, L"Alpha 2, minimized, 1 of 2");
    SetWindowTextW(s_ahwnd[ALPHA], L"Alpha");
    SendMessageW(Strip(), WM_TIMER, 1, 0);
    SendMessageW(Strip(), WM_ACTIVATE, WA_ACTIVE, 0);

    /* Escape and Alt+F4 go back, and the icons stay. */
    PressIn(StripList(), VK_ESCAPE);
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[GAMMA]);
    g_outside.hwndSwitchedTo = NULL;
    SendMessageW(Strip(), WM_CLOSE, 0, 0);
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[GAMMA]);

    PressIn(StripList(), VK_RETURN);
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[BETA]);

    /* The one it is on goes: to its neighbour. The last one goes: back to where the user was. */
    ShowWindowAsync(s_ahwnd[BETA], SW_SHOWNOACTIVATE);
    CHECK(HasIcons(1));
    CHECK_STR(ChosenInStrip(), L"Alpha, minimized, 1 of 1");
    g_outside.hwndSwitchedTo = NULL;
    ShowWindowAsync(s_ahwnd[ALPHA], SW_SHOWNOACTIVATE);
    CHECK(HasIcons(0));
    CHECK(g_outside.hwndSwitchedTo == s_ahwnd[GAMMA]);

    Tray_Stop();
    End();
}

static BOOL IsSeen(int iItem)
{
    RECT rcItem, rcList;

    GetClientRect(StripList(), &rcList);
    return SendMessageW(StripList(), LB_GETITEMRECT, (WPARAM)iItem, (LPARAM)&rcItem) != LB_ERR &&
        rcItem.left >= 0 && rcItem.right <= rcList.right;
}

static void more_minimized_windows_than_fit_are_turned_to(void)
{
    HWND hwndNext, hwndPrevious;
    WCHAR szText[64], szWant[64];
    RECT rc;
    int i, cAll, cShown;

    s_fCrowd = TRUE;
    s_fCrowdMinimized = TRUE;
    Begin();
    CHECK(IsIconic(s_ahwndCrowd[CROWD - 1]));
    Tray_Start();

    hwndNext = GetDlgItem(Strip(), IDC_MINIMIZEDNEXT);
    hwndPrevious = GetDlgItem(Strip(), IDC_MINIMIZEDPREVIOUS);
    cAll = (int)SendMessageW(StripList(), LB_GETCOUNT, 0, 0);
    SendMessageW(StripList(), LB_GETITEMRECT, 0, (LPARAM)&rc);
    i = rc.right;
    GetClientRect(StripList(), &rc);
    cShown = rc.right / i;
    CHECK(cShown > 1 && cShown < cAll && rc.right % i == 0);
    GetClientRect(Strip(), &rc);
    CHECK(rc.right <= GetSystemMetrics(SM_CXSCREEN) && rc.bottom < 3 * GetSystemMetrics(SM_CYICONSPACING));

    /* The buttons say how many are on their side, and turn to the next ones, with the keyboard on the first of them. */
    CHECK(IsWindowEnabled(hwndNext) && !IsWindowEnabled(hwndPrevious));
    wnsprintfW(szWant, ARRAYSIZE(szWant), L"Next, %d more", cAll - cShown);
    CHECK_STR(AccessibleName(hwndNext), szWant);
    SendMessageW(hwndNext, BM_CLICK, 0, 0);
    Pump();
    CHECK_INT(SendMessageW(StripList(), LB_GETCURSEL, 0, 0), cShown);
    CHECK(IsSeen(cShown) && IsSeen(2 * cShown - 1) && !IsSeen(cShown - 1));
    CHECK(IsWindowEnabled(hwndPrevious));
    wnsprintfW(szWant, ARRAYSIZE(szWant), L"Previous, %d more", cShown);
    GetWindowTextW(hwndPrevious, szText, ARRAYSIZE(szText));
    CHECK_STR(szText, szWant);

    /* The keyboard knows no sets: one step back is the one before, and the strip follows. So it does to the end. */
    PressIn(StripList(), VK_LEFT);
    CHECK_INT(SendMessageW(StripList(), LB_GETCURSEL, 0, 0), cShown - 1);
    CHECK(IsSeen(cShown - 1));
    PressIn(StripList(), VK_END);
    CHECK_INT(SendMessageW(StripList(), LB_GETCURSEL, 0, 0), cAll - 1);
    CHECK(IsSeen(cAll - 1) && !IsWindowEnabled(hwndNext) && IsWindowEnabled(hwndPrevious));
    PressIn(StripList(), VK_HOME);
    CHECK(IsSeen(0) && IsWindowEnabled(hwndNext) && !IsWindowEnabled(hwndPrevious));

    /* The wheel turns too, and what is chosen stays. */
    SendMessageW(StripList(), WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), 0);
    CHECK(!IsSeen(0) && IsSeen(cShown));
    CHECK_INT(SendMessageW(StripList(), LB_GETCURSEL, 0, 0), 0);

    Tray_Stop();
    End();
    s_fCrowd = s_fCrowdMinimized = FALSE;
}

/* One button more, only while there is a second desktop. */
static void there_is_a_button_with_a_second_desktop(void)
{
    HWND hwndBar = GetDlgItem(g_hwndFrame, IDC_ACTIONS);
    LRESULT cBefore = SendMessageW(hwndBar, TB_BUTTONCOUNT, 0, 0);
    WCHAR szText[64];

    Begin();
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_WINDOW_NEWDESK, 0);
    CHECK_INT(SendMessageW(hwndBar, TB_BUTTONCOUNT, 0, 0), cBefore + 1);
    SendMessageW(hwndBar, TB_GETBUTTONTEXTW, IDM_ACTION_DESKS, (LPARAM)szText);
    CHECK_STR(szText, L"Desktop 2 of 2");

    /* Its menu: the open windows, for whoever has only a mouse, the desktops, a new one, and to close this one. */
    g_outside.iMenuChoice = 1;
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_ACTION_DESKS, 0);
    CHECK_INT(g_outside.cMenuItems, 7);
    CHECK(GetFocus() != NULL && GetFocus() == DeskList());
    PressIn(DeskList(), VK_ESCAPE);
    g_outside.iMenuChoice = 3;
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_ACTION_DESKS, 0);
    CHECK_INT(Desks_Current(), 1);
    g_outside.iMenuChoice = 7;
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_ACTION_DESKS, 0);
    CHECK_INT(Desks_Count(), 1);
    CHECK_INT(SendMessageW(hwndBar, TB_BUTTONCOUNT, 0, 0), cBefore);
    End();
}

static int s_cAsked;

/* Fewer than are open: Cancel leaves it all as it is, and the dialog open. */
static void AllowTwo(HWND hwndDlg)
{
    int cBefore = g_outside.cMessages;

    Dialog_SetText(hwndDlg, IDC_DESKSMOST, L"2");
    g_outside.nAnswer = IDCANCEL;
    Dialog_Press(hwndDlg, IDOK);
    CHECK(IsWindow(hwndDlg));
    CHECK_INT(Desks_Count(), 4);
    CHECK_INT(GetDlgCtrlID(GetFocus()), IDC_DESKSMOST);

    g_outside.nAnswer = IDOK;
    Dialog_Press(hwndDlg, IDOK);
    s_cAsked = g_outside.cMessages - cBefore;
}

static void AllowNone(HWND hwndDlg)
{
    CHECK(IsWindowEnabled(GetDlgItem(hwndDlg, IDC_DESKKEYS)));
    Dialog_SetText(hwndDlg, IDC_DESKSMOST, L"0");
    CHECK(!IsWindowEnabled(GetDlgItem(hwndDlg, IDC_DESKKEYS)));
    Dialog_Press(hwndDlg, IDOK);
}

static void fewer_desktops_allowed_puts_their_windows_on_the_last(void)
{
    Begin();
    Press(HOTKEY_DESKNEW);
    Press(HOTKEY_DESKNEW);
    OpenGamma();
    Press(HOTKEY_DESKNEW);
    Press(HOTKEY_DESKRIGHT);
    CHECK_INT(Desks_Current(), 1);

    /* Of four the last two go: from the first nothing is seen of it, and what was on the third is on the second. */
    OnNextDialog(AllowTwo);
    Key(VK_F3, 0);
    CHECK(DialogCameUp());
    CHECK_INT(s_cAsked, 2);
    CHECK(StrStrW(g_outside.szMessage, L"4 desktops") != NULL);
    CHECK_INT(Desks_Count(), 2);
    CHECK_INT(Desks_Current(), 1);
    CHECK_INT(Desks_GetOf(s_ahwnd[GAMMA]), 2);
    CHECK(IsShown(ALPHA, TRUE));

    /* Now there is no third. */
    Press(HOTKEY_DESKNEW);
    CHECK_INT(Desks_Count(), 2);
    CHECK_INT(Desks_Current(), 1);

    /* From the second to only one, which turns it all off; 0 is the same. */
    Press(HOTKEY_DESKRIGHT);
    CHECK(IsShown(ALPHA, FALSE));
    OnNextDialog(AllowNone);
    Key(VK_F3, 0);
    CHECK(DialogCameUp());
    CHECK_INT(g_settings.nDesksMost, 1);
    CHECK_INT(Desks_Count(), 1);
    CHECK(IsShown(ALPHA, TRUE));
    CHECK(IsShown(GAMMA, TRUE));
    CHECK(g_outside.fModifiersTaken[HOTKEY_DESKNEW] == 0);

    g_settings.nDesksMost = DESKS_MAX;
    Settings_SaveOptions();
    End();
}

void Tests_Desks(void)
{
    Test_Suite("More than one desktop");
    RUN(a_new_desktop_is_empty_and_the_windows_are_on_the_one_before);
    RUN(however_many_windows_there_are_all_of_them_come_back);
    RUN(going_back_leads_to_the_window_that_was_in_front);
    RUN(a_program_that_is_slow_to_hide_stays_on_its_desktop);
    RUN(the_list_that_stays_begins_with_the_desktops);
    RUN(a_new_desktop_is_made_from_the_list_that_stays);
    RUN(the_windows_of_a_closed_desktop_stay_open);
    RUN(no_window_is_lost_when_pmshell_crashes_or_ends);
    RUN(a_hidden_window_that_comes_to_the_front_is_gone_to);
    RUN(a_window_that_cannot_be_hidden_is_on_every_desktop);
    RUN(the_arrows_are_taken_only_with_a_second_desktop);
    RUN(the_arrows_are_taken_before_the_host_of_apps_starts);
    RUN(settings_open_on_another_desktop_are_gone_to);
    RUN(a_finger_finds_each_minimized_window);
    RUN(windows_t_goes_to_the_minimized_windows);
    RUN(more_minimized_windows_than_fit_are_turned_to);
    RUN(there_is_a_button_with_a_second_desktop);
    RUN(fewer_desktops_allowed_puts_their_windows_on_the_last);
}
