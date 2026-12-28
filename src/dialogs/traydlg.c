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
#include "notebox.h"
#include "notify.h"
#include "status.h"
#include "tray.h"
#include "util.h"

#define ENTRY_CCH   700

/* The lines of status.h have these numbers, which no icon ever reaches. */
#define ID_STATUS   0xFFFFFF00u

/* The dialog that is open; there is never more than one. */
static HWND s_hwndDlg;
static BOOL s_fNotes;       /* it lists the notifications, not the icons */
static BOOL s_fAgain;       /* another list was asked for while one was open: */
static BOOL s_fNextNotes;   /* which, */
static HWND s_hwndNext;     /* and for whom */
static WNDPROC s_pfnList;

/* id: the icon's or the notification's; 0 for neither. */
static void AddEntry(HWND hwndList, const WCHAR *pszText, DWORD id)
{
    int iEntry = ListBox_AddString(hwndList, pszText);

    if (iEntry >= 0)
        ListBox_SetItemData(hwndList, iEntry, id);
}

static void FillWithIcons(HWND hwndList)
{
    WCHAR szName[ENTRY_CCH];
    const TRAYICON *pti;
    UINT i;

    for (i = 0; (pti = Tray_Get(i)) != NULL; i++)
    {
        Tray_GetName(pti, szName, ARRAYSIZE(szName));
        AddEntry(hwndList, szName, pti->idIcon);
    }

    /* The clock is the last one: End goes there. */
    for (i = 0; i < STATUS_COUNT; i++)
    {
        if (Status_GetText((int)i, szName, ARRAYSIZE(szName)))
            AddEntry(hwndList, szName, ID_STATUS + i);
    }
}

/* An entry of a list is one line: without this the words on both sides of a line end would run together. */
static void AddLines(WCHAR *pszOut, UINT cchOut, const WCHAR *pszText)
{
    UINT i = (UINT)lstrlenW(pszOut);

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

static void FillWithNotes(HWND hwndList)
{
    WCHAR szEntry[ENTRY_CCH];
    WCHAR szMore[ENTRY_CCH + 32];
    const NOTE *pn;
    UINT i;

    for (i = 0; (pn = Notify_Get(i)) != NULL; i++)
    {
        Str_Copy(szEntry, ARRAYSIZE(szEntry), pn->szTitle);
        if (szEntry[0] != L'\0')
            Str_Cat(szEntry, ARRAYSIZE(szEntry), L": ");
        AddLines(szEntry, ARRAYSIZE(szEntry), pn->szText);
        if (pn->cButtons > 0)
        {
            wnsprintfW(szMore, ARRAYSIZE(szMore), Str_Load(pn->cButtons == 1 ? IDS_NOTE_BUTTON : IDS_NOTE_BUTTONS),
                szEntry, pn->cButtons);
            AddEntry(hwndList, szMore, pn->idNote);
        }
        else
        {
            AddEntry(hwndList, szEntry, pn->idNote);
        }
    }
}

static void Fill(HWND hwndList)
{
    if (s_fNotes)
        FillWithNotes(hwndList);
    else
        FillWithIcons(hwndList);

    /* An empty list reads as nothing at all. That of the icons has the clock. */
    if (ListBox_GetCount(hwndList) == 0)
        AddEntry(hwndList, Str_Load(IDS_NONOTES), 0);
}

static DWORD GetChosen(HWND hwndList)
{
    int iEntry = ListBox_GetCurSel(hwndList);

    return iEntry >= 0 ? (DWORD)ListBox_GetItemData(hwndList, iEntry) : 0;
}

/* The key was pressed again: as it is now, but on the same line. */
static void Refill(HWND hwndList)
{
    DWORD id = GetChosen(hwndList);
    int i;

    SendMessageW(hwndList, WM_SETREDRAW, FALSE, 0);
    ListBox_ResetContent(hwndList);
    Fill(hwndList);

    i = ListBox_GetCount(hwndList) - 1;
    while (i > 0 && (DWORD)ListBox_GetItemData(hwndList, i) != id)
        i--;

    SendMessageW(hwndList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(hwndList, NULL, TRUE);
    ListBox_SetCurSel(hwndList, i);
    if (s_fNotes)
        NoteBox_Choose(GetParent(hwndList), GetChosen(hwndList));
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

    Fill(hwndList);
    ListBox_SetCurSel(hwndList, 0);
    if (s_fNotes)
    {
        NoteBox_Begin(hwndDlg);
        NoteBox_Choose(hwndDlg, GetChosen(hwndList));
    }
    s_hwndDlg = hwndDlg;
    SetForegroundWindow(hwndDlg);
}

static void Choose(HWND hwndDlg, int nAction)
{
    DWORD id = GetChosen(GetDlgItem(hwndDlg, IDC_TRAYLIST));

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
    HWND hwndList = GetDlgItem(hwndDlg, IDC_TRAYLIST);
    int iEntry = ListBox_GetCurSel(hwndList);

    if (!s_fNotes)
        return FALSE;

    switch (NoteBox_Press(hwndDlg, nControl))
    {
    case NOTEBOX_CLOSE:
        EndDialog(hwndDlg, IDOK);
        return TRUE;

    case NOTEBOX_STAY:
        /* That one is gone from the list. On to the next. */
        SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndList, TRUE);
        ListBox_ResetContent(hwndList);
        Fill(hwndList);
        ListBox_SetCurSel(hwndList, min(iEntry, ListBox_GetCount(hwndList) - 1));
        NoteBox_Choose(hwndDlg, GetChosen(hwndList));
        return TRUE;
    }

    return FALSE;
}

static INT_PTR CALLBACK TrayDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
        OnInit(hwndDlg);
        return TRUE;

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
        case IDC_TRAYLIST:
            if (HIWORD(wParam) == LBN_SELCHANGE && s_fNotes)
                NoteBox_Choose(hwndDlg, GetChosen((HWND)lParam));
            if (HIWORD(wParam) != LBN_DBLCLK)
                break;
            Choose(hwndDlg, TRAY_DOUBLECLICK);
            return TRUE;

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
        break;
    }

    return FALSE;
}

static void Show(HWND hwndOwner, BOOL fNotes)
{
    if (s_hwndDlg != NULL && !s_fAgain && fNotes == s_fNotes)
    {
        Refill(GetDlgItem(s_hwndDlg, IDC_TRAYLIST));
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
