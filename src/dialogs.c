/*
 * DIALOGS.C
 *   The small dialogs that ask the user for something.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "dialogs.h"
#include "group.h"
#include "grouporder.h"
#include "settings.h"
#include "util.h"

/* ---- The name of a group ---- */

typedef struct NAMEGROUPDATA {
    UINT   idsTitle;
    WCHAR *pszName;
    UINT   cchName;
} NAMEGROUPDATA;

/* Reads the name box; on a bad name says so and puts the keyboard back. */
static BOOL ReadName(HWND hwndDlg, WCHAR *pszName, UINT cchName)
{
    GetDlgItemTextW(hwndDlg, IDC_NAME, pszName, (int)cchName);

    if (Path_IsValidName(pszName))
        return TRUE;

    Msg_Show(hwndDlg, IDS_BADNAME, NULL, NULL, MB_OK | MB_ICONWARNING);
    SetFocus(GetDlgItem(hwndDlg, IDC_NAME));
    return FALSE;
}

static INT_PTR CALLBACK NameGroupDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    NAMEGROUPDATA *pData = (NAMEGROUPDATA *)GetWindowLongPtrW(hwndDlg, DWLP_USER);

    switch (uMsg)
    {
    case WM_INITDIALOG:
        SetWindowLongPtrW(hwndDlg, DWLP_USER, lParam);
        pData = (NAMEGROUPDATA *)lParam;
        SetWindowTextW(hwndDlg, Str_Load(pData->idsTitle));
        SendDlgItemMessageW(hwndDlg, IDC_NAME, EM_LIMITTEXT, pData->cchName - 1, 0);
        SetDlgItemTextW(hwndDlg, IDC_NAME, pData->pszName);
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDOK:
            if (ReadName(hwndDlg, pData->pszName, pData->cchName))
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

BOOL Dlg_NameGroup(HWND hwndOwner, UINT idsTitle, WCHAR *pszName, UINT cchName)
{
    NAMEGROUPDATA data;

    data.idsTitle = idsTitle;
    data.pszName = pszName;
    data.cchName = cchName;

    return DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_NAMEGROUP), hwndOwner,
        NameGroupDlgProc, (LPARAM)&data) == TRUE;
}

/* ---- New item ---- */

typedef struct NEWITEMDATA {
    WCHAR *pszName;
    UINT   cchName;
    WCHAR *pszCommand;
    UINT   cchCommand;
} NEWITEMDATA;

/* The file filter comes from the resources with '|' where it needs a zero. */
static void LoadFilter(WCHAR *pszFilter, UINT cchFilter)
{
    WCHAR *pch;

    Str_Copy(pszFilter, cchFilter - 1, Str_Load(IDS_BROWSEFILTER));
    pszFilter[lstrlenW(pszFilter) + 1] = L'\0';

    for (pch = pszFilter; *pch != L'\0'; pch++)
    {
        if (*pch == L'|')
            *pch = L'\0';
    }
}

/* Lets the user pick a program; an empty name box takes the file's name. */
static void BrowseForProgram(HWND hwndDlg)
{
    static WCHAR s_szFile[MAX_PATH];
    WCHAR szFilter[128];
    WCHAR szName[MAX_PATH];
    OPENFILENAMEW ofn;

    LoadFilter(szFilter, ARRAYSIZE(szFilter));
    s_szFile[0] = L'\0';

    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwndDlg;
    ofn.lpstrFilter = szFilter;
    ofn.lpstrFile = s_szFile;
    ofn.nMaxFile = ARRAYSIZE(s_szFile);
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NODEREFERENCELINKS;

    if (!GetOpenFileNameW(&ofn))
        return;

    Str_Copy(szName, ARRAYSIZE(szName), s_szFile);
    PathQuoteSpacesW(s_szFile);
    SetDlgItemTextW(hwndDlg, IDC_COMMAND, s_szFile);

    if (GetWindowTextLengthW(GetDlgItem(hwndDlg, IDC_NAME)) == 0)
    {
        PathStripPathW(szName);
        PathRemoveExtensionW(szName);
        SetDlgItemTextW(hwndDlg, IDC_NAME, szName);
    }
}

