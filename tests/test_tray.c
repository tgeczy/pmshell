/*
 * TEST_TRAY.C
 *   The notification area when PMShell is the shell. The icons are put
 *   there with Shell_NotifyIcon itself, which looks for a notification
 *   area on the desktop of the tests and finds ours; the program they
 *   belong to is a window of the tests that writes down what it is told.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include "fixture.h"
#include "hotkeys.h"
#include "notify.h"
#include "settings.h"
#include "stockicon.h"
#include "toast.h"
#include "toastxml.h"
#include "util.h"
#include "tray.h"
#include "traydlg.h"
#include "parcel.h"
#include "shortcutkeys.h"
#include "toastact.h"

#define WM_ICON     (WM_APP + 7)

static HWND s_hwndProgram;
static UINT s_auTold[16];       /* the events the program got, in order */
static UINT s_cTold;

static LRESULT CALLBACK ProgramWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg == WM_ICON)
    {
        if (s_cTold < ARRAYSIZE(s_auTold))
            s_auTold[s_cTold++] = LOWORD(lParam);
        return 0;
    }

    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

static BOOL Told(UINT uEvent)
{
    UINT i;

    for (i = 0; i < s_cTold; i++)
    {
        if (s_auTold[i] == uEvent)
            return TRUE;
    }

    return FALSE;
}

static BOOL Ask(DWORD dwMessage, UINT uID, const WCHAR *pszTip)
{
    NOTIFYICONDATAW nid;

    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = s_hwndProgram;
    nid.uID = uID;
    nid.uFlags = NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_ICON;
    lstrcpynW(nid.szTip, pszTip, ARRAYSIZE(nid.szTip));
    return Shell_NotifyIconW(dwMessage, &nid);
}

static BOOL Balloon(UINT uID, const WCHAR *pszTitle, const WCHAR *pszText)
{
    NOTIFYICONDATAW nid;

    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = NOTIFYICONDATAW_V2_SIZE;     /* the form that Windows 2000 knows */
    nid.hWnd = s_hwndProgram;
    nid.uID = uID;
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = NIIF_INFO;
    lstrcpynW(nid.szInfoTitle, pszTitle, ARRAYSIZE(nid.szInfoTitle));
    lstrcpynW(nid.szInfo, pszText, ARRAYSIZE(nid.szInfo));
    return Shell_NotifyIconW(NIM_MODIFY, &nid);
}

static void Begin(void)
{
    static BOOL s_fRegistered;
    WNDCLASSW wc;

    Fixture_Reset();
    Tray_Stop();
    CHECK(Tray_Start());
    CHECK(g_outside.cHidden > 0);

    if (!s_fRegistered)
    {
        ZeroMemory(&wc, sizeof(wc));
        wc.lpfnWndProc = ProgramWndProc;
        wc.lpszClassName = L"PMShellTestProgram";
        s_fRegistered = RegisterClassW(&wc) != 0;
    }

    s_hwndProgram = CreateWindowExW(0, L"PMShellTestProgram", NULL, WS_POPUP, 0, 0, 0, 0, NULL, NULL, NULL, NULL);
    s_cTold = 0;
}

static void End(void)
{
    if (IsWindow(s_hwndProgram))
        DestroyWindow(s_hwndProgram);
    Tray_Stop();
    Pump();
}

static const WCHAR *Name(UINT iIcon)
{
    static WCHAR s_szName[256];
    const TRAYICON *pti = Tray_Get(iIcon);

    s_szName[0] = L'\0';
    if (pti != NULL)
        Tray_GetName(pti, s_szName, ARRAYSIZE(s_szName));
    return s_szName;
}

static void programs_put_their_icons_with_us(void)
{
    Begin();
    CHECK(Ask(NIM_ADD, 1, L"Mail: 3 new"));
    CHECK(Ask(NIM_ADD, 2, L"Two\nlines"));
    CHECK(!Ask(NIM_ADD, 1, L"The same again"));
    CHECK_STR(Name(0), L"Mail: 3 new");
    CHECK_STR(Name(1), L"Two lines");

    CHECK(Ask(NIM_MODIFY, 1, L"Mail"));
    CHECK_STR(Name(0), L"Mail");
    CHECK(!Ask(NIM_MODIFY, 9, L"Nobody"));

    CHECK(Ask(NIM_DELETE, 1, L""));
    CHECK_STR(Name(0), L"Two lines");
    CHECK(Tray_Get(1) == NULL);

    CHECK(Ask(NIM_ADD, 3, L""));
    CHECK_STR(Name(1), L"pmshell_tests");
    End();
}

static void icons_of_a_program_that_is_gone_go_too(void)
{
    Begin();
    CHECK(Ask(NIM_ADD, 1, L"Short life"));
    DestroyWindow(s_hwndProgram);
    CHECK(Tray_Get(0) == NULL);
    End();
}

static void a_request_that_makes_no_sense_is_refused(void)
{
    HWND hwndTray;
    COPYDATASTRUCT cds;
    BYTE ab[64];

    Begin();
    hwndTray = FindWindowW(L"Shell_TrayWnd", NULL);
    FillMemory(ab, sizeof(ab), 0xFF);
    cds.dwData = 1;
    cds.lpData = ab;
    cds.cbData = 8;
    CHECK_INT(SendMessageW(hwndTray, WM_COPYDATA, 0, (LPARAM)&cds), 0);
    cds.cbData = sizeof(ab);
    CHECK_INT(SendMessageW(hwndTray, WM_COPYDATA, 0, (LPARAM)&cds), 0);
    CHECK_INT(SendMessageW(hwndTray, WM_COPYDATA, 0, 0), 0);
    CHECK(Tray_Get(0) == NULL);
    End();
}

