/*
 * DIALOGS.C
 *   The small dialogs that ask the user for something.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "dialogs.h"
#include "a11y.h"
#include "group.h"
#include "groupops.h"
#include "grouporder.h"
#include "icons.h"
#include "settings.h"
#include "util.h"
#include "workspace.h"

/* ---- The name of a group or an item ---- */

typedef struct ASKNAMEDATA {
    UINT   idsTitle;
    UINT   idsLabel;        /* 0 keeps the label of the template */
    WCHAR *pszName;
    UINT   cchName;
} ASKNAMEDATA;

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

static INT_PTR CALLBACK AskNameDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    ASKNAMEDATA *pData = (ASKNAMEDATA *)GetWindowLongPtrW(hwndDlg, DWLP_USER);

    switch (uMsg)
    {
    case WM_INITDIALOG:
        SetWindowLongPtrW(hwndDlg, DWLP_USER, lParam);
        pData = (ASKNAMEDATA *)lParam;
        SetWindowTextW(hwndDlg, Str_Load(pData->idsTitle));
        if (pData->idsLabel != 0)
            SetDlgItemTextW(hwndDlg, IDC_NAMELABEL, Str_Load(pData->idsLabel));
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

BOOL Dlg_AskName(HWND hwndOwner, UINT idsTitle, UINT idsLabel, WCHAR *pszName, UINT cchName)
{
    ASKNAMEDATA data;

    data.idsTitle = idsTitle;
    data.idsLabel = idsLabel;
    data.pszName = pszName;
    data.cchName = cchName;

    return DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_ASKNAME), hwndOwner,
        AskNameDlgProc, (LPARAM)&data) == TRUE;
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
    KEPTORDER *pkoSaved;    /* the order that is written down */
    BOOL    fNewOrder;      /* another one is shown */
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

/* Lists the groups anew, on pgSelect, or without it on the line iElse or the last one. */
static void FillGroupList(HWND hwndList, const PICKGROUPDATA *pData, const PMGROUP *pgSelect, LRESULT iElse)
{
    PMGROUP **ppGroups = GroupOrder_Make();
    LRESULT iCurrent = -1;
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

    if (iCurrent < 0)
        iCurrent = min(iElse, SendMessageW(hwndList, LB_GETCOUNT, 0, 0) - 1);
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

    CheckMenuRadioItem(hMenu, IDM_SORT_NAME, IDM_SORT_OWN, IDM_SORT_NAME + (UINT)g_settings.nGroupOrder, MF_BYCOMMAND);
    GetWindowRect(GetDlgItem(hwndDlg, IDC_SORT), &rc);
    TrackPopupMenu(GetSubMenu(hMenu, 0), TPM_LEFTALIGN, rc.left, rc.bottom, 0, hwndDlg, NULL);
    DestroyMenu(hMenu);
}

/*
 * The new order is to be seen in the list, but the user has not said yet
 * that it is to stay: OK and Apply write it down, Cancel puts it back.
 */
static void SetNewOrder(HWND hwndDlg, PICKGROUPDATA *pData, BOOL fNew)
{
    pData->fNewOrder = fNew;
    EnableWindow(GetDlgItem(hwndDlg, IDC_APPLY), fNew);
}

static void KeepNewOrder(HWND hwndDlg, PICKGROUPDATA *pData)
{
    if (!pData->fNewOrder)
        return;

    if (!GroupOrder_Save())
        Settings_TellNotSaved(hwndDlg);
    Mem_Free(pData->pkoSaved);
    pData->pkoSaved = GroupOrder_Keep();
    Icons_Update();

    /* The button must not take the keyboard with it when it is greyed. */
    SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(hwndDlg, IDC_GROUPS), TRUE);
    SetNewOrder(hwndDlg, pData, FALSE);
}

/* The keyboard goes to the list, still on the same group, so that the new order can be read. */
static void Sort(HWND hwndDlg, PICKGROUPDATA *pData, int nOrder)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_GROUPS);

    if (nOrder != g_settings.nGroupOrder)
        SetNewOrder(hwndDlg, pData, TRUE);
    g_settings.nGroupOrder = nOrder;
    FillGroupList(hwndList, pData, GetSelectedGroup(hwndList), 0);
    SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndList, TRUE);
}

