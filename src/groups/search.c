/*
 * SEARCH.C
 *   The search box on the bar under the menu, and the window of its
 *   results.
 *
 *   Enter in the box starts the best match, as in the Start menu of
 *   Windows 7. The results window is made when the user leaves the box
 *   for it, with Tab or the down arrow, and not while they type: a new MDI
 *   child takes the keyboard, and a search box that loses the keyboard
 *   at the first letter is no search box. Once the window is there it
 *   follows the typing.
 *
 *   What the search has found is told at once all the same: a status
 *   line beside the box shows the best match and how many there are, and
 *   a screen reader reads it out a moment after the typing stops. It is
 *   highlighted, and so is the first result while the keyboard is in the
 *   box: that is the one Enter starts.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "search.h"
#include "dpi.h"
#include "a11y.h"
#include "frame.h"
#include "group.h"
#include "itemops.h"
#include "sysint.h"
#include "util.h"
#include "workspace.h"

#define GAP             4
#define LABEL_WIDTH     40
#define BOX_WIDTH       260
#define TEXT_CCH        128
#define STATUS_CCH      (2 * MAX_PATH + 32)

/* How long the typing must rest before the status is told, in milliseconds. */
#define STATUS_DELAY    400

static HWND    s_hwndLabel;
static HWND    s_hwndBox;
static HWND    s_hwndStatus;
static HWND    s_hwndPicture;    /* left of it, see Search_TellLater */
static PMGROUP s_results;       /* the group of the results; fResults is set */
static HWND    s_hwndBefore;    /* the group that was current before them */
static BOOL    s_fBusy;         /* our own change of the box: do not react */
static BOOL    s_fMatch;        /* the status is a match, not "No match" */
static BOOL    s_fTellAgain;    /* the keyboard has come to the box: tell the match even if it is no news */
static WCHAR   s_szLater[TEXT_CCH]; /* what is to be read out, as long as it is the status */
static RECT    s_rcStatus;      /* the room for the status; it takes what its text needs */

/* ---- The results ---- */

static void GetText(WCHAR *pszText, UINT cchText)
{
    GetWindowTextW(s_hwndBox, pszText, (int)cchText);
    StrTrimW(pszText, L" \t");
}

/* Adds the items that match to the results, named "Item, Group". */
static void AddMatches(const WCHAR *pszText, BOOL fAtStart)
{
    int cchText = lstrlenW(pszText);
    UINT iGroup, iItem;

    /* Also those the workspace does not show. */
    for (iGroup = 0; iGroup < Model_CountAll(); iGroup++)
    {
        PMGROUP *pg = Model_GetAny(iGroup);

        for (iItem = 0; iItem < pg->cItems; iItem++)
        {
            const PMITEM *pi = &pg->pItems[iItem];
            BOOL fStarts = (StrCmpNIW(pi->pszName, pszText, cchText) == 0);
            WCHAR szName[2 * MAX_PATH];

            if (fStarts != fAtStart || StrStrIW(pi->pszName, pszText) == NULL)
                continue;

            /* A comma, not brackets: a screen reader reads brackets out. */
            wnsprintfW(szName, ARRAYSIZE(szName), L"%s, %s", pi->pszName, pg->pszName);
            if (Model_AddItem(&s_results, szName, pi->pszPath))
            {
                s_results.pItems[s_results.cItems - 1].pgHome = pg;
                s_results.pItems[s_results.cItems - 1].fPlace = pi->fPlace;
            }
        }
    }
}

/*
 * Collects every item whose name holds the text. The names that begin
 * with it come first, then the names that hold it further in.
 */
static void BuildResults(const WCHAR *pszText)
{
    UINT cAtStart;

    Model_ClearItems(&s_results);

    AddMatches(pszText, TRUE);
    Model_SortItems(&s_results, 0);
    cAtStart = s_results.cItems;

    AddMatches(pszText, FALSE);
    Model_SortItems(&s_results, cAtStart);
}

/* The frame may be hidden: its children are asked what they would show. */
static BOOL IsPictureShown(void)
{
    return (GetWindowLongW(s_hwndPicture, GWL_STYLE) & WS_VISIBLE) != 0;
}