/* ---- Windows+B ---- */

static WCHAR s_szEntry[256];
static BOOL  s_fListFocused;

static void Look(HWND hwndDlg)
{
    lstrcpynW(s_szEntry, Dialog_SelectedEntry(hwndDlg, IDC_TRAYLIST), ARRAYSIZE(s_szEntry));
    s_fListFocused = GetFocus() == GetDlgItem(hwndDlg, IDC_TRAYLIST);
}

static void LookAndClose(HWND hwndDlg)
{
    Look(hwndDlg);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void LookAndOpen(HWND hwndDlg)
{
    Look(hwndDlg);
    Dialog_Press(hwndDlg, IDOK);
}

static void AskForMenu(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_TRAYLIST);

    SendMessageW(hwndList, WM_CONTEXTMENU, (WPARAM)hwndList, -1);
}

static void CALLBACK GiveUp(HWND hwndDlg, UINT uMsg, UINT_PTR idTimer, DWORD dwTime)
{
    (void)uMsg; (void)idTimer; (void)dwTime;
    Dialog_Press(hwndDlg, IDCANCEL);
}

/* The key itself, down and up. If nothing comes of it, the dialog closes all the same. */
static void PressMenuKey(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_TRAYLIST);

    PostMessageW(hwndList, WM_KEYDOWN, VK_APPS, 0x015D0001);
    PostMessageW(hwndList, WM_KEYUP, VK_APPS, (LPARAM)0xC15D0001);
    SetTimer(hwndDlg, 77, 500, GiveUp);
}

static void Open(int idHotKey, void (*pfnInDialog)(HWND hwndDlg))
{
    OnNextDialog(pfnInDialog);
    SendMessageW(g_hwndFrame, WM_HOTKEY, (WPARAM)idHotKey, 0);
    CHECK(DialogCameUp());
    Pump();
}

static void windows_b_lists_the_icons_and_enter_clicks(void)
{
    Begin();
    Open(HOTKEY_TRAYICONS, LookAndClose);
    CHECK_STR(s_szEntry, L"Volume: 0%");
    CHECK(s_fListFocused);

    CHECK(Ask(NIM_ADD, 1, L"Mail"));
    Open(HOTKEY_TRAYICONS, LookAndOpen);
    CHECK_STR(s_szEntry, L"Mail");
    CHECK_INT(s_cTold, 2);
    CHECK_INT(s_auTold[0], WM_LBUTTONDOWN);
    CHECK_INT(s_auTold[1], WM_LBUTTONUP);
    End();
}

static void the_applications_key_asks_for_the_icons_menu(void)
{
    NOTIFYICONDATAW nid;

    Begin();
    CHECK(Ask(NIM_ADD, 1, L"Mail"));
    Open(HOTKEY_TRAYICONS, AskForMenu);
    CHECK_INT(s_cTold, 2);
    CHECK(Told(WM_RBUTTONUP));

    s_cTold = 0;
    Open(HOTKEY_TRAYICONS, PressMenuKey);
    CHECK_INT(s_cTold, 2);
    CHECK(Told(WM_RBUTTONUP));

    /* A newer program is told more, and in another order. */
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = s_hwndProgram;
    nid.uID = 1;
    nid.uVersion = 4;
    CHECK(Shell_NotifyIconW(NIM_SETVERSION, &nid));
    s_cTold = 0;
    Open(HOTKEY_TRAYICONS, AskForMenu);
    CHECK(Told(WM_CONTEXTMENU));
    End();
}

/* ---- Balloons ---- */

static HWND Tip(void)
{
    HWND hwnd = NULL;

    while ((hwnd = FindWindowExW(NULL, hwnd, TOOLTIPS_CLASSW, NULL)) != NULL)
    {
        if (IsWindowVisible(hwnd) && (GetWindowLongW(hwnd, GWL_STYLE) & TTS_BALLOON))
            return hwnd;
    }

    return NULL;
}

static void WaitForTip(void)
{
    Sleep(40);
    Pump();
}

static BOOL IsAllOnTheScreen(HWND hwnd)
{
    RECT rc, rcWork, rcBoth;

    GetWindowRect(hwnd, &rc);
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &rcWork, 0);
    return IntersectRect(&rcBoth, &rc, &rcWork) && EqualRect(&rcBoth, &rc);
}

static void a_balloon_is_shown_and_can_be_read_again(void)
{
    Begin();
    CHECK(Ask(NIM_ADD, 1, L"Mail"));
    CHECK(Balloon(1, L"New mail", L"From Anna"));
    WaitForTip();
    CHECK(Tip() != NULL);
    CHECK(IsAllOnTheScreen(Tip()));
    CHECK(StrStrW(AccessibleName(Tip()), L"From Anna") != NULL);
    CHECK(StrStrW(AccessibleName(Tip()), L"New mail") != NULL);
    CHECK(Told(WM_USER + 2));

    /* The next one takes its place. */
    CHECK(Balloon(1, L"", L"From Bela"));
    WaitForTip();
    CHECK(StrStrW(AccessibleName(Tip()), L"From Bela") != NULL);

    /* The newest first; Enter is a click on the balloon. */
    s_cTold = 0;
    Open(HOTKEY_TRAYNOTES, LookAndOpen);
    CHECK_STR(s_szEntry, L"Information; From Bela");
    CHECK(Told(WM_USER + 5));
    CHECK_STR(Notify_Get(1)->szTitle, L"New mail");
    CHECK_STR(Notify_Get(1)->szText, L"From Anna");

    /* A program can take its balloon back. */
    CHECK(Balloon(1, L"", L""));
    Pump();
    CHECK(Tip() == NULL);
    End();
}

