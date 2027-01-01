/*
 * IMPORTDLG.C
 *   The dialog of "Import Program Groups".
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "importdlg.h"
#include "a11y.h"
#include "dialogs.h"
#include "groupin.h"
#include "groupreg.h"
#include "groupsource.h"
#include "sysint.h"
#include "util.h"
#include "workspace.h"
#include "workspaces.h"

#define FILES_CCH       0x8000
#define NAME_CCH        (MAX_PATH / 2)

/* A group that can be imported, and what the user wants of it. */
typedef struct WANTED {
    GROUPREC *pg;
    BOOL      fShared;
    BOOL      fTake;
    BOOL     *pfItems;
    int      *pnStates;
    WCHAR     szName[NAME_CCH];
} WANTED;

static GROUPSOURCE s_source;
static WANTED *s_pWanted;
static UINT s_cWanted;
static UINT s_iLetters;             /* of c_auCodePages: what the names are read with */
static BOOL s_fFilling;             /* the check marks are ours now, not the user's */
static WCHAR s_szFirst[NAME_CCH];   /* the first group that was made */

static const UINT c_auCodePages[] = { 1252, 1250, 1251, 1253, 1254, 1257 };

/* ---- What there is to take ---- */

static void FreeWanted(void)
{
    UINT i;

    for (i = 0; i < s_cWanted; i++)
    {
        Mem_Free(s_pWanted[i].pfItems);
        Mem_Free(s_pWanted[i].pnStates);
    }
    Mem_Free(s_pWanted);
    s_pWanted = NULL;
    s_cWanted = 0;
}

/*
 * Those that would start are wanted, unless the user says otherwise. Looked
 * at again, only those that have become ready are new: what the user has
 * checked, or not, stays as it is.
 */
static void LookAt(WANTED *pw, BOOL fAgain)
{
    UINT i;

    for (i = 0; i < pw->pg->cItems; i++)
    {
        BOOL fWasReady = fAgain && pw->pnStates[i] == ITEM_READY;

        pw->pnStates[i] = GroupIn_StateOf(&pw->pg->pItems[i]);
        if (pw->pnStates[i] == ITEM_READY && !fWasReady)
            pw->pfItems[i] = pw->fTake = TRUE;
    }
}

/* Two with the same title in one go get different names. */
static void GiveName(UINT iWanted)
{
    WCHAR szTitle[NAME_CCH];
    WANTED *pw = &s_pWanted[iWanted];
    UINT i, n = 2;

    Str_Copy(szTitle, ARRAYSIZE(szTitle), pw->pg->pszTitle);
    GroupIn_GetName(szTitle, pw->szName, ARRAYSIZE(pw->szName));
    for (i = 0; i < iWanted; i++)
    {
        if (lstrcmpiW(s_pWanted[i].szName, pw->szName) != 0)
            continue;
        wnsprintfW(szTitle, ARRAYSIZE(szTitle), L"%.100s (%u)", pw->pg->pszTitle, n++);
        GroupIn_GetName(szTitle, pw->szName, ARRAYSIZE(pw->szName));
        i = (UINT)-1;
    }
}

static BOOL ReadSource(UINT uCodePage)
{
    UINT c = GroupSource_Read(&s_source, uCodePage), i;

    FreeWanted();
    if (c == 0)
        return FALSE;
    s_pWanted = Mem_Alloc(c * sizeof(*s_pWanted));
    for (i = 0; s_pWanted != NULL && i < s_source.cFound; i++)
    {
        GROUPREC *pg = s_source.pFound[i].pg;
        WANTED *pw = &s_pWanted[s_cWanted];

        if (pg == NULL || !GroupIn_Complete(pg))
            continue;
        GroupIn_CheckKeys(pg);
        pw->pg = pg;
        pw->fShared = s_source.pFound[i].fShared;
        pw->pfItems = Mem_Alloc((pg->cItems + 1) * sizeof(BOOL));
        pw->pnStates = Mem_Alloc((pg->cItems + 1) * sizeof(int));
        s_cWanted++;
        if (pw->pfItems == NULL || pw->pnStates == NULL)
            return FALSE;
        GiveName(s_cWanted - 1);
        LookAt(pw, FALSE);
    }
    return s_cWanted > 0;
}

