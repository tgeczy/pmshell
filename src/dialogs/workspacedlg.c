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