static WCHAR s_szTitle[64];

static void LookAtTitle(HWND hwndDlg)
{
    GetWindowTextW(hwndDlg, s_szTitle, ARRAYSIZE(s_szTitle));
    Dialog_Press(hwndDlg, IDCANCEL);
}

/* ---- What kind it is ---- */

static BOOL HasPicture(HWND hwndList, int iLine)
{
    LVITEMW lvi;

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_IMAGE;
    lvi.iItem = iLine;
    SendMessageW(hwndList, LVM_GETITEMW, 0, (LPARAM)&lvi);
    return lvi.iImage >= 0;
}

static void LookAtKinds(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_TRAYLIST);

    CHECK_STR(Dialog_GetEntry(hwndDlg, IDC_TRAYLIST, 0), L"Chat; Lunch?");
    CHECK_STR(Dialog_GetEntry(hwndDlg, IDC_TRAYLIST, 1), L"Error loading; It says so itself");
    CHECK_STR(Dialog_GetEntry(hwndDlg, IDC_TRAYLIST, 2), L"Warning; Without a title");
    CHECK_STR(Dialog_GetEntry(hwndDlg, IDC_TRAYLIST, 3), L"Warning: Disk; Nearly full");
    CHECK(!HasPicture(hwndList, 0));
    CHECK(HasPicture(hwndList, 1));
    CHECK(HasPicture(hwndList, 3));
    Dialog_Press(hwndDlg, IDCANCEL);
}

/* Not by the picture alone. One with a picture of its program's own (NIIF_USER) was shown as an error. */
static void a_warning_says_so_in_words_and_in_its_picture(void)
{
    static const int c_anKinds[] = { STOCK_INFO, STOCK_WARNING, STOCK_ERROR };
    ICONINFO ii;
    BITMAP bm;
    HICON hIcon;
    UINT i;

    Begin();
    Notify_Show(0, L"Disk", L"Nearly full", NIIF_WARNING);
    WaitForTip();
    CHECK(StrStrW(AccessibleName(Tip()), L"Warning: Disk") != NULL);
    Notify_Show(0, L"", L"Without a title", NIIF_WARNING);
    Notify_Show(0, L"Error loading", L"It says so itself", NIIF_ERROR);
    Notify_Show(0, L"Chat", L"Lunch?", NIIF_USER);
    Notify_Stop();
    Open(HOTKEY_TRAYNOTES, LookAtKinds);
    End();

    /* Windows has these in every version, in the size that is asked for. */
    for (i = 0; i < ARRAYSIZE(c_anKinds); i++)
    {
        hIcon = StockIcon_Load(c_anKinds[i], 20);
        ZeroMemory(&bm, sizeof(bm));
        ZeroMemory(&ii, sizeof(ii));
        CHECK(hIcon != NULL && GetIconInfo(hIcon, &ii));
        GetObjectW(ii.hbmMask, sizeof(bm), &bm);
        CHECK_INT(bm.bmWidth, 20);
        DeleteObject(ii.hbmMask);
        DeleteObject(ii.hbmColor);
        DestroyIcon(hIcon);
    }
    CHECK(StockIcon_Load(-5, 20) == NULL);
}

/* ---- Toasts ---- */

static void Toast(const WCHAR *pszApp, const WCHAR *pszTitle, const WCHAR *pszText)
{
    NOTE *pn = Mem_Alloc(sizeof(*pn));

    ZeroMemory(pn, sizeof(*pn));
    lstrcpynW(pn->szApp, pszApp, ARRAYSIZE(pn->szApp));
    lstrcpynW(pn->szTitle, pszTitle, ARRAYSIZE(pn->szTitle));
    lstrcpynW(pn->szText, pszText, ARRAYSIZE(pn->szText));
    Parcel_Post(g_hwndFrame, WM_TOAST, 0, pn);
    Pump();
}

/* Any program can send any message. What did not come from a thread of ours is neither read nor freed, and nothing twice. */
static void a_toast_from_somebody_else_is_left_alone(void)
{
    NOTE *pn;

    Begin();
    pn = Mem_Alloc(sizeof(*pn));
    ZeroMemory(pn, sizeof(*pn));
    lstrcpyW(pn->szText, L"Not yours");
    PostMessageW(g_hwndFrame, WM_TOAST, 0, (LPARAM)pn);
    PostMessageW(g_hwndFrame, WM_TOASTFAILED, 0, (LPARAM)pn->szText);
    PostMessageW(g_hwndFrame, WM_SHORTCUTKEYS, 0, (LPARAM)pn);
    Pump();
    CHECK(Notify_Get(0) == NULL || lstrcmpW(Notify_Get(0)->szText, L"Not yours") != 0);
    CHECK_STR(pn->szText, L"Not yours");

    /* Handed over for one message, it is not given out for another, and only once for its own. */
    CHECK(Parcel_Post(g_hwndFrame, WM_NULL, 0, pn));
    CHECK(Parcel_Take(g_hwndFrame, WM_TOAST, (LPARAM)pn) == NULL);
    CHECK(Parcel_Take(g_hwndFrame, WM_NULL, (LPARAM)pn) == pn);
    CHECK(Parcel_Take(g_hwndFrame, WM_NULL, (LPARAM)pn) == NULL);
    Pump();
    Mem_Free(pn);
    End();
}