/* ---- The two lists ---- */

static void InitList(HWND hwndList, int cxFirst, int cxSecond)
{
    int acx[3];
    LVCOLUMNW lvc;
    RECT rc;
    int i, cx;

    ListView_SetExtendedListViewStyle(hwndList, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT);
    GetClientRect(hwndList, &rc);
    cx = rc.right - GetSystemMetrics(SM_CXVSCROLL);
    acx[0] = cx * cxFirst / 100;
    acx[1] = cx * cxSecond / 100;
    acx[2] = cx - acx[0] - acx[1];
    for (i = 0; i < 3; i++)
    {
        lvc.mask = LVCF_WIDTH | LVCF_SUBITEM;
        lvc.iSubItem = i;
        lvc.cx = acx[i];
        SendMessageW(hwndList, LVM_INSERTCOLUMNW, i, (LPARAM)&lvc);
    }
}

static void SetCell(HWND hwndList, int iLine, int iColumn, const WCHAR *psz)
{
    LVITEMW lvi;

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.iSubItem = iColumn;
    lvi.pszText = (WCHAR *)psz;
    SendMessageW(hwndList, LVM_SETITEMTEXTW, iLine, (LPARAM)&lvi);
}

static void AddLine(HWND hwndList, int iLine, const WCHAR *psz1, const WCHAR *psz2, const WCHAR *psz3, BOOL fCheck)
{
    LVITEMW lvi;

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_TEXT;
    lvi.iItem = iLine;
    lvi.pszText = (WCHAR *)psz1;
    SendMessageW(hwndList, LVM_INSERTITEMW, 0, (LPARAM)&lvi);
    SetCell(hwndList, iLine, 1, psz2);
    SetCell(hwndList, iLine, 2, psz3);
    ListView_SetCheckState(hwndList, iLine, fCheck);
}

/* "12 items, 10 of them ready", what could not be read, and whose it was. */
static void SayItems(const WANTED *pw, WCHAR *pszOut, UINT cch)
{
    WCHAR sz[64];
    UINT i, cReady = 0;

    for (i = 0; i < pw->pg->cItems; i++)
        cReady += pw->pnStates[i] == ITEM_READY;
    if (pw->pg->cItems == 0)
        Str_Copy(pszOut, cch, Str_Load(IDS_IMPORT_EMPTY));
    else if (pw->pg->cItems == 1)
        Str_Copy(pszOut, cch, Str_Load(cReady ? IDS_IMPORT_ONEREADY : IDS_IMPORT_ONE));
    else
        wnsprintfW(pszOut, cch, Str_Load(IDS_IMPORT_ITEMS), pw->pg->cItems, cReady);
    if (pw->pg->cBad > 0)
    {
        wnsprintfW(sz, ARRAYSIZE(sz), Str_Load(IDS_IMPORT_BAD), pw->pg->cBad);
        Str_Cat(pszOut, cch, sz);
    }
    if (pw->fShared)
        Str_Cat(pszOut, cch, Str_Load(IDS_IMPORT_SHARED));
}

static void SayName(const WANTED *pw, WCHAR *pszOut, UINT cch)
{
    /* Only if it is not what anybody would expect. */
    if (lstrcmpW(pw->szName, pw->pg->pszTitle) == 0)
        pszOut[0] = L'\0';
    else
        wnsprintfW(pszOut, cch, Str_Load(IDS_IMPORT_AS), pw->szName);
}

static int ChosenIn(HWND hwndList)
{
    return ListView_GetNextItem(hwndList, -1, LVNI_SELECTED);
}