static INT_PTR CALLBACK NewItemDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    NEWITEMDATA *pData = (NEWITEMDATA *)GetWindowLongPtrW(hwndDlg, DWLP_USER);

    switch (uMsg)
    {
    case WM_INITDIALOG:
        SetWindowLongPtrW(hwndDlg, DWLP_USER, lParam);
        pData = (NEWITEMDATA *)lParam;
        SendDlgItemMessageW(hwndDlg, IDC_NAME, EM_LIMITTEXT, pData->cchName - 1, 0);
        SendDlgItemMessageW(hwndDlg, IDC_COMMAND, EM_LIMITTEXT, pData->cchCommand - 1, 0);
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDC_BROWSE:
            BrowseForProgram(hwndDlg);
            return TRUE;

        case IDOK:
            if (!ReadName(hwndDlg, pData->pszName, pData->cchName))
                return TRUE;

            GetDlgItemTextW(hwndDlg, IDC_COMMAND, pData->pszCommand, (int)pData->cchCommand);
            StrTrimW(pData->pszCommand, L" \t");
            if (pData->pszCommand[0] == L'\0')
            {
                Msg_Show(hwndDlg, IDS_NOCOMMAND, NULL, NULL, MB_OK | MB_ICONWARNING);
                SetFocus(GetDlgItem(hwndDlg, IDC_COMMAND));
                return TRUE;
            }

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

BOOL Dlg_NewItem(HWND hwndOwner, WCHAR *pszName, UINT cchName, WCHAR *pszCommand, UINT cchCommand)
{
    NEWITEMDATA data;

    data.pszName = pszName;
    data.cchName = cchName;
    data.pszCommand = pszCommand;
    data.cchCommand = cchCommand;

    return DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_NEWITEM), hwndOwner,
        NewItemDlgProc, (LPARAM)&data) == TRUE;
}

/* ---- Pick a group ---- */

/* One dialog serves two questions: where an item goes, and which group to go to. */
typedef struct PICKGROUPDATA {
    UINT           idsTitle;
    UINT           idsLabel;        /* 0 keeps the label of the template */
    const PMGROUP *pgExclude;       /* a group to leave out, or NULL */
    const PMGROUP *pgCurrent;       /* the list starts here; NULL starts at the top */
    BOOL           fShowState;      /* say how each group stands */
    PMGROUP       *pgPicked;
} PICKGROUPDATA;

/* The line of a group in the list: its name, and if asked how it stands. */
static void FormatGroupEntry(const PMGROUP *pg, const PICKGROUPDATA *pData, WCHAR *pszEntry, UINT cchEntry)
{
    UINT idsState;

    if (!pData->fShowState)
    {
        Str_Copy(pszEntry, cchEntry, pg->pszName);
        return;
    }

    if (pg == pData->pgCurrent)
        idsState = IDS_GROUPCURRENT;
    else if (GroupWnd_GetState(pg) == GS_MINIMIZED)
        idsState = IDS_GROUPMINIMIZED;
    else
        idsState = IDS_GROUPOPEN;

    /* The name comes first, so that typing a letter finds the group. */
    wnsprintfW(pszEntry, (int)cchEntry, Str_Load(idsState), pg->pszName);
}

/* Lists the groups anew, on pgSelect. */
static void FillGroupList(HWND hwndList, const PICKGROUPDATA *pData, const PMGROUP *pgSelect)
{
    PMGROUP **ppGroups = GroupOrder_Make();
    LRESULT iCurrent = 0;
    UINT i;

    SendMessageW(hwndList, LB_RESETCONTENT, 0, 0);

    for (i = 0; ppGroups != NULL && i < g_model.cGroups; i++)
    {
        PMGROUP *pg = ppGroups[i];
        WCHAR szEntry[MAX_PATH + 32];
        LRESULT iEntry;

        /* Only the list on F6 has the apps: nothing can be put there. */
        if (pg == pData->pgExclude || (pg->fApps && !pData->fShowState))
            continue;

        FormatGroupEntry(pg, pData, szEntry, ARRAYSIZE(szEntry));

        iEntry = SendMessageW(hwndList, LB_ADDSTRING, 0, (LPARAM)szEntry);
        if (iEntry < 0)
            continue;

        SendMessageW(hwndList, LB_SETITEMDATA, (WPARAM)iEntry, (LPARAM)pg);
        if (pg == pgSelect)
            iCurrent = iEntry;
    }

    Mem_Free(ppGroups);

    SendMessageW(hwndList, LB_SETCURSEL, (WPARAM)iCurrent, 0);
}

static PMGROUP *GetSelectedGroup(HWND hwndList)
{
    LRESULT iEntry = SendMessageW(hwndList, LB_GETCURSEL, 0, 0);

    return iEntry >= 0 ? (PMGROUP *)SendMessageW(hwndList, LB_GETITEMDATA, (WPARAM)iEntry, 0) : NULL;
}

