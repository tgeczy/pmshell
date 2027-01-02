/*
 * WORKSPACEDLG.C
 *   Which groups a workspace shows.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "workspacedlg.h"
#include "a11y.h"
#include "model.h"
#include "util.h"
#include "workspaces.h"

static int CALLBACK CompareNames(LPARAM lParam1, LPARAM lParam2, LPARAM lParamSort)
{
    (void)lParamSort;
    return StrCmpLogicalW(((const PMGROUP *)lParam1)->pszName, ((const PMGROUP *)lParam2)->pszName);
}

/* Main and the Desktop are not in the list: they are in every workspace. */
static void Fill(HWND hwndList)
{
    LVCOLUMNW lvc;
    LVITEMW lvi;
    RECT rc;
    UINT i;

    ListView_SetExtendedListViewStyle(hwndList, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT);
    GetClientRect(hwndList, &rc);
    lvc.mask = LVCF_WIDTH;
    lvc.cx = rc.right - GetSystemMetrics(SM_CXVSCROLL);
    SendMessageW(hwndList, LVM_INSERTCOLUMNW, 0, (LPARAM)&lvc);

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_TEXT | LVIF_PARAM;
    for (i = 0; i < Model_CountAll(); i++)
    {
        PMGROUP *pg = Model_GetAny(i);

        if (pg->fDesktop || pg->pszRel[0] == L'\0')
            continue;
        lvi.pszText = pg->pszName;
        lvi.lParam = (LPARAM)pg;
        lvi.iItem = ListView_GetItemCount(hwndList);
        SendMessageW(hwndList, LVM_INSERTITEMW, 0, (LPARAM)&lvi);
    }
    ListView_SortItems(hwndList, CompareNames, 0);

    for (i = 0; i < (UINT)ListView_GetItemCount(hwndList); i++)
    {
        lvi.mask = LVIF_PARAM;
        lvi.iItem = (int)i;
        if (SendMessageW(hwndList, LVM_GETITEMW, 0, (LPARAM)&lvi))
            ListView_SetCheckState(hwndList, (int)i, Workspaces_Shows((const PMGROUP *)lvi.lParam));
    }
    A11y_SelectListItem(hwndList, 0);
}

static void CheckAll(HWND hwndList, BOOL fCheck)
{
    int i;

    for (i = 0; i < ListView_GetItemCount(hwndList); i++)
        ListView_SetCheckState(hwndList, i, fCheck);
}

/* TRUE if the workspace has another set of groups now. */
static BOOL Keep(HWND hwndList)
{
    BOOL fChanged = FALSE;
    LVITEMW lvi;
    int i;

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_PARAM;
    for (i = 0; i < ListView_GetItemCount(hwndList); i++)
    {
        const PMGROUP *pg;
        BOOL fIn = ListView_GetCheckState(hwndList, i) != 0;

        lvi.iItem = i;
        if (!SendMessageW(hwndList, LVM_GETITEMW, 0, (LPARAM)&lvi))
            continue;
        pg = (const PMGROUP *)lvi.lParam;
        if (fIn == Workspaces_Shows(pg))
            continue;

        if (fIn)
            Workspaces_PutIn(pg->pszRel);
        else
            Workspaces_TakeOut(pg->pszRel);
        fChanged = TRUE;
    }
    return fChanged;
}

static INT_PTR CALLBACK WorkspaceDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_WSGROUPS);
    WCHAR szName[WORKSPACE_CCH];
    WCHAR szTitle[WORKSPACE_CCH + 64];

    (void)lParam;
    switch (uMsg)
    {
    case WM_INITDIALOG:
        Workspaces_GetName(Workspaces_Current(), szName, ARRAYSIZE(szName));
        wnsprintfW(szTitle, ARRAYSIZE(szTitle), Str_Load(IDS_WS_GROUPSTITLE), szName);
        SetWindowTextW(hwndDlg, szTitle);
        Fill(hwndList);
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDC_WSALL:
        case IDC_WSNONE:
            CheckAll(hwndList, LOWORD(wParam) == IDC_WSALL);
            SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndList, TRUE);
            return TRUE;

        case IDOK:
            EndDialog(hwndDlg, Keep(hwndList));
            return TRUE;

        case IDCANCEL:
            EndDialog(hwndDlg, FALSE);
            return TRUE;
        }
        break;
    }

    return FALSE;
}