/* As wide as its text, so that the highlight is on the words and not on the rest of the bar. */
static void PlaceStatus(void)
{
    WCHAR szText[STATUS_CCH];
    int cch = GetWindowTextW(s_hwndStatus, szText, ARRAYSIZE(szText));
    int cxPicture = IsPictureShown() ? Dpi_Metric(SM_CXSMICON) + GAP : 0;
    int cxRoom = max(0, s_rcStatus.right - s_rcStatus.left - cxPicture);
    SIZE size = { 0, 0 };
    HDC hdc = GetDC(s_hwndStatus);

    if (hdc != NULL)
    {
        HGDIOBJ hOld = SelectObject(hdc, (HFONT)SendMessageW(s_hwndStatus, WM_GETFONT, 0, 0));

        GetTextExtentPoint32W(hdc, szText, cch, &size);
        SelectObject(hdc, hOld);
        ReleaseDC(s_hwndStatus, hdc);
    }

    MoveWindow(s_hwndStatus, s_rcStatus.left + cxPicture, s_rcStatus.top, min(size.cx, cxRoom),
        s_rcStatus.bottom - s_rcStatus.top, TRUE);
}

/* Shows a status text; if it is news, has a screen reader read it out. */
static void SetStatus(const WCHAR *pszStatus, BOOL fMatch)
{
    WCHAR szOld[STATUS_CCH];
    BOOL fAgain = (fMatch && s_fTellAgain);

    s_fTellAgain = FALSE;
    GetWindowTextW(s_hwndStatus, szOld, ARRAYSIZE(szOld));
    if (lstrcmpW(szOld, pszStatus) == 0 && !fAgain)
        return;

    s_fMatch = fMatch;
    ShowWindow(s_hwndPicture, SW_HIDE);
    SetWindowTextW(s_hwndStatus, pszStatus);
    PlaceStatus();
    if (pszStatus[0] != L'\0')
        A11y_AnnounceStatus(s_hwndStatus);
}

void Search_Tell(const WCHAR *pszText)
{
    SetStatus(L"", FALSE);
    SetStatus(pszText, FALSE);
}

void Search_TellLater(const WCHAR *pszText, UINT msLater)
{
    int cySmall = Dpi_Metric(SM_CYSMICON);

    s_fMatch = FALSE;
    Str_Copy(s_szLater, ARRAYSIZE(s_szLater), pszText);
    SetWindowTextW(s_hwndStatus, s_szLater);
    MoveWindow(s_hwndPicture, s_rcStatus.left, (s_rcStatus.top + s_rcStatus.bottom - cySmall) / 2,
        Dpi_Metric(SM_CXSMICON), cySmall, TRUE);
    ShowWindow(s_hwndPicture, SW_SHOWNA);
    PlaceStatus();
    SetTimer(g_hwndFrame, IDT_FINDLATER, msLater, NULL);
}

static void TellNow(void)
{
    WCHAR szText[STATUS_CCH];

    GetWindowTextW(s_hwndStatus, szText, ARRAYSIZE(szText));
    if (lstrcmpW(szText, s_szLater) == 0 && IsPictureShown())
        A11y_AnnounceStatus(s_hwndStatus);
}

/* The typing has rested: tell the best match, as "Item, Group, 1 of 7". */
static void TellStatus(void)
{
    WCHAR szText[TEXT_CCH];
    WCHAR szStatus[STATUS_CCH];

    /* Only for someone who is still in the box. */
    if (GetFocus() != s_hwndBox)
        return;

    GetText(szText, ARRAYSIZE(szText));
    if (szText[0] == L'\0')
    {
        SetStatus(L"", FALSE);
        return;
    }

    /* A results window that is shown is up to date already. */
    if (s_results.hwnd == NULL)
        BuildResults(szText);

    if (s_results.cItems == 0)
    {
        SetStatus(Str_Load(IDS_FINDNOMATCH), FALSE);
        return;
    }

    wnsprintfW(szStatus, ARRAYSIZE(szStatus), Str_Load(IDS_FINDSTATUS),
        s_results.pItems[0].pszName, (int)s_results.cItems);
    SetStatus(szStatus, TRUE);
}