static WANTED *Chosen(HWND hwndDlg)
{
    int i = ChosenIn(GetDlgItem(hwndDlg, IDC_IMPORT_GROUPS));

    return i >= 0 && (UINT)i < s_cWanted ? &s_pWanted[i] : NULL;
}

static void FillItems(HWND hwndDlg, int iSelect)
{
    static const UINT c_auStates[] = { IDS_IMPORT_READY, IDS_IMPORT_MISSING, IDS_IMPORT_BARE, IDS_IMPORT_FOUND,
        IDS_IMPORT_REMOTE };
    HWND hwndList = GetDlgItem(hwndDlg, IDC_IMPORT_ITEMS);
    const WANTED *pw = Chosen(hwndDlg);
    WCHAR szState[MAX_PATH + 128], szFound[MAX_PATH];
    UINT i;

    s_fFilling = TRUE;
    SendMessageW(hwndList, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(hwndList);
    for (i = 0; pw != NULL && i < pw->pg->cItems; i++)
    {
        const GROUPITEM *pi = &pw->pg->pItems[i];

        Str_Copy(szState, ARRAYSIZE(szState), Str_Load(c_auStates[pw->pnStates[i]]));
        if (pw->pnStates[i] == ITEM_FOUND && GroupIn_FindBare(pi, szFound))
            Str_Cat(szState, ARRAYSIZE(szState), szFound);
        if (pi->wKey != 0 || pi->fKeyTaken)
            Str_Cat(szState, ARRAYSIZE(szState), Str_Load(pi->fKeyTaken ? IDS_IMPORT_KEYTAKEN : IDS_IMPORT_KEY));
        AddLine(hwndList, (int)i, pi->pszLabel, szState, pi->pszCommand, pw->pfItems[i]);
    }
    if (i == 0)
        AddLine(hwndList, 0, Str_Load(IDS_IMPORT_NOITEMS), L"", L"", FALSE);
    SendMessageW(hwndList, WM_SETREDRAW, TRUE, 0);
    A11y_SelectListItem(hwndList, min(iSelect, ListView_GetItemCount(hwndList) - 1));
    s_fFilling = FALSE;
}

static void FillGroups(HWND hwndDlg, int iSelect)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_IMPORT_GROUPS);
    WCHAR szItems[128], szName[NAME_CCH + 32];
    UINT i;

    s_fFilling = TRUE;
    ListView_DeleteAllItems(hwndList);
    for (i = 0; i < s_cWanted; i++)
    {
        SayItems(&s_pWanted[i], szItems, ARRAYSIZE(szItems));
        SayName(&s_pWanted[i], szName, ARRAYSIZE(szName));
        AddLine(hwndList, (int)i, s_pWanted[i].pg->pszTitle, szItems, szName, s_pWanted[i].fTake);
    }
    A11y_SelectListItem(hwndList, min(iSelect, (int)s_cWanted - 1));
    s_fFilling = FALSE;
    FillItems(hwndDlg, 0);
}

/* ---- What the user does ---- */

/*
 * Who checks a group wants something in it: if nothing is, that is all of
 * it, and what is on another computer only if there is nothing else. What
 * cannot become a shortcut is left out.
 */
static void TakeSomething(WANTED *pw)
{
    BOOL fAny = FALSE;
    UINT i;

    for (i = 0; i < pw->pg->cItems; i++)
        if (pw->pfItems[i])
            return;
    for (i = 0; i < pw->pg->cItems; i++)
        fAny |= pw->pfItems[i] = pw->pnStates[i] != ITEM_REMOTE && pw->pnStates[i] != ITEM_BARE;
    for (i = 0; !fAny && i < pw->pg->cItems; i++)
        pw->pfItems[i] = pw->pnStates[i] != ITEM_BARE;
}

static void SayStatus(HWND hwndDlg, const WCHAR *psz)
{
    SetDlgItemTextW(hwndDlg, IDC_IMPORT_STATUS, psz);
    A11y_AnnounceStatus(GetDlgItem(hwndDlg, IDC_IMPORT_STATUS));
}