/* Explorer plays it, and nobody does in its place: up to 0.5.3 balloons and toasts were silent. */
static void a_notification_has_the_sound_windows_is_set_to(void)
{
    NOTE note;

    Begin();
    Notify_Show(0, L"Mail", L"From Bela", NIIF_INFO);
    CHECK_INT(g_outside.cEventSounds, 0);
    WaitForTip();
    CHECK_INT(g_outside.cEventSounds, 1);
    CHECK_STR(g_outside.szEventSound, Windows_IsAtLeast(6, 2) ? L"Notification.Default" : L"SystemNotification");
    Notify_Stop();

    /* A toast may want another one. */
    ZeroMemory(&note, sizeof(note));
    lstrcpyW(note.szText, L"Lunch?");
    lstrcpyW(note.szSound, L"Notification.IM");
    Notify_ShowToast(&note);
    WaitForTip();
    CHECK_STR(g_outside.szEventSound, L"Notification.IM");
    Notify_Stop();

    /* Its program wants none, and then the user. */
    g_outside.cEventSounds = 0;
    Notify_Show(0, L"Mail", L"From Cleo", NIIF_INFO | NIIF_NOSOUND);
    WaitForTip();
    CHECK(Tip() != NULL);
    Notify_Stop();
    g_settings.fNoteSound = FALSE;
    Notify_Show(0, L"Mail", L"From Dora", NIIF_INFO);
    WaitForTip();
    CHECK(Tip() != NULL);
    CHECK_INT(g_outside.cEventSounds, 0);
    g_settings.fNoteSound = TRUE;
    End();
}

static void a_toast_is_shown_and_enter_opens_its_app(void)
{
    Begin();
    Toast(L"Mail_123!App", L"Mail", L"Anna\nLunch?");
    WaitForTip();
    CHECK(Tip() != NULL);
    CHECK(StrStrW(AccessibleName(Tip()), L"Lunch?") != NULL);
    CHECK(StrStrW(AccessibleName(Tip()), L"Mail") != NULL);

    Open(HOTKEY_TRAYNOTES, LookAndOpen);
    CHECK(StrStrW(s_szEntry, L"Mail; Anna") == s_szEntry);
    CHECK_INT(g_outside.cLaunches, 1);
    CHECK_STR(g_outside.szLaunched, L"shell:AppsFolder\\Mail_123!App");
    End();
}

static void a_toast_goes_away_like_a_balloon(void)
{
    Begin();
    Toast(L"Mail_123!App", L"Mail", L"Anna");
    WaitForTip();
    CHECK(Tip() != NULL);
    SendMessageW(Tip(), WM_LBUTTONUP, 0, 0);
    CHECK(Tip() == NULL);
    CHECK_INT(g_outside.cLaunches, 1);

    /* One of an unknown app still closes, and starts nothing. */
    Toast(L"", L"", L"Hello");
    WaitForTip();
    CHECK(Tip() != NULL);
    Open(HOTKEY_TRAYNOTES, LookAndOpen);
    CHECK_STR(s_szEntry, L"Hello");
    CHECK_INT(g_outside.cLaunches, 1);

    Notify_Stop();
    CHECK(Tip() == NULL);
    End();
}

static void Click(HWND hwndTip)
{
    SendMessageW(hwndTip, WM_LBUTTONUP, 0, 0);
    WaitForTip();
}

/* Else a screen reader reads only the last of them. */
static void notifications_that_come_together_each_have_their_turn(void)
{
    Begin();
    CHECK(Ask(NIM_ADD, 1, L"Mail"));
    Toast(L"", L"Chat", L"First");
    Toast(L"", L"Chat", L"Second");
    CHECK(Balloon(1, L"", L"Third"));
    CHECK(Balloon(1, L"", L"Fourth"));
    WaitForTip();
    CHECK(StrStrW(AccessibleName(Tip()), L"First") != NULL);
    Click(Tip());
    CHECK(StrStrW(AccessibleName(Tip()), L"Second") != NULL);
    Click(Tip());
    CHECK(StrStrW(AccessibleName(Tip()), L"Third") != NULL);
    Click(Tip());
    CHECK(StrStrW(AccessibleName(Tip()), L"Fourth") != NULL);
    Click(Tip());
    CHECK(Tip() == NULL);
    End();
}

/* Windows may be set to show a notification for minutes. */
static void one_that_waits_does_not_wait_long(void)
{
    Begin();
    Toast(L"", L"Chat", L"First");
    WaitForTip();
    CHECK(StrStrW(AccessibleName(Tip()), L"First") != NULL);
    Toast(L"", L"Chat", L"Second");
    WaitForTip();
    CHECK(StrStrW(AccessibleName(Tip()), L"First") != NULL);

    Sleep(NOTE_TURN);
    Pump();
    WaitForTip();
    CHECK(StrStrW(AccessibleName(Tip()), L"Second") != NULL);
    End();
}

/* It was cut short for one that has been seen to in the list since. */
static void the_last_that_waits_opened_from_the_list_leaves_the_other_its_time(void)
{
    Begin();
    Toast(L"", L"Chat", L"First");
    WaitForTip();
    Toast(L"", L"Chat", L"Second");
    Notify_Click(Notify_Get(0)->idNote);
    CHECK(StrStrW(AccessibleName(Tip()), L"First") != NULL);

    Sleep(NOTE_TURN + 200);
    Pump();
    CHECK(Tip() != NULL);
    Notify_Stop();
    End();
}

static void a_balloon_taken_back_while_it_waits_is_not_shown(void)
{
    Begin();
    CHECK(Ask(NIM_ADD, 1, L"Mail"));
    Toast(L"", L"Chat", L"First");
    CHECK(Balloon(1, L"", L"Waiting"));
    CHECK(Balloon(1, L"", L""));
    WaitForTip();
    CHECK(StrStrW(AccessibleName(Tip()), L"First") != NULL);
    Click(Tip());
    CHECK(Tip() == NULL);

    /* None waits for the next time PMShell is the shell. */
    Toast(L"", L"", L"One");
    Toast(L"", L"", L"Two");
    Notify_Stop();
    WaitForTip();
    CHECK(Tip() == NULL);
    End();
}