static void RemoveResults(void)
{
    if (s_results.hwnd != NULL)
        SendMessageW(g_hwndMDI, WM_MDIDESTROY, (WPARAM)s_results.hwnd, 0);

    Model_ClearItems(&s_results);
}

/* Finds what is typed now; if that is nothing, says so and stays in the box. */
static BOOL FindNow(void)
{
    WCHAR szText[TEXT_CCH];

    GetText(szText, ARRAYSIZE(szText));
    if (szText[0] == L'\0')
    {
        Msg_Show(g_hwndFrame, IDS_FINDEMPTY, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        SetFocus(s_hwndBox);
        return FALSE;
    }

    /* A results window that is shown is up to date already. */
    if (s_results.hwnd == NULL)
        BuildResults(szText);

    if (s_results.cItems == 0)
    {
        Msg_Show(g_hwndFrame, IDS_FINDNONE, szText, NULL, MB_OK | MB_ICONINFORMATION);
        SetFocus(s_hwndBox);
        return FALSE;
    }

    return TRUE;
}

/* Enter in the box: start the best match. The keyboard stays where it is. */
static void StartBest(UINT fHow)
{
    WCHAR szPath[MAX_PATH];

    if (!FindNow())
        return;

    /* A copy: while the program starts, the results may be collected afresh. */
    Str_Copy(szPath, ARRAYSIZE(szPath), s_results.pItems[0].pszPath);
    Items_Launch(g_hwndFrame, szPath, fHow);
}

/* Tab or the down arrow in the box: show the results and go there. */
static void GoToResults(void)
{
    if (!FindNow())
        return;

    /* The results may be there from a search before this one, and the user in another group since. */
    if (Workspace_GetActive() != &s_results)
        s_hwndBefore = (HWND)SendMessageW(g_hwndMDI, WM_MDIGETACTIVE, 0, 0);

    if (s_results.hwnd == NULL)
        GroupWnd_Create(&s_results, FALSE);

    Workspace_OpenGroup(&s_results, 0);
}

/* ---- For the rest of the program ---- */

BOOL Search_Create(HWND hwndFrame, HFONT hFont)
{
    WCHAR szCue[64] = L"";

    /* The label comes first, so that the box right after it takes its name. */
    s_hwndLabel = CreateWindowExW(0, L"STATIC", Str_Load(IDS_FINDLABEL),
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE | SS_NOPREFIX,
        0, 0, 0, 0, hwndFrame, NULL, g_hInst, NULL);

    s_hwndBox = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", NULL,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
        0, 0, 0, 0, hwndFrame, (HMENU)(UINT_PTR)IDC_FINDTEXT, g_hInst, NULL);

    s_hwndStatus = CreateWindowExW(0, L"STATIC", NULL,
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE | SS_NOPREFIX | SS_ENDELLIPSIS,
        0, 0, 0, 0, hwndFrame, NULL, g_hInst, NULL);

    s_hwndPicture = CreateWindowExW(0, L"STATIC", NULL, WS_CHILD | SS_ICON | SS_REALSIZECONTROL,
        0, 0, 0, 0, hwndFrame, NULL, g_hInst, NULL);

    if (s_hwndLabel == NULL || s_hwndBox == NULL || s_hwndStatus == NULL || s_hwndPicture == NULL)
        return FALSE;

    SendMessageW(s_hwndPicture, STM_SETICON, (WPARAM)LoadImageW(g_hInst, MAKEINTRESOURCEW(IDI_GROUP), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED), 0);
    SendMessageW(s_hwndLabel, WM_SETFONT, (WPARAM)hFont, FALSE);
    SendMessageW(s_hwndBox, WM_SETFONT, (WPARAM)hFont, FALSE);
    SendMessageW(s_hwndStatus, WM_SETFONT, (WPARAM)hFont, FALSE);
    SendMessageW(s_hwndBox, EM_LIMITTEXT, TEXT_CCH - 1, 0);

    /* Windows XP cuts off a part of the first letter. */
    if (!Windows_IsAtLeast(6, 0))
        Str_Copy(szCue, ARRAYSIZE(szCue), L" ");
    Str_Cat(szCue, ARRAYSIZE(szCue), Str_Load(IDS_FINDCUE));
    SendMessageW(s_hwndBox, EM_SETCUEBANNER, FALSE, (LPARAM)szCue);
    A11y_SetName(s_hwndBox, Str_Load(IDS_FINDNAME));

    s_results.pszName = Str_Dup(Str_Load(IDS_RESULTSTITLE));
    s_results.pszRel = Str_Dup(L"");
    s_results.fResults = TRUE;

    return s_results.pszName != NULL && s_results.pszRel != NULL;
}