/* Where the chosen group is now, to see and to hear: a list tells no more than the name. */
static void TellPlace(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_GROUPS);
    UINT iEntry = (UINT)SendMessageW(hwndList, LB_GETCURSEL, 0, 0);
    UINT cEntries = (UINT)SendMessageW(hwndList, LB_GETCOUNT, 0, 0);
    WCHAR szPlace[MAX_PATH + 64];

    if (iEntry == 0)
        wnsprintfW(szPlace, ARRAYSIZE(szPlace), Str_Load(IDS_PLACEFIRST), cEntries);
    else
        wnsprintfW(szPlace, ARRAYSIZE(szPlace), Str_Load(IDS_PLACE), iEntry + 1, cEntries,
            ((const PMGROUP *)SendMessageW(hwndList, LB_GETITEMDATA, iEntry - 1, 0))->pszName);

    SetDlgItemTextW(hwndDlg, IDC_PLACE, szPlace);
    A11y_AnnounceStatus(GetDlgItem(hwndDlg, IDC_PLACE));
}

/* The chosen group changes places with the one beside it, and stays chosen. */
static void MoveGroup(HWND hwndDlg, PICKGROUPDATA *pData, BOOL fUp)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_GROUPS);
    LRESULT iEntry = SendMessageW(hwndList, LB_GETCURSEL, 0, 0);
    LRESULT iTo = fUp ? iEntry - 1 : iEntry + 1;
    PMGROUP *pg = GetSelectedGroup(hwndList);

    if (pg != NULL && GroupOrder_Move(pg, fUp))
    {
        WCHAR szEntry[MAX_PATH + 32];
        PMGROUP *pgOther = (PMGROUP *)SendMessageW(hwndList, LB_GETITEMDATA, (WPARAM)iTo, 0);

        FormatGroupEntry(pgOther, pData, szEntry, ARRAYSIZE(szEntry));
        SendMessageW(hwndList, LB_DELETESTRING, (WPARAM)iTo, 0);
        SendMessageW(hwndList, LB_INSERTSTRING, (WPARAM)iEntry, (LPARAM)szEntry);
        SendMessageW(hwndList, LB_SETITEMDATA, (WPARAM)iEntry, (LPARAM)pgOther);
        SendMessageW(hwndList, LB_SETCURSEL, (WPARAM)iTo, 0);
        SetNewOrder(hwndDlg, pData, TRUE);
    }

    SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndList, TRUE);
    if (pg != NULL)
        TellPlace(hwndDlg);
}

/*
 * Another name for the chosen group, or none of it left. The groups are read
 * again then, so the list is made anew, and the user goes on in it: on the
 * same group, or on the one that has come in its place. This is done to
 * folders, so it is done at once; a new order nobody has said OK to is put
 * aside for it, and goes on after it.
 */
static void ChangeGroup(HWND hwndDlg, PICKGROUPDATA *pData, UINT idCommand)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_GROUPS);
    LRESULT iEntry = SendMessageW(hwndList, LB_GETCURSEL, 0, 0);
    PMGROUP *pg = GetSelectedGroup(hwndList);
    PMGROUP **ppBefore = g_model.ppGroups;
    KEPTORDER *pkoNew = NULL;
    WCHAR szRel[MAX_PATH];

    if (pg == NULL)
        return;

    Str_Copy(szRel, ARRAYSIZE(szRel), pg->pszRel);
    if (pData->fNewOrder && pData->pkoSaved != NULL)
    {
        pkoNew = GroupOrder_Keep();
        GroupOrder_PutBack(pData->pkoSaved, NULL, NULL);
    }

    if (idCommand == IDC_RENAME)
    {
        pg = Groups_Rename(hwndDlg, pg);
    }
    else
    {
        Groups_Delete(hwndDlg, pg, idCommand == IDM_FILE_DESTROY);
        pg = NULL;
    }

    if (g_model.ppGroups != ppBefore)
    {
        Mem_Free(pData->pkoSaved);
        pData->pkoSaved = GroupOrder_Keep();
    }
    if (pkoNew != NULL)
        GroupOrder_PutBack(pkoNew, szRel, pg != NULL ? pg->pszRel : NULL);
    else
        SetNewOrder(hwndDlg, pData, FALSE);
    Mem_Free(pkoNew);

    /* If the user gave up, the list is as it was, and is not read out once more. */
    if (g_model.ppGroups != ppBefore)
    {
        if (pg == NULL)
            pg = Model_FindGroup(&g_model, szRel);

        pData->pgCurrent = Workspace_GetActive();
        FillGroupList(hwndList, pData, pg, iEntry);
    }

    SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndList, TRUE);
}