static void notifications_are_cleared_after_the_minutes_chosen(void)
{
    Begin();
    Toast(L"", L"", L"Old");
    Toast(L"", L"", L"New");
    ((NOTE *)Notify_Get(1))->dwCame -= 3 * 60000 + 1000;
    CHECK_STR(Notify_Get(1)->szText, L"Old");

    g_settings.nNoteMinutes = 4;
    CHECK(Notify_Get(1) != NULL);
    g_settings.nNoteMinutes = 3;
    CHECK(Notify_Get(1) == NULL);
    CHECK_STR(Notify_Get(0)->szText, L"New");
    /* What is cleared does not come back. */
    g_settings.nNoteMinutes = 0;
    CHECK(Notify_Get(1) == NULL);
    CHECK_STR(Notify_Get(0)->szText, L"New");
    End();
}

static void the_two_lists_have_names_of_their_own(void)
{
    Begin();
    OnNextDialog(LookAtTitle);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_TRAYICONS, 0);
    CHECK_STR(s_szTitle, L"Tray Icons");
    OnNextDialog(LookAtTitle);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_TRAYNOTES, 0);
    CHECK_STR(s_szTitle, L"Notifications");
    End();
}

/* ---- The buttons of a toast ---- */

static const char c_szChat[] =
    "<?xml version=\"1.0\"?><toast launch='open=5'><visual>"
    "<binding template='ToastText02'><text id='1'>Old way</text></binding>"
    "<binding template='ToastGeneric'><text>Anna</text><image src='a.png'/><text>Tea &amp; cake?</text></binding></visual>"
    "<actions><input id='words' type='text' placeHolderContent='Write a reply'/>"
    "<input id='when' type='selection' title='Later' defaultInput='30'>"
    "<selection id='15' content='A quarter'/><selection id='30' content='Half an hour'/></input>"
    "<action content='Like' arguments='like=5' activationType='background'/>"
    "<action content='Reply' arguments='reply=5' activationType='background' hint-inputId='words'/>"
    "<action content='Call &amp; talk' arguments='call=5'/>"
    "<action content='Web' arguments='https://example.org/5' activationType='protocol'/>"
    "<action content='' arguments='snooze' activationType='system' hint-inputId='when'/></actions></toast>";

static void ToastWithButtons(const char *pszXml, UINT cButtons)
{
    g_outside.pszToast = pszXml;
    Toast(L"Chat_123!App", L"Chat", L"Anna\nTea?");
    ((NOTE *)Notify_Get(0))->idToast = 5;
    ((NOTE *)Notify_Get(0))->cButtons = cButtons;
}

static WCHAR s_szButtons[256];      /* those that can be pressed, and what else can be reached */
static int s_nToPress;
static HWND s_hwndOnAfter;
static int s_cGone;                 /* entries that left the list with it */

static void LookAtButtons(HWND hwndDlg)
{
    WCHAR szName[64];
    HWND hwnd;
    int i;

    Look(hwndDlg);
    s_szButtons[0] = L'\0';
    for (i = IDC_NOTETYPELABEL; i < IDC_NOTEBUTTON + TOAST_BUTTONS; i++)
    {
        hwnd = GetDlgItem(hwndDlg, i);
        if (!IsWindowEnabled(hwnd))
            continue;
        if (i == IDC_NOTECHOOSE)
            ComboBox_GetText(hwnd, szName, ARRAYSIZE(szName));
        else
            GetWindowTextW(hwnd, szName, ARRAYSIZE(szName));
        Str_Cat(s_szButtons, ARRAYSIZE(s_szButtons), szName);
        Str_Cat(s_szButtons, ARRAYSIZE(s_szButtons), L"|");
    }
}

static void PressButton(HWND hwndDlg)
{
    int cEntries = Dialog_EntryCount(hwndDlg, IDC_TRAYLIST);

    LookAtButtons(hwndDlg);
    SetDlgItemTextW(hwndDlg, IDC_NOTETYPE, L"Yes!");
    if (s_nToPress == IDOK)
        SetFocus(GetDlgItem(hwndDlg, IDC_NOTETYPE));
    Dialog_Press(hwndDlg, s_nToPress);

    /* What does not open anything leaves the list open, and the keyboard on it. */
    s_hwndOnAfter = IsWindow(hwndDlg) ? GetFocus() : NULL;
    s_cGone = -1;
    if (s_hwndOnAfter != NULL)
    {
        if (s_hwndOnAfter == GetDlgItem(hwndDlg, IDC_TRAYLIST))
            s_cGone = cEntries - Dialog_EntryCount(hwndDlg, IDC_TRAYLIST);
        LookAtButtons(hwndDlg);
        Dialog_Press(hwndDlg, IDCANCEL);
    }
}

static void Press(int nControl)
{
    s_nToPress = nControl;
    Open(HOTKEY_TRAYNOTES, PressButton);
}

static BOOL CanReadXml(void)
{
    return Windows_IsAtLeast(6, 0);     /* and no Windows before 10 has such toasts */
}