void Search_Layout(int x, int y, int cx, int cy)
{
    int cxLabel = Dpi_Scale(LABEL_WIDTH);
    int cxBox = min(Dpi_Scale(BOX_WIDTH), max(0, cx - cxLabel - GAP));
    int xBox = x + cxLabel + GAP;
    int xStatus = xBox + cxBox + 2 * GAP;

    MoveWindow(s_hwndLabel, x, y, LABEL_WIDTH, cy, TRUE);
    MoveWindow(s_hwndBox, xBox, y, cxBox, cy, TRUE);

    SetRect(&s_rcStatus, xStatus, y, max(xStatus, x + cx), y + cy);
    PlaceStatus();
}

HBRUSH Search_OnColor(HWND hwnd, HDC hdc)
{
    if (hwnd != s_hwndStatus || !s_fMatch)
        return NULL;

    SetTextColor(hdc, GetSysColor(COLOR_HIGHLIGHTTEXT));
    SetBkColor(hdc, GetSysColor(COLOR_HIGHLIGHT));
    return GetSysColorBrush(COLOR_HIGHLIGHT);
}

void Search_Focus(void)
{
    SetFocus(s_hwndBox);
    SendMessageW(s_hwndBox, EM_SETSEL, 0, -1);
}

void Search_Show(void)
{
    /*
     * Restored now: Windows does it for SwitchTo only once we have answered,
     * after the message below, and the keyboard would end up in the group.
     */
    if (IsIconic(g_hwndFrame))
    {
        Frame_SetFocusFor(s_hwndBox);
        ShowWindow(g_hwndFrame, SW_RESTORE);
    }

    g_sysint.SwitchTo(g_hwndFrame);

    /* Later: coming to the front, the frame first gives the keyboard back to where it was. */
    if (IsWindowEnabled(g_hwndFrame))
        PostMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_FIND, 0);
}

BOOL Search_HasFocus(void)
{
    return GetFocus() == s_hwndBox;
}

void Search_Cancel(void)
{
    BOOL fHadFocus = (GetFocus() != NULL);
    BOOL fInResults = (Workspace_GetActive() == &s_results);

    s_fBusy = TRUE;
    SetWindowTextW(s_hwndBox, L"");
    s_fBusy = FALSE;

    KillTimer(g_hwndFrame, IDT_FINDSTATUS);
    SetStatus(L"", FALSE);

    RemoveResults();

    /* The user may have gone on to another group since. */
    if (fInResults && s_hwndBefore != NULL && IsWindow(s_hwndBefore))
        SendMessageW(g_hwndMDI, WM_MDIACTIVATE, (WPARAM)s_hwndBefore, 0);
    s_hwndBefore = NULL;

    if (fHadFocus)
        Workspace_FocusActive();
}

BOOL Search_HasResults(void)
{
    return s_results.hwnd != NULL;
}