/* The keys that change a group where the workspace has them too. TRUE if it was one. */
static BOOL OnListKey(HWND hwndDlg, UINT vkKey)
{
    UINT idCommand;

    if (GetKeyState(VK_CONTROL) < 0)
    {
        if (vkKey != VK_UP && vkKey != VK_DOWN)
            return FALSE;
        idCommand = vkKey == VK_UP ? IDC_MOVEUP : IDC_MOVEDOWN;
    }
    else if (vkKey == VK_F2)
        idCommand = IDC_RENAME;
    else if (vkKey == VK_DELETE)
        idCommand = GetKeyState(VK_SHIFT) < 0 ? IDM_FILE_DESTROY : IDC_DELETE;
    else
        return FALSE;

    /* Later: the list is still busy with the key. */
    PostMessageW(hwndDlg, WM_COMMAND, idCommand, 0);
    return TRUE;
}

/* The buttons that are about the groups themselves have no place where an item is moved. */
static void HideGroupButtons(HWND hwndDlg)
{
    static const int c_aidButtons[] = { IDC_MOVEUP, IDC_MOVEDOWN, IDC_SORT, IDC_RENAME, IDC_DELETE, IDC_APPLY };
    static const int c_aidLast[] = { IDOK, IDCANCEL };
    HWND hwndList = GetDlgItem(hwndDlg, IDC_GROUPS);
    RECT rc, rcRow = { 0, 0, 54, 32 };
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aidButtons); i++)
    {
        EnableWindow(GetDlgItem(hwndDlg, c_aidButtons[i]), FALSE);
        ShowWindow(GetDlgItem(hwndDlg, c_aidButtons[i]), SW_HIDE);
    }

    /* The list has the room of their row, and OK and Cancel that of Apply. */
    MapDialogRect(hwndDlg, &rcRow);
    for (i = 0; i < ARRAYSIZE(c_aidLast); i++)
    {
        GetWindowRect(GetDlgItem(hwndDlg, c_aidLast[i]), &rc);
        MapWindowPoints(NULL, hwndDlg, (POINT *)&rc, 2);
        SetWindowPos(GetDlgItem(hwndDlg, c_aidLast[i]), NULL, rc.left + rcRow.right, rc.top, 0, 0,
            SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    GetWindowRect(hwndList, &rc);
    SetWindowPos(hwndList, NULL, 0, 0, rc.right - rc.left, rc.bottom - rc.top + rcRow.bottom,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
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
            HideGroupButtons(hwndDlg);
        FillGroupList(hwndList, pData, pData->pgCurrent, 0);
        return TRUE;

    case WM_VKEYTOITEM:
        /* What this returns goes to the list: -2 for a key it need not see, -1 for one that is its own. */
        return pData->fShowState && OnListKey(hwndDlg, LOWORD(wParam)) ? -2 : -1;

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
            {
                KeepNewOrder(hwndDlg, pData);
                EndDialog(hwndDlg, TRUE);
            }
            return TRUE;

        case IDC_APPLY:
            KeepNewOrder(hwndDlg, pData);
            return TRUE;

        case IDC_SORT:
            ShowSortMenu(hwndDlg);
            return TRUE;

        case IDC_MOVEUP:
        case IDC_MOVEDOWN:
            MoveGroup(hwndDlg, pData, LOWORD(wParam) == IDC_MOVEUP);
            return TRUE;

        case IDC_RENAME:
        case IDC_DELETE:
        case IDM_FILE_DESTROY:
            ChangeGroup(hwndDlg, pData, LOWORD(wParam));
            return TRUE;

        case IDM_SORT_NAME:
            Sort(hwndDlg, pData, GROUPS_BYNAME);
            return TRUE;

        case IDM_SORT_VISITS:
            Sort(hwndDlg, pData, GROUPS_BYVISITS);
            return TRUE;

        case IDM_SORT_OWN:
            Sort(hwndDlg, pData, GROUPS_BYHAND);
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
    INT_PTR nResult;

    pData->pgPicked = NULL;
    pData->fNewOrder = FALSE;
    pData->pkoSaved = pData->fShowState ? GroupOrder_Keep() : NULL;

    nResult = DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_PICKGROUP), hwndOwner,
        PickGroupDlgProc, (LPARAM)pData);

    if (pData->fNewOrder && pData->pkoSaved != NULL)
        GroupOrder_PutBack(pData->pkoSaved, NULL, NULL);
    Mem_Free(pData->pkoSaved);

    return nResult == TRUE ? pData->pgPicked : NULL;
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