static void a_toast_is_read_with_its_buttons(void)
{
    static const char c_szWith[] = "<toast><visual><binding template='ToastGeneric'><text>{who}</text></binding></visual></toast>";
    static const char c_szSeen[] = "<toast><visual><binding template='ToastGeneric'>"
        "<image src='1.jpg' alt='Two cats on a sofa'/><text>Anna</text><image src='2.jpg' alt='4f1c9ab27d'/>"
        "<image src='3.jpg'/></binding></visual></toast>";
    static const char c_szHeard[] = "<toast><audio src='ms-winsoundevent:Notification.IM' silent='true'/></toast>";
    TOAST *pt = Mem_Alloc(sizeof(*pt));

    if (CanReadXml())
    {
        CHECK(ToastXml_Read(c_szChat, sizeof(c_szChat) - 1, pt, NULL, NULL));
        CHECK_STR(pt->szText, L"Anna\nTea & cake?");
        CHECK_STR(pt->open.szArgs, L"open=5");
        CHECK_INT(pt->open.nKind, TOAST_PROGRAM);
        CHECK_INT(pt->cButtons, 5);
        CHECK_INT(pt->aButtons[0].nKind, TOAST_BACKGROUND);
        CHECK_STR(pt->aButtons[1].szInput, L"words");
        CHECK_INT(pt->aButtons[3].nKind, TOAST_ADDRESS);
        CHECK_INT(pt->aButtons[4].nKind, TOAST_SNOOZE);
        CHECK_STR(pt->type.szTitle, L"Write a reply");
        CHECK_INT(pt->choose.cChoices, 2);

        CHECK(ToastXml_Read(c_szWith, sizeof(c_szWith) - 1, pt, NULL, NULL));
        CHECK_STR(pt->szText, L"{who}");
        CHECK_INT(pt->cButtons, 0);
        CHECK_STR(pt->szSound, L"");
        CHECK(!pt->fSilent);

        /* A picture is told at the end, and only if there are words for it. */
        CHECK(ToastXml_Read(c_szSeen, sizeof(c_szSeen) - 1, pt, NULL, NULL));
        CHECK_STR(pt->szText, L"Anna\nPicture: Two cats on a sofa");
        CHECK(!ToastXml_Read("<toast><visual>", 15, pt, NULL, NULL));
        CHECK(ToastXml_Read(c_szHeard, sizeof(c_szHeard) - 1, pt, NULL, NULL));
        CHECK_STR(pt->szSound, L"Notification.IM");
        CHECK(pt->fSilent);
    }
    Mem_Free(pt);
}

static void a_button_tells_the_program_what_was_typed_and_chosen(void)
{
    if (!CanReadXml())
        return;

    Begin();
    ToastWithButtons(c_szChat, 5);
    Press(IDC_NOTEBUTTON + 2);
    CHECK_STR(s_szEntry, L"Chat; Anna, Tea?; 5 buttons");
    CHECK_STR(s_szButtons, L"Write a reply||Later|Half an hour|Like|Reply|Call && talk|Web|Snooze|");
    CHECK_STR(g_outside.szTold, L"call=5");
    CHECK_STR(g_outside.szTyped, L"Yes!");
    CHECK_STR(g_outside.szChosen, L"30");
    CHECK(s_hwndOnAfter == NULL);
    CHECK_INT(g_outside.cLaunches, 0);

    /* Enter where the reply is typed sends it. That opens nothing, and it is done with. */
    Press(IDOK);
    CHECK_STR(g_outside.szTold, L"reply=5");
    CHECK_INT(s_cGone, 1);
    CHECK_STR(s_szButtons, L"");
    CHECK_INT(g_outside.cLaunches, 0);

    /* An address is opened by PMShell, and so is a program that has no ear for its buttons. */
    ToastWithButtons(c_szChat, 5);
    Press(IDC_NOTEBUTTON + 3);
    CHECK_STR(g_outside.szLaunched, L"https://example.org/5");
    g_outside.fCannotTell = TRUE;
    Press(IDC_NOTEBUTTON);
    CHECK_STR(g_outside.szLaunched, L"shell:AppsFolder\\Chat_123!App");
    g_outside.fCannotTell = FALSE;

    /* Enter on the list is a click on the toast itself. */
    Open(HOTKEY_TRAYNOTES, LookAndOpen);
    CHECK_STR(g_outside.szTold, L"open=5");
    End();
}

static void a_toast_that_is_gone_from_windows_still_opens_its_app(void)
{
    Begin();
    ToastWithButtons(NULL, 2);
    Open(HOTKEY_TRAYNOTES, LookAndOpen);
    CHECK_INT(g_outside.cTold, 0);
    CHECK_STR(g_outside.szLaunched, L"shell:AppsFolder\\Chat_123!App");
    End();
}

static void a_snoozed_toast_leaves_the_list(void)
{
    if (!CanReadXml())
        return;

    Begin();
    ToastWithButtons(c_szChat, 5);
    Press(IDC_NOTEBUTTON + 4);
    CHECK_INT(s_cGone, 1);
    CHECK_INT(g_outside.cTold, 0);
    CHECK_INT(g_outside.cLaunches, 0);
    End();
}

static void toasts_are_asked_for_only_as_the_shell(void)
{
    Fixture_Reset();
    CHECK(!g_outside.fToastsWatched);
    Begin();
    CHECK(g_outside.fToastsWatched);
    End();
    CHECK(!g_outside.fToastsWatched);
}

/* ---- Leaving a list, and using it twice ---- */

static void AskForMenuAndClose(HWND hwndDlg)
{
    AskForMenu(hwndDlg);
    Dialog_Press(hwndDlg, IDCANCEL);
}

/* A notification has no menu, and the key must not do what Enter does. */
static void the_applications_key_on_a_notification_opens_nothing(void)
{
    Begin();
    CHECK(Ask(NIM_ADD, 1, L"Mail"));
    Toast(L"Mail_123!App", L"Mail", L"Anna");
    Open(HOTKEY_TRAYNOTES, AskForMenuAndClose);
    CHECK_INT(g_outside.cLaunches, 0);

    CHECK(Balloon(1, L"", L"From Bela"));
    s_cTold = 0;
    Open(HOTKEY_TRAYNOTES, AskForMenuAndClose);
    CHECK(!Told(WM_USER + 5));
    End();
}