void Search_Update(void)
{
    WCHAR szText[TEXT_CCH];
    WCHAR szChosen[MAX_PATH] = L"";
    BOOL fInBox = (GetFocus() == s_hwndBox);
    int iItem;

    if (s_results.hwnd == NULL)
        return;

    GetText(szText, ARRAYSIZE(szText));
    if (szText[0] == L'\0')
    {
        RemoveResults();

        /* Removing a window moves the keyboard; the typing goes on in the box. */
        if (fInBox)
            SetFocus(s_hwndBox);
        return;
    }

    iItem = GroupWnd_GetSelection(&s_results);
    if (iItem >= 0 && (UINT)iItem < s_results.cItems)
        Str_Copy(szChosen, ARRAYSIZE(szChosen), s_results.pItems[iItem].pszPath);

    BuildResults(szText);
    GroupWnd_Refresh(&s_results);

    /* Someone who is among the results stays on the same one, wherever it has gone;
       in the box the first is chosen, the one Enter starts. */
    iItem = fInBox ? 0 : Model_FindItemByPath(&s_results, szChosen);
    if (iItem >= 0)
        GroupWnd_Select(&s_results, iItem);
}

BOOL Search_OnCommand(UINT id, UINT uCode)
{
    if (id != IDC_FINDTEXT)
        return FALSE;

    if (uCode == EN_CHANGE && !s_fBusy)
    {
        Search_Update();

        /* Each letter starts the wait afresh, so fast typing is told once. */
        SetTimer(g_hwndFrame, IDT_FINDSTATUS, STATUS_DELAY, NULL);
    }
    else if (uCode == EN_SETFOCUS)
    {
        GroupWnd_Select(&s_results, 0);

        /* The user may have left before the last text was told, or heard other results since. */
        s_fTellAgain = TRUE;
        SetTimer(g_hwndFrame, IDT_FINDSTATUS, STATUS_DELAY, NULL);
    }

    return TRUE;
}

BOOL Search_OnTimer(UINT_PTR idTimer)
{
    if (idTimer == IDT_FINDLATER)
    {
        KillTimer(g_hwndFrame, IDT_FINDLATER);
        TellNow();
        return TRUE;
    }
    if (idTimer != IDT_FINDSTATUS)
        return FALSE;

    KillTimer(g_hwndFrame, IDT_FINDSTATUS);
    TellStatus();
    return TRUE;
}

int Search_PreTranslate(const MSG *pmsg)
{
    HWND hwndFocus = GetFocus();

    /* Alt+Enter in the box is not Properties of an item nobody is looking at. */
    if (pmsg->message == WM_SYSKEYDOWN && pmsg->wParam == VK_RETURN && hwndFocus == s_hwndBox)
        return KEY_NOACCEL;

    if (pmsg->message != WM_KEYDOWN)
        return KEY_NORMAL;

    if (hwndFocus == s_hwndBox)
    {
        BOOL fCtrl = (GetKeyState(VK_CONTROL) < 0);

        switch (pmsg->wParam)
        {
        case VK_RETURN:
            StartBest(GetKeyState(VK_SHIFT) >= 0 ? LAUNCH_NORMAL : fCtrl ? LAUNCH_ADMIN : LAUNCH_MINIMIZED);
            return KEY_CONSUMED;

        case VK_DOWN:
            GoToResults();
            return KEY_CONSUMED;

        case VK_TAB:
            if (fCtrl)
                break;      /* Ctrl+Tab still moves between the groups */

            /* With nothing typed, Tab goes on round to the group's list. */
            if (GetWindowTextLengthW(s_hwndBox) == 0)
                Workspace_FocusActive();
            else
                GoToResults();
            return KEY_CONSUMED;

        case VK_ESCAPE:
            Search_Cancel();
            return KEY_CONSUMED;

        case VK_F2:
            if (fCtrl)
                break;      /* Ctrl+F2 is for the group, wherever the keyboard is */
            return KEY_NOACCEL;

        case 'V':
        case VK_LEFT:
        case VK_RIGHT:
        case VK_UP:
        case VK_DELETE:
        case VK_F7:
        case VK_F8:
            /* Delete edits the text; none of these acts on the group behind. */
            return KEY_NOACCEL;
        }
    }
    else if (pmsg->wParam == VK_ESCAPE && s_results.hwnd != NULL &&
        (hwndFocus == s_results.hwndList || hwndFocus == s_results.hwnd))
    {
        Search_Cancel();
        return KEY_CONSUMED;
    }

    return KEY_NORMAL;
}
