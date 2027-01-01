/*
 * TRAYDLG.C
 *   The two lists of the notification area. Both work the same:
 *   a list, and buttons for what can be done with the entry.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "traydlg.h"
#include "a11y.h"
#include "linelist.h"
#include "notebox.h"
#include "notify.h"
#include "status.h"
#include "statuspic.h"
#include "stockicon.h"
#include "tray.h"
#include "util.h"

#define ENTRY_CCH   700

/* While a list is open: how often to look for new icons and notifications. */
#define LOOK_MS     1000

/* The lines of status.h have these numbers, which no icon ever reaches. */
#define ID_STATUS   0xFFFFFF00u

/* The dialog that is open; there is never more than one. */
static HWND s_hwndDlg;
static BOOL s_fNotes;       /* it lists the notifications, not the icons */
static BOOL s_fAgain;       /* another list was asked for while one was open: */
static BOOL s_fNextNotes;   /* which, */
static HWND s_hwndNext;     /* and for whom */
static BOOL s_fFilling;
static WNDPROC s_pfnList;
static LINEPICTURES s_pictures;    /* those of the tray icons and of the status lines, or of the kinds of notifications */
static HICON s_ahKinds[NIIF_ERROR + 1];     /* by NIIF_*, while the notifications are listed */

/* The columns. Notifications: title, text, and how many buttons. */
static const int c_acxIcons[LINE_COLUMNS] = { 100, 0, 0 };
static const int c_acxNotes[LINE_COLUMNS] = { 28, 58, 14 };

static void FillWithIcons(LINEFILL *pf)
{
    WCHAR szName[ENTRY_CCH];
    const TRAYICON *pti;
    DWORD_PTR idChosen = LineList_GetChosen(pf->hwndList);
    UINT i;

    for (i = 0; (pti = Tray_Get(i)) != NULL; i++)
    {
        /* Some programs count in the words of their icon, and a screen reader would read the line again every time. */
        if (pf->fQuiet && pti->idIcon == idChosen)
        {
            LineList_Keep(pf, pti->idIcon);
            continue;
        }

        Tray_GetName(pti, szName, ARRAYSIZE(szName));
        LineList_Add(pf, pti->idIcon, szName, NULL, NULL);
        LineList_SetPicture(pf, &s_pictures, pti->idIcon, pti->hIcon);
    }

    /* The clock is the last one: End goes there. */
    for (i = 0; i < STATUS_COUNT; i++)
    {
        /* Asking the drives every second would keep them awake. */
        if (pf->fQuiet && (i == STATUS_DRIVES || i == STATUS_TOUCH))
            LineList_Keep(pf, ID_STATUS + i);
        else if (Status_GetText((int)i, szName, ARRAYSIZE(szName)))
        {
            LineList_Add(pf, ID_STATUS + i, szName, NULL, NULL);
            LineList_SetPicture(pf, &s_pictures, ID_STATUS + i, StatusPic_Get((int)i));
        }
    }
}

/* A line of the list is one line: without this the words on both sides of a line end would run together. */
static void MakeOneLine(WCHAR *pszOut, UINT cchOut, const WCHAR *pszText)
{
    UINT i = 0;

    for (; *pszText != L'\0' && i + 2 < cchOut; pszText++)
    {
        if (*pszText == L'\r')
            continue;

        if (*pszText != L'\n')
        {
            pszOut[i++] = *pszText;
            continue;
        }

        if (i > 0 && StrChrW(L".,:;!? ", pszOut[i - 1]) == NULL)
            pszOut[i++] = L',';
        pszOut[i++] = L' ';
    }

    pszOut[i] = L'\0';
}

static void LoadKinds(void)
{
    int cx = GetSystemMetrics(SM_CXSMICON);

    s_ahKinds[NIIF_INFO] = StockIcon_Load(STOCK_INFO, cx);
    s_ahKinds[NIIF_WARNING] = StockIcon_Load(STOCK_WARNING, cx);
    s_ahKinds[NIIF_ERROR] = StockIcon_Load(STOCK_ERROR, cx);
}