static void OnCheck(HWND hwndDlg, const NMLISTVIEW *pnm)
{
    HWND hwndGroups = GetDlgItem(hwndDlg, IDC_IMPORT_GROUPS);
    BOOL fCheck = ListView_GetCheckState(pnm->hdr.hwndFrom, pnm->iItem) != 0;
    WANTED *pw = Chosen(hwndDlg);

    if (pnm->hdr.idFrom == IDC_IMPORT_GROUPS)
    {
        if ((UINT)pnm->iItem >= s_cWanted)
            return;
        s_pWanted[pnm->iItem].fTake = fCheck;
        if (fCheck)
            TakeSomething(&s_pWanted[pnm->iItem]);
        if (pnm->iItem == ChosenIn(hwndGroups))
            FillItems(hwndDlg, 0);
        return;
    }

    if (pw == NULL || (UINT)pnm->iItem >= pw->pg->cItems)
        return;
    pw->pfItems[pnm->iItem] = fCheck;

    /* Who wants an item wants the group. */
    if (fCheck && !pw->fTake)
    {
        pw->fTake = TRUE;
        s_fFilling = TRUE;
        ListView_SetCheckState(hwndGroups, ChosenIn(hwndGroups), TRUE);
        s_fFilling = FALSE;
    }
}

/* All of this group, also what would not start: the program may come yet. */
static void TakeAll(HWND hwndDlg)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_IMPORT_ITEMS);
    const WANTED *pw = Chosen(hwndDlg);
    UINT i;

    for (i = 0; pw != NULL && i < pw->pg->cItems; i++)
        if (pw->pnStates[i] != ITEM_BARE)
            ListView_SetCheckState(hwndList, (int)i, TRUE);
    SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndList, TRUE);
}

static void Replace(HWND hwndDlg)
{
    HWND hwndGroups = GetDlgItem(hwndDlg, IDC_IMPORT_GROUPS);
    WCHAR szFrom[MAX_PATH], szTo[MAX_PATH], sz[128];
    int iGroup = ChosenIn(hwndGroups);
    UINT i, c = 0;

    GetDlgItemTextW(hwndDlg, IDC_IMPORT_FROM, szFrom, ARRAYSIZE(szFrom));
    GetDlgItemTextW(hwndDlg, IDC_IMPORT_TO, szTo, ARRAYSIZE(szTo));
    for (i = 0; i < s_cWanted; i++)
    {
        UINT cHere = GroupIn_ReplaceFolder(s_pWanted[i].pg, szFrom, szTo);

        if (cHere > 0)
            LookAt(&s_pWanted[i], TRUE);
        c += cHere;
    }
    if (c > 0)
        FillGroups(hwndDlg, max(iGroup, 0));
    wnsprintfW(sz, ARRAYSIZE(sz), Str_Load(c == 1 ? IDS_IMPORT_CHANGEDONE : IDS_IMPORT_CHANGED), c);
    SayStatus(hwndDlg, sz);
}

/* The other letters are in all of them, and so are the names. */
static void TakeCodePage(HWND hwndDlg)
{
    int i = (int)SendDlgItemMessageW(hwndDlg, IDC_IMPORT_LETTERS, CB_GETCURSEL, 0, 0);

    if (i < 0 || i >= (int)ARRAYSIZE(c_auCodePages))
        return;

    /* An old Windows may not have these letters installed: then it stays with those from before. */
    if (ReadSource(c_auCodePages[i]))
        s_iLetters = (UINT)i;
    else
    {
        SendDlgItemMessageW(hwndDlg, IDC_IMPORT_LETTERS, CB_SETCURSEL, s_iLetters, 0);
        ReadSource(c_auCodePages[s_iLetters]);
    }
    FillGroups(hwndDlg, 0);
}