static void PressWindowsN(HWND hwndDlg)
{
    (void)hwndDlg;
    s_szTitle[0] = L'\0';
    OnNextDialog(LookAtTitle);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_TRAYNOTES, 0);
}

static void windows_n_while_the_icons_are_open_shows_the_notifications(void)
{
    Begin();
    OnNextDialog(PressWindowsN);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_TRAYICONS, 0);
    Pump();
    CHECK(DialogCameUp());
    CHECK_STR(s_szTitle, L"Notifications");
    End();
}

/* The dialog has a loop of its own, which knows nothing of PMShell's keys. */
static void GoToPMShellAndPressTab(HWND hwndDlg)
{
    SetActiveWindow(g_hwndFrame);
    CHECK_STR(Focus(), L"list of Main");
    PostMessageW(GetFocus(), WM_KEYDOWN, VK_TAB, 0x000F0001);
    PostMessageW(hwndDlg, WM_COMMAND, IDCANCEL, 0);
}

static void while_a_list_is_open_the_keys_of_pmshell_work(void)
{
    Begin();
    Open(HOTKEY_TRAYICONS, GoToPMShellAndPressTab);
    CHECK_STR(Focus(), L"groups button");
    End();
}

static void one_that_was_opened_from_the_list_is_done_with(void)
{
    Begin();
    CHECK(Ask(NIM_ADD, 1, L"Mail"));
    CHECK(Balloon(1, L"", L"From Anna"));
    WaitForTip();
    CHECK(Tip() != NULL);
    Open(HOTKEY_TRAYNOTES, LookAndOpen);
    CHECK(Told(WM_USER + 5));
    CHECK(!Told(WM_USER + 4));
    CHECK(Tip() == NULL);

    /* One that still waited does not come up afterwards. */
    Toast(L"", L"", L"First");
    WaitForTip();
    Toast(L"Mail_123!App", L"", L"Second");
    Open(HOTKEY_TRAYNOTES, LookAndOpen);
    CHECK_STR(s_szEntry, L"Second");
    CHECK(StrStrW(AccessibleName(Tip()), L"First") != NULL);
    Click(Tip());
    CHECK(Tip() == NULL);
    End();
}

static void keys_that_another_program_has_are_told(void)
{
    Begin();
    g_outside.idKeyHeld = HOTKEY_RUN;
    HotKeys_Take(TRUE);
    CHECK(Notify_Get(0) != NULL && StrStrW(Notify_Get(0)->szText, L"Windows+R") != NULL);
    CHECK_INT(g_outside.fModifiersTaken[HOTKEY_FILEMANAGER], MOD_WIN | MOD_NOREPEAT);
    HotKeys_Take(FALSE);
    End();
}

static HWND s_hwndOwner;

static void LookAtTitleAndOwner(HWND hwndDlg)
{
    s_hwndOwner = GetWindow(hwndDlg, GW_OWNER);
    LookAtTitle(hwndDlg);
}

static void PressWindowsNThere(HWND hwndDlg)
{
    (void)hwndDlg;
    OnNextDialog(LookAtTitleAndOwner);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_TRAYNOTES, 0);
}

/* From the toolbar the list belongs to PMShell's window; from a key it belongs to nobody. */
static void the_second_list_belongs_to_whoever_asked_for_it(void)
{
    Begin();
    s_hwndOwner = g_hwndFrame;
    OnNextDialog(PressWindowsNThere);
    TrayDlg_ShowIcons(g_hwndFrame);
    Pump();
    CHECK(DialogCameUp());
    CHECK_STR(s_szTitle, L"Notifications");
    CHECK(s_hwndOwner == NULL);
    CHECK(IsWindowEnabled(g_hwndFrame));
    End();
}

static void PressWindowsNAndB(HWND hwndDlg)
{
    PressWindowsNThere(hwndDlg);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_TRAYICONS, 0);
}

static void the_last_list_asked_for_is_the_one_that_opens(void)
{
    Begin();
    s_szTitle[0] = L'\0';
    OnNextDialog(PressWindowsNAndB);
    SendMessageW(g_hwndFrame, WM_HOTKEY, HOTKEY_TRAYICONS, 0);
    Pump();
    CHECK(DialogCameUp());
    CHECK_STR(s_szTitle, L"Tray Icons");
    End();
}

static int s_acLines[2];

/* The dialog looks every second; the test does not wait for that. */
static void WatchTheList(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_TRAYLIST);

    Look(hwndDlg);
    s_acLines[0] = Dialog_EntryCount(hwndDlg, IDC_TRAYLIST);
    Notify_Show(0, L"New", L"While it is open", NIIF_INFO);
    SendMessageW(hwndDlg, WM_TIMER, 1, 0);
    s_acLines[1] = Dialog_EntryCount(hwndDlg, IDC_TRAYLIST);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_TRAYLIST), s_szEntry);
    CHECK_INT(ListView_GetNextItem(hwndList, -1, LVNI_FOCUSED), 1);

    /* The new one is above. */
    SendMessageW(hwndList, WM_KEYDOWN, VK_UP, 0);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_TRAYLIST), L"Information: New; While it is open");
    Dialog_Press(hwndDlg, IDCANCEL);
}

static void a_notification_that_comes_while_the_list_is_open_is_in_it(void)
{
    Begin();
    Notify_Show(0, L"First", L"One", NIIF_INFO);
    Open(HOTKEY_TRAYNOTES, WatchTheList);
    CHECK_STR(s_szEntry, L"Information: First; One");
    CHECK_INT(s_acLines[1], s_acLines[0] + 1);
    End();
}