BOOL WorkspaceDlg_Show(HWND hwndOwner)
{
    return DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_WSGROUPS), hwndOwner, WorkspaceDlgProc, 0) == TRUE;
}

/* ---- Their order ---- */

typedef struct ORDERDATA {
    UINT    anOrder[WORKSPACES_MAX];
    UINT    c;
    BOOL    fMoved;     /* without that, free places between them stay, and so do the keys */
    WNDPROC pfnList;
} ORDERDATA;

/* "3  Work": Home is always the first. */
static void SetLine(HWND hwndList, const ORDERDATA *pData, UINT i, BOOL fReplace)
{
    WCHAR szName[WORKSPACE_CCH];
    WCHAR szLine[WORKSPACE_CCH + 16];

    Workspaces_GetName(pData->anOrder[i], szName, ARRAYSIZE(szName));
    wnsprintfW(szLine, ARRAYSIZE(szLine), Str_Load(IDS_WS_PLACE), i + 2, szName);
    if (fReplace)
        SendMessageW(hwndList, LB_DELETESTRING, i, 0);
    SendMessageW(hwndList, LB_INSERTSTRING, i, (LPARAM)szLine);
}

static void MoveLine(HWND hwndDlg, ORDERDATA *pData, BOOL fUp)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_WSORDER);
    UINT i = (UINT)SendMessageW(hwndList, LB_GETCURSEL, 0, 0);
    UINT iNew = fUp ? i - 1 : i + 1;
    UINT n;

    SetFocus(hwndList);
    if (i >= pData->c || iNew >= pData->c)
    {
        MessageBeep(MB_OK);
        return;
    }
    pData->fMoved = TRUE;
    n = pData->anOrder[i];
    pData->anOrder[i] = pData->anOrder[iNew];
    pData->anOrder[iNew] = n;
    SetLine(hwndList, pData, i, TRUE);
    SetLine(hwndList, pData, iNew, TRUE);
    SendMessageW(hwndList, LB_SETCURSEL, iNew, 0);
}

/* Ctrl+Up and Ctrl+Down, as for the items of a group and in the list on F6. */
static LRESULT CALLBACK OrderListProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    ORDERDATA *pData = (ORDERDATA *)GetWindowLongPtrW(GetParent(hwnd), DWLP_USER);

    if (uMsg == WM_KEYDOWN && (wParam == VK_UP || wParam == VK_DOWN) && GetKeyState(VK_CONTROL) < 0)
    {
        PostMessageW(GetParent(hwnd), WM_COMMAND, wParam == VK_UP ? IDC_MOVEUP : IDC_MOVEDOWN, 0);
        return 0;
    }
    return CallWindowProcW(pData->pfnList, hwnd, uMsg, wParam, lParam);
}

static INT_PTR CALLBACK OrderDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    ORDERDATA *pData = (ORDERDATA *)GetWindowLongPtrW(hwndDlg, DWLP_USER);
    HWND hwndList = GetDlgItem(hwndDlg, IDC_WSORDER);
    UINT i;

    switch (uMsg)
    {
    case WM_INITDIALOG:
        if (pData != NULL)
            return TRUE;        /* not from Windows */
        pData = (ORDERDATA *)lParam;
        SetWindowLongPtrW(hwndDlg, DWLP_USER, lParam);
        for (i = 0; i < pData->c; i++)
            SetLine(hwndList, pData, i, FALSE);
        SendMessageW(hwndList, LB_SETCURSEL, 0, 0);
        pData->pfnList = (WNDPROC)SetWindowLongPtrW(hwndList, GWLP_WNDPROC, (LONG_PTR)OrderListProc);
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDC_MOVEUP:
        case IDC_MOVEDOWN:
            MoveLine(hwndDlg, pData, LOWORD(wParam) == IDC_MOVEUP);
            return TRUE;

        case IDOK:
            if (pData->fMoved)
                Workspaces_SetOrder(pData->anOrder, pData->c);
            EndDialog(hwndDlg, TRUE);
            return TRUE;

        case IDCANCEL:
            EndDialog(hwndDlg, FALSE);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

void WorkspaceDlg_Order(HWND hwndOwner)
{
    ORDERDATA data;

    ZeroMemory(&data, sizeof(data));
    data.c = Workspaces_GetOrder(data.anOrder);
    if (data.c > 0)
        DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_WSORDER), hwndOwner, OrderDlgProc, (LPARAM)&data);
}