static void ForgetKinds(void)
{
    UINT i;

    for (i = 0; i < ARRAYSIZE(s_ahKinds); i++)
    {
        if (s_ahKinds[i] != NULL)
            DestroyIcon(s_ahKinds[i]);
        s_ahKinds[i] = NULL;
    }
}

static void FillWithNotes(LINEFILL *pf)
{
    WCHAR szTitle[NOTE_TITLE];
    WCHAR szText[ENTRY_CCH];
    WCHAR szButtons[32];
    const NOTE *pn;
    UINT i;

    for (i = 0; (pn = Notify_Get(i)) != NULL; i++)
    {
        MakeOneLine(szText, ARRAYSIZE(szText), pn->szText);
        szButtons[0] = L'\0';
        if (pn->cButtons > 0)
            wnsprintfW(szButtons, ARRAYSIZE(szButtons),
                Str_Load(pn->cButtons == 1 ? IDS_NOTE_BUTTON : IDS_NOTE_BUTTONS), pn->cButtons);

        Notify_GetTitle(pn, szTitle, ARRAYSIZE(szTitle));
        if (szTitle[0] != L'\0')
            LineList_Add(pf, pn->idNote, szTitle, szText, szButtons);
        else
            LineList_Add(pf, pn->idNote, szText, L"", szButtons);

        /* One picture for all of a kind: they are kept by that, and not by the line. */
        LineList_SetPicture(pf, &s_pictures, Notify_GetKind(pn), s_ahKinds[Notify_GetKind(pn)]);
    }

    /* An empty list reads as nothing at all. That of the icons has the clock. */
    if (i == 0)
    {
        LineList_Add(pf, 0, Str_Load(IDS_NONOTES), L"", L"");
        LineList_SetPicture(pf, &s_pictures, 0, NULL);
    }
}

/* fQuiet: something may have changed while the list is open, and the user has not asked. */
static void Fill(HWND hwndDlg, BOOL fQuiet)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_TRAYLIST);
    LINEFILL fill;

    /* Windows may answer a question of ours with messages in between. */
    if (s_fFilling)
        return;

    s_fFilling = TRUE;
    LineList_Begin(&fill, hwndList, fQuiet);
    if (s_fNotes)
        FillWithNotes(&fill);
    else
        FillWithIcons(&fill);
    if (LineList_End(&fill) && s_fNotes)
    {
        LineList_TakeKeyboard(hwndList);
        NoteBox_Choose(hwndDlg, (DWORD)LineList_GetChosen(hwndList));
    }
    if (s_fNotes)
        NoteBox_Place(hwndDlg);
    s_fFilling = FALSE;
}

/*
 * Shift+F10 asks for the menu wherever it comes from. For the Applications
 * key Windows itself puts the question into the queue, and not every time
 * on every computer: a user had icons whose menu came on Shift+F10 only.
 */
static LRESULT CALLBACK ListProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg == WM_KEYUP && wParam == VK_APPS && !s_fNotes)
    {
        SendMessageW(GetParent(hwnd), WM_CONTEXTMENU, (WPARAM)hwnd, -1);
        return 0;
    }

    return CallWindowProcW(s_pfnList, hwnd, uMsg, wParam, lParam);
}

static void OnInit(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_TRAYLIST);

    s_pfnList = (WNDPROC)SetWindowLongPtrW(hwndList, GWLP_WNDPROC, (LONG_PTR)ListProc);

    LineList_Init(hwndList, s_fNotes ? c_acxNotes : c_acxIcons);
    LineList_InitPictures(hwndList, &s_pictures);
    if (s_fNotes)
    {
        LoadKinds();
        NoteBox_Begin(hwndDlg);
    }
    Fill(hwndDlg, FALSE);
    SetTimer(hwndDlg, 1, LOOK_MS, NULL);
    s_hwndDlg = hwndDlg;
    SetForegroundWindow(hwndDlg);
}

static void Choose(HWND hwndDlg, int nAction)
{
    DWORD id = (DWORD)LineList_GetChosen(GetDlgItem(hwndDlg, IDC_TRAYLIST));

    /* Told before the dialog closes: only a program in front may let another come there. */
    if (id != 0 && s_fNotes)
        Notify_Click(id);
    else if (id >= ID_STATUS)
    {
        /* It may ask what to open, and the user may say nothing: then they are still here. */
        if (!Status_Open((int)(id - ID_STATUS), nAction == TRAY_MENU))
            return;
    }
    else if (id != 0)
        Tray_Tell(id, nAction);

    EndDialog(hwndDlg, IDOK);
}