/* TRUE if a group was made. */
static BOOL Import(HWND hwndDlg)
{
    WCHAR szFailed[NAME_CCH] = L"";
    UINT i, cMade = 0, cFailed;

    s_szFirst[0] = L'\0';
    for (i = 0; i < s_cWanted; i++)
    {
        WANTED *pw = &s_pWanted[i];

        if (!pw->fTake)
            continue;
        if (!GroupIn_Make(pw->pg, pw->pfItems, pw->szName, &cFailed))
            Str_Copy(szFailed, ARRAYSIZE(szFailed), pw->szName);
        else
        {
            if (cMade++ == 0)
                Str_Copy(s_szFirst, ARRAYSIZE(s_szFirst), pw->szName);
            if (cFailed > 0)
                Str_Copy(szFailed, ARRAYSIZE(szFailed), pw->szName);
            Workspaces_PutIn(pw->szName);
            pw->fTake = FALSE;          /* not again, if the dialog stays open */
        }
    }

    if (szFailed[0] != L'\0')
        Msg_Show(hwndDlg, IDS_IMPORT_FAILED, szFailed, NULL, MB_OK | MB_ICONEXCLAMATION);
    else if (cMade == 0)
        Msg_Show(hwndDlg, IDS_IMPORT_NONE, NULL, NULL, MB_OK | MB_ICONINFORMATION);
    return cMade > 0;
}

static void OnInit(HWND hwndDlg)
{
    HWND hwndLetters = GetDlgItem(hwndDlg, IDC_IMPORT_LETTERS);
    BOOL fLetters = GroupSource_HasCodePage(&s_source);
    UINT i;

    s_iLetters = 0;
    InitList(GetDlgItem(hwndDlg, IDC_IMPORT_GROUPS), 32, 26);
    InitList(GetDlgItem(hwndDlg, IDC_IMPORT_ITEMS), 32, 24);
    for (i = 0; i < ARRAYSIZE(c_auCodePages); i++)
    {
        SendMessageW(hwndLetters, CB_ADDSTRING, 0, (LPARAM)Str_Load(IDS_IMPORT_LETTERS + i));
        if (i == 0 || c_auCodePages[i] == GetACP())
            SendMessageW(hwndLetters, CB_SETCURSEL, i, 0);
    }
    EnableWindow(hwndLetters, fLetters);
    EnableWindow(GetDlgItem(hwndDlg, IDC_IMPORT_LETTERSLABEL), fLetters);
    TakeCodePage(hwndDlg);
}