static void WriteWhileItGoes(HWND hwndDlg)
{
    UINT i;

    SetFocus(GetDlgItem(hwndDlg, IDC_NOTETYPE));
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_NOTETYPE));
    for (i = 0; i < 20; i++)
        Notify_Show(0, L"Others", L"Many", NIIF_INFO);
    SendMessageW(hwndDlg, WM_TIMER, 1, 0);
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_TRAYLIST));
    Dialog_Press(hwndDlg, IDCANCEL);
}

/* The box for the reply goes with it, and would take the keyboard along. */
static void a_notification_that_goes_while_it_is_answered_leaves_the_keyboard_on_the_list(void)
{
    if (!CanReadXml())
        return;

    Begin();
    ToastWithButtons(c_szChat, 5);
    Open(HOTKEY_TRAYNOTES, WriteWhileItGoes);
    End();
}

static void QuitWhileListed(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_TRAYLIST);

    Look(hwndDlg);
    s_acLines[0] = Dialog_EntryCount(hwndDlg, IDC_TRAYLIST);
    CHECK(Ask(NIM_DELETE, 1, L""));
    SendMessageW(hwndDlg, WM_TIMER, 1, 0);
    s_acLines[1] = Dialog_EntryCount(hwndDlg, IDC_TRAYLIST);
    CHECK(ListView_GetNextItem(hwndList, -1, LVNI_SELECTED) == 0);
    CHECK(lstrcmpW(Dialog_SelectedEntry(hwndDlg, IDC_TRAYLIST), s_szEntry) != 0);
    Dialog_Press(hwndDlg, IDCANCEL);
}

static WCHAR s_szOther[256];

static void Count(HWND hwndDlg)
{
    Ask(NIM_MODIFY, 1, L"Copying, 20 %");
    Ask(NIM_MODIFY, 2, L"Mail, 3 new");
    SendMessageW(hwndDlg, WM_TIMER, 1, 0);
    Look(hwndDlg);
    lstrcpynW(s_szOther, Dialog_GetEntry(hwndDlg, IDC_TRAYLIST, 1), ARRAYSIZE(s_szOther));
    Dialog_Press(hwndDlg, IDCANCEL);
}

/* A program that counts in the words of its icon is read once, and not with every number. */
static void the_line_the_keyboard_is_on_keeps_its_words(void)
{
    Begin();
    CHECK(Ask(NIM_ADD, 1, L"Copying, 10 %"));
    CHECK(Ask(NIM_ADD, 2, L"Mail"));
    Open(HOTKEY_TRAYICONS, Count);
    CHECK_STR(s_szEntry, L"Copying, 10 %");
    CHECK_STR(s_szOther, L"Mail, 3 new");
    Open(HOTKEY_TRAYICONS, LookAndClose);
    CHECK_STR(s_szEntry, L"Copying, 20 %");
    End();
}

/* There is always a line chosen. */
static void an_icon_that_goes_while_the_list_is_open_is_not_in_it(void)
{
    Begin();
    g_outside.fHasTouch = TRUE;
    CHECK(Ask(NIM_ADD, 1, L"Mail"));
    Open(HOTKEY_TRAYICONS, QuitWhileListed);
    CHECK_INT(s_acLines[1], s_acLines[0] - 1);
    End();
}

void Tests_Tray(void)
{
    Test_Suite("The notification area");

    RUN(programs_put_their_icons_with_us);
    RUN(icons_of_a_program_that_is_gone_go_too);
    RUN(a_request_that_makes_no_sense_is_refused);
    RUN(windows_b_lists_the_icons_and_enter_clicks);
    RUN(the_applications_key_asks_for_the_icons_menu);
    RUN(a_balloon_is_shown_and_can_be_read_again);
    RUN(a_warning_says_so_in_words_and_in_its_picture);
    RUN(a_notification_has_the_sound_windows_is_set_to);
    RUN(a_toast_is_shown_and_enter_opens_its_app);
    RUN(a_toast_from_somebody_else_is_left_alone);
    RUN(a_toast_goes_away_like_a_balloon);
    RUN(notifications_that_come_together_each_have_their_turn);
    RUN(one_that_waits_does_not_wait_long);
    RUN(the_last_that_waits_opened_from_the_list_leaves_the_other_its_time);
    RUN(a_balloon_taken_back_while_it_waits_is_not_shown);
    RUN(notifications_are_cleared_after_the_minutes_chosen);
    RUN(the_two_lists_have_names_of_their_own);
    RUN(a_toast_is_read_with_its_buttons);
    RUN(a_button_tells_the_program_what_was_typed_and_chosen);
    RUN(a_toast_that_is_gone_from_windows_still_opens_its_app);
    RUN(a_snoozed_toast_leaves_the_list);
    RUN(toasts_are_asked_for_only_as_the_shell);
    RUN(the_applications_key_on_a_notification_opens_nothing);
    RUN(windows_n_while_the_icons_are_open_shows_the_notifications);
    RUN(while_a_list_is_open_the_keys_of_pmshell_work);
    RUN(one_that_was_opened_from_the_list_is_done_with);
    RUN(keys_that_another_program_has_are_told);
    RUN(the_second_list_belongs_to_whoever_asked_for_it);
    RUN(the_last_list_asked_for_is_the_one_that_opens);
    RUN(a_notification_that_comes_while_the_list_is_open_is_in_it);
    RUN(an_icon_that_goes_while_the_list_is_open_is_not_in_it);
    RUN(the_line_the_keyboard_is_on_keeps_its_words);
    RUN(a_notification_that_goes_while_it_is_answered_leaves_the_keyboard_on_the_list);
}