/* TRUE if it was one of the notification's own buttons. */
static BOOL PressOnNote(HWND hwndDlg, int nControl)
{
    if (!s_fNotes)
        return FALSE;

    switch (NoteBox_Press(hwndDlg, nControl))
    {
    case NOTEBOX_CLOSE:
        EndDialog(hwndDlg, IDOK);
        return TRUE;

    case NOTEBOX_STAY:
        /* That one is gone from the list. On to the next. */
        SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(hwndDlg, IDC_TRAYLIST), TRUE);
        Fill(hwndDlg, FALSE);
        return TRUE;
    }

    return FALSE;
}

static void OnListNotify(HWND hwndDlg, const NMHDR *pnm)
{
    if (LineList_IsDoubleClick(pnm))
        Choose(hwndDlg, TRAY_DOUBLECLICK);
    else if (LineList_IsNewChoice(pnm) && s_fNotes && !s_fFilling)
        NoteBox_Choose(hwndDlg, (DWORD)LineList_GetChosen(pnm->hwndFrom));
}

static INT_PTR CALLBACK TrayDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
        OnInit(hwndDlg);
        return TRUE;

    case WM_TIMER:
        Fill(hwndDlg, TRUE);
        return TRUE;

    case WM_NOTIFY:
        if (((const NMHDR *)lParam)->idFrom == IDC_TRAYLIST)
            OnListNotify(hwndDlg, (const NMHDR *)lParam);
        break;

    case WM_CONTEXTMENU:
        if ((HWND)wParam != GetDlgItem(hwndDlg, IDC_TRAYLIST))
            break;

        /* A notification has no menu, and is not opened by mistake. */
        if (s_fNotes)
            MessageBeep(MB_OK);
        else
            Choose(hwndDlg, TRAY_MENU);
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDOK:
            if (PressOnNote(hwndDlg, IDOK))
                return TRUE;

            /* Ctrl+Enter is the double click some programs wait for. */
            Choose(hwndDlg, GetKeyState(VK_CONTROL) < 0 ? TRAY_DOUBLECLICK : TRAY_CLICK);
            return TRUE;

        case IDC_TRAYMENU:
            Choose(hwndDlg, TRAY_MENU);
            return TRUE;

        case IDCANCEL:
            EndDialog(hwndDlg, IDCANCEL);
            return TRUE;

        default:
            if (HIWORD(wParam) == BN_CLICKED && PressOnNote(hwndDlg, LOWORD(wParam)))
                return TRUE;
            break;
        }
        break;

    case WM_DESTROY:
        s_hwndDlg = NULL;
        NoteBox_End();
        ForgetKinds();
        break;
    }

    return FALSE;
}

static void Show(HWND hwndOwner, BOOL fNotes)
{
    if (s_hwndDlg != NULL && !s_fAgain && fNotes == s_fNotes)
    {
        Fill(s_hwndDlg, FALSE);
        A11y_TellListItem(GetDlgItem(s_hwndDlg, IDC_TRAYLIST));
        SetForegroundWindow(s_hwndDlg);
        return;
    }

    s_fNextNotes = fNotes;
    s_hwndNext = hwndOwner;

    /* The other list: this one closes first, so that a screen reader hears of a new one. */
    if (s_hwndDlg != NULL)
    {
        s_fAgain = TRUE;
        EndDialog(s_hwndDlg, IDCANCEL);
        return;
    }

    do
    {
        s_fAgain = FALSE;
        s_fNotes = s_fNextNotes;
        DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(s_fNotes ? DLG_NOTES : DLG_TRAY), s_hwndNext, TrayDlgProc, 0);
    } while (s_fAgain);
}

void TrayDlg_ShowIcons(HWND hwndOwner)
{
    Show(hwndOwner, FALSE);
}

void TrayDlg_ShowNotes(HWND hwndOwner)
{
    Show(hwndOwner, TRUE);
}