static INT_PTR CALLBACK ImportDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    const NMLISTVIEW *pnm = (const NMLISTVIEW *)lParam;

    switch (uMsg)
    {
    case WM_INITDIALOG:
        OnInit(hwndDlg);
        return TRUE;

    case WM_NOTIFY:
        if (s_fFilling || pnm->hdr.code != LVN_ITEMCHANGED ||
            (pnm->hdr.idFrom != IDC_IMPORT_GROUPS && pnm->hdr.idFrom != IDC_IMPORT_ITEMS))
            break;
        if ((pnm->uNewState ^ pnm->uOldState) & LVIS_STATEIMAGEMASK)
            OnCheck(hwndDlg, pnm);
        if (pnm->hdr.idFrom == IDC_IMPORT_GROUPS && (pnm->uNewState & LVIS_SELECTED) && !(pnm->uOldState & LVIS_SELECTED))
            FillItems(hwndDlg, 0);
        break;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDC_IMPORT_ALL:
            TakeAll(hwndDlg);
            return TRUE;

        case IDC_IMPORT_REPLACE:
            Replace(hwndDlg);
            return TRUE;

        case IDC_IMPORT_LETTERS:
            if (HIWORD(wParam) == CBN_SELCHANGE)
                TakeCodePage(hwndDlg);
            return TRUE;

        case IDOK:
            if (Import(hwndDlg))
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

/* ---- From the menu ---- */

/* One path, or a folder and then the names in it. */
static BOOL AddChosen(const WCHAR *pszFiles)
{
    const WCHAR *psz = pszFiles + lstrlenW(pszFiles) + 1;
    WCHAR szFile[MAX_PATH];
    BOOL fDone = TRUE;

    if (*psz == L'\0')
        return GroupSource_Add(&s_source, pszFiles);
    for (; fDone && *psz != L'\0'; psz += lstrlenW(psz) + 1)
        if (Path_Join(szFile, ARRAYSIZE(szFile), pszFiles, psz))
            fDone = GroupSource_Add(&s_source, szFile);
    return fDone;
}

/* The ones that were named but could not be read: they are told, and not left out in silence. */
static void SayUnread(HWND hwndOwner)
{
    WCHAR szNames[512] = L"";
    UINT i, c = 0;

    for (i = 0; i < s_source.cFound; i++)
    {
        if (s_source.pFound[i].pg != NULL)
            continue;
        if (c++ > 0)
            Str_Cat(szNames, ARRAYSIZE(szNames), L", ");
        Str_Cat(szNames, ARRAYSIZE(szNames), PathFindFileNameW(s_source.pFound[i].szFile));
    }
    if (c > 0)
        Msg_Show(hwndOwner, IDS_IMPORT_UNREAD, szNames, NULL, MB_OK | MB_ICONINFORMATION);
}

static INT_PTR CALLBACK FromDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;
    if (uMsg == WM_INITDIALOG)
    {
        CheckRadioButton(hwndDlg, IDC_IMPORT_FROMFILES, IDC_IMPORT_FROMREG, IDC_IMPORT_FROMFILES);
        return TRUE;
    }
    if (uMsg != WM_COMMAND || (LOWORD(wParam) != IDOK && LOWORD(wParam) != IDCANCEL))
        return FALSE;
    EndDialog(hwndDlg, LOWORD(wParam) == IDCANCEL ? 0 :
        IsDlgButtonChecked(hwndDlg, IDC_IMPORT_FROMREG) ? IDC_IMPORT_FROMREG : IDC_IMPORT_FROMFILES);
    return TRUE;
}

/* Fills the source with what the user chooses. FALSE if they have given up, or there is nothing. */
static BOOL AskFrom(HWND hwndOwner)
{
    WCHAR *pszFiles;
    BOOL fAny = FALSE;
    INT_PTR nFrom = DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_IMPORTFROM), hwndOwner, FromDlgProc, 0);

    if (nFrom == IDC_IMPORT_FROMREG)
    {
        fAny = GroupReg_AddGroups(&s_source) && s_source.cFound > 0;
        if (!fAny)
            Msg_Show(hwndOwner, IDS_IMPORT_NOREG, NULL, NULL, MB_OK | MB_ICONINFORMATION);
    }
    else if (nFrom == IDC_IMPORT_FROMFILES)
    {
        pszFiles = Mem_Alloc(FILES_CCH * sizeof(WCHAR));
        fAny = pszFiles != NULL && g_sysint.PickGroupFiles(hwndOwner, pszFiles, FILES_CCH) && AddChosen(pszFiles);
        Mem_Free(pszFiles);
    }
    return fAny;
}

void ImportDlg_Show(HWND hwndOwner)
{
    static BOOL s_fOpen;
    BOOL fMade = FALSE;

    if (s_fOpen)
        return;
    s_fOpen = TRUE;

    if (AskFrom(hwndOwner))
    {
        if (!ReadSource(c_auCodePages[0]))
            Msg_Show(hwndOwner, IDS_IMPORT_NOGROUP, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        else
        {
            SayUnread(hwndOwner);
            fMade = DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_IMPORT), hwndOwner, ImportDlgProc, 0) == TRUE;
        }
    }
    FreeWanted();
    GroupSource_Free(&s_source);
    s_fOpen = FALSE;

    if (fMade)
        Workspace_Reload(s_szFirst, TRUE);
}