/* Under the button, with a mark at the order there is. */
static void ShowSortMenu(HWND hwndDlg)
{
    HMENU hMenu = LoadMenuW(g_hInst, MAKEINTRESOURCEW(IDM_SORTMENU));
    RECT rc;

    if (hMenu == NULL)
        return;

    CheckMenuRadioItem(hMenu, IDM_SORT_NAME, IDM_SORT_VISITS,
        g_settings.nGroupOrder == GROUPS_BYVISITS ? IDM_SORT_VISITS : IDM_SORT_NAME, MF_BYCOMMAND);
    GetWindowRect(GetDlgItem(hwndDlg, IDC_SORT), &rc);
    TrackPopupMenu(GetSubMenu(hMenu, 0), TPM_LEFTALIGN, rc.left, rc.bottom, 0, hwndDlg, NULL);
    DestroyMenu(hMenu);
}

/* The keyboard goes to the list, still on the same group, so that the new order can be read. */
static void Sort(HWND hwndDlg, const PICKGROUPDATA *pData, int nOrder)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_GROUPS);

    g_settings.nGroupOrder = nOrder;
    FillGroupList(hwndList, pData, GetSelectedGroup(hwndList));
    SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndList, TRUE);

    if (!Settings_SaveOptions())
        Settings_TellNotSaved(hwndDlg);
}

static INT_PTR CALLBACK PickGroupDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    PICKGROUPDATA *pData = (PICKGROUPDATA *)GetWindowLongPtrW(hwndDlg, DWLP_USER);
    HWND hwndList = GetDlgItem(hwndDlg, IDC_GROUPS);

    switch (uMsg)
    {
    case WM_INITDIALOG:
        SetWindowLongPtrW(hwndDlg, DWLP_USER, lParam);
        pData = (PICKGROUPDATA *)lParam;
        SetWindowTextW(hwndDlg, Str_Load(pData->idsTitle));
        if (pData->idsLabel != 0)
            SetDlgItemTextW(hwndDlg, IDC_GROUPSLABEL, Str_Load(pData->idsLabel));
        if (!pData->fShowState)
        {
            EnableWindow(GetDlgItem(hwndDlg, IDC_SORT), FALSE);
            ShowWindow(GetDlgItem(hwndDlg, IDC_SORT), SW_HIDE);
        }
        FillGroupList(hwndList, pData, pData->pgCurrent);
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDC_GROUPS:
            if (HIWORD(wParam) != LBN_DBLCLK)
                break;
            /* A double click on a group is the same as OK. */
            /* fall through */

        case IDOK:
            pData->pgPicked = GetSelectedGroup(hwndList);
            if (pData->pgPicked != NULL)
                EndDialog(hwndDlg, TRUE);
            return TRUE;

        case IDC_SORT:
            ShowSortMenu(hwndDlg);
            return TRUE;

        case IDM_SORT_NAME:
            Sort(hwndDlg, pData, GROUPS_BYNAME);
            return TRUE;

        case IDM_SORT_VISITS:
            Sort(hwndDlg, pData, GROUPS_BYVISITS);
            return TRUE;

        case IDCANCEL:
            EndDialog(hwndDlg, FALSE);
            return TRUE;
        }
        break;
    }

    return FALSE;
}

static PMGROUP *ShowPickGroup(HWND hwndOwner, PICKGROUPDATA *pData)
{
    pData->pgPicked = NULL;

    if (DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_PICKGROUP), hwndOwner,
        PickGroupDlgProc, (LPARAM)pData) != TRUE)
        return NULL;

    return pData->pgPicked;
}

PMGROUP *Dlg_PickGroup(HWND hwndOwner, UINT idsTitle, const PMGROUP *pgExclude)
{
    PICKGROUPDATA data;

    data.idsTitle = idsTitle;
    data.idsLabel = 0;
    data.pgExclude = pgExclude;
    data.pgCurrent = NULL;
    data.fShowState = FALSE;

    return ShowPickGroup(hwndOwner, &data);
}

PMGROUP *Dlg_ChooseGroup(HWND hwndOwner, const PMGROUP *pgCurrent)
{
    PICKGROUPDATA data;

    data.idsTitle = IDS_GROUPSTITLE;
    data.idsLabel = IDS_GROUPSLABEL;
    data.pgExclude = NULL;
    data.pgCurrent = pgCurrent;
    data.fShowState = TRUE;

    return ShowPickGroup(hwndOwner, &data);
}
