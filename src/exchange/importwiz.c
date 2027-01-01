/*
 * IMPORTWIZ.C
 *   The pages of the Program Group Import Wizard.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "importwiz.h"
#include "a11y.h"
#include "dialogs.h"
#include "groupfolder.h"
#include "groupreg.h"
#include "importplan.h"
#include "sysint.h"
#include "util.h"
#include "wizard.h"
#include "workspace.h"

#define FILES_CCH       0x8000
#define TEXT_CCH        10240

static GROUPSOURCE s_source;
static IMPORTPLAN s_plan;
static IMPORTDONE s_done;
static BOOL s_fFromReg;
static BOOL s_fDone;                /* Plan_Do has been there */
static BOOL s_fFilling;             /* the check marks are ours now, not the user's */
static UINT s_iLetters;             /* of c_auCodePages: what the names are read with */
static UINT s_iGroup;               /* whose items are shown */

static const UINT c_auCodePages[] = { 1252, 1250, 1251, 1253, 1254, 1257 };
static const UINT c_aidPages[] = { DLG_IMPORT_FROM, DLG_IMPORT_GROUPS, DLG_IMPORT_HERE, DLG_IMPORT_ITEMS, DLG_IMPORT_READY,
    DLG_IMPORT_DONE };

/* ---- Where the groups are ---- */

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

/* FALSE if there is nothing to go on with; the user knows why then. */
static BOOL ReadSource(HWND hwndPage)
{
    WCHAR szFolder[MAX_PATH] = L"";
    WCHAR *pszFiles;
    BOOL fAny;

    Plan_Free(&s_plan);
    GroupSource_Free(&s_source);
    s_iLetters = 0;
    s_fFromReg = IsDlgButtonChecked(hwndPage, IDC_IMPORT_FROMREG) == BST_CHECKED;
    if (s_fFromReg)
    {
        fAny = GroupReg_AddGroups(&s_source) && s_source.cFound > 0;
        if (!fAny)
            Msg_Show(hwndPage, IDS_IMPORT_NOREG, NULL, NULL, MB_OK | MB_ICONINFORMATION);
    }
    else if (IsDlgButtonChecked(hwndPage, IDC_IMPORT_FROMFOLDER) == BST_CHECKED)
        fAny = g_sysint.BrowseForFolder(hwndPage, Str_Load(IDS_IMPORT_BROWSE), szFolder) &&
            GroupFolder_AddGroups(&s_source, szFolder);
    else
    {
        pszFiles = Mem_Alloc(FILES_CCH * sizeof(WCHAR));
        fAny = pszFiles != NULL && g_sysint.PickGroupFiles(hwndPage, pszFiles, FILES_CCH) && AddChosen(pszFiles);
        Mem_Free(pszFiles);
    }
    if (!fAny)
        return FALSE;

    if (GroupSource_Read(&s_source, c_auCodePages[0]) == 0 || !Plan_Make(&s_plan, &s_source))
    {
        Msg_Show(hwndPage, IDS_IMPORT_NOGROUP, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        return FALSE;
    }
    SayUnread(hwndPage);
    if (s_source.fMore)
        Msg_Show(hwndPage, IDS_IMPORT_MORE, NULL, NULL, MB_OK | MB_ICONINFORMATION);
    return TRUE;
}

/* ---- Lists with check boxes ---- */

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

/* ---- Which groups ---- */

/* "12 items, 10 ready", what could not be read, and whose it was. */
static void SayItems(const PLANGROUP *pp, WCHAR *pszOut, UINT cch)
{
    WCHAR sz[64];
    UINT i, cReady = 0;

    for (i = 0; i < pp->pg->cItems; i++)
        cReady += pp->pItems[i].nState == ITEM_READY;
    if (pp->pg->cItems == 0)
        Str_Copy(pszOut, cch, Str_Load(IDS_IMPORT_EMPTY));
    else if (pp->pg->cItems == 1)
        Str_Copy(pszOut, cch, Str_Load(cReady ? IDS_IMPORT_ONEREADY : IDS_IMPORT_ONE));
    else
        wnsprintfW(pszOut, cch, Str_Load(IDS_IMPORT_ITEMS), pp->pg->cItems, cReady);
    if (pp->pg->cBad > 0)
    {
        wnsprintfW(sz, ARRAYSIZE(sz), Str_Load(IDS_IMPORT_BAD), pp->pg->cBad);
        Str_Cat(pszOut, cch, sz);
    }
    if (pp->fShared)
        Str_Cat(pszOut, cch, Str_Load(IDS_IMPORT_SHARED));
}

/* Only if it is not what anybody would expect. */
static void SayName(const PLANGROUP *pp, WCHAR *pszOut, UINT cch)
{
    pszOut[0] = L'\0';
    if (pp->fHere)
        Str_Copy(pszOut, cch, Str_Load(IDS_IMPORT_ISHERE));
    else if (lstrcmpW(pp->szName, pp->pg->pszTitle) != 0)
        wnsprintfW(pszOut, cch, Str_Load(IDS_IMPORT_AS), pp->szName);
}

static void FillGroups(HWND hwndPage)
{
    HWND hwndList = GetDlgItem(hwndPage, IDC_IMPORT_GROUPS);
    WCHAR szItems[128], szName[PLANNAME_CCH + 32];
    int iWas = max(ListView_GetNextItem(hwndList, -1, LVNI_SELECTED), 0);
    UINT i;

    s_fFilling = TRUE;
    ListView_DeleteAllItems(hwndList);
    for (i = 0; i < s_plan.cGroups; i++)
    {
        const PLANGROUP *pp = &s_plan.pGroups[i];

        SayItems(pp, szItems, ARRAYSIZE(szItems));
        SayName(pp, szName, ARRAYSIZE(szName));
        AddLine(hwndList, (int)i, pp->pg->pszTitle, szItems, szName, pp->fTake);
    }
    A11y_SelectListItem(hwndList, min(iWas, (int)s_plan.cGroups - 1));
    s_fFilling = FALSE;
}

static void InitLetters(HWND hwndPage)
{
    HWND hwndLetters = GetDlgItem(hwndPage, IDC_IMPORT_LETTERS);
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_auCodePages); i++)
        SendMessageW(hwndLetters, CB_ADDSTRING, 0, (LPARAM)Str_Load(IDS_IMPORT_LETTERS + i));
}

/* The other letters are in all of them, and so are the names. */
static void TakeLetters(HWND hwndPage)
{
    int i = (int)SendDlgItemMessageW(hwndPage, IDC_IMPORT_LETTERS, CB_GETCURSEL, 0, 0);
    BYTE *pbChecks;

    if (i < 0 || i >= (int)ARRAYSIZE(c_auCodePages) || (UINT)i == s_iLetters)
        return;

    /* An old Windows may not have these letters installed: then it stays with those from before. */
    pbChecks = Plan_KeepChecks(&s_plan);
    Plan_Free(&s_plan);
    if (GroupSource_Read(&s_source, c_auCodePages[i]) != 0)
        s_iLetters = (UINT)i;
    else
        GroupSource_Read(&s_source, c_auCodePages[s_iLetters]);
    SendDlgItemMessageW(hwndPage, IDC_IMPORT_LETTERS, CB_SETCURSEL, s_iLetters, 0);
    Plan_Make(&s_plan, &s_source);
    Plan_SetChecks(&s_plan, pbChecks);
    Mem_Free(pbChecks);
    FillGroups(hwndPage);
}

/* ---- Which items ---- */

static void SayState(const GROUPITEM *pi, const TAKEITEM *pt, WCHAR *pszOut, UINT cch)
{
    static const UINT c_auStates[] = { IDS_IMPORT_READY, IDS_IMPORT_MISSING, IDS_IMPORT_BARE, IDS_IMPORT_FOUND,
        IDS_IMPORT_REMOTE };

    Str_Copy(pszOut, cch, Str_Load(c_auStates[pt->nState]));
    if (pt->nState == ITEM_FOUND)
        Str_Cat(pszOut, cch, pt->pszProgram);
    if (pt->nTwin != TWIN_NONE)
        Str_Cat(pszOut, cch, Str_Load(pt->nTwin == TWIN_SAME ? IDS_IMPORT_TWINSAME : IDS_IMPORT_TWINNAME));
    if (pi->wKey != 0 || pi->fKeyTaken)
        Str_Cat(pszOut, cch, Str_Load(pi->fKeyTaken ? IDS_IMPORT_KEYTAKEN : IDS_IMPORT_KEY));
}

static void FillItems(HWND hwndPage, int iSelect)
{
    HWND hwndList = GetDlgItem(hwndPage, IDC_IMPORT_ITEMS);
    const PLANGROUP *pp = &s_plan.pGroups[s_iGroup];
    WCHAR szState[MAX_PATH + 160];
    UINT i;

    Plan_SettleKeys(&s_plan);
    s_fFilling = TRUE;
    SendMessageW(hwndList, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(hwndList);
    for (i = 0; i < pp->pg->cItems; i++)
    {
        SayState(&pp->pg->pItems[i], &pp->pItems[i], szState, ARRAYSIZE(szState));
        AddLine(hwndList, (int)i, pp->pg->pItems[i].pszLabel, szState, pp->pg->pItems[i].pszCommand, pp->pItems[i].fTake);
    }
    if (i == 0)
        AddLine(hwndList, 0, Str_Load(IDS_IMPORT_NOITEMS), L"", L"", FALSE);
    SendMessageW(hwndList, WM_SETREDRAW, TRUE, 0);
    A11y_SelectListItem(hwndList, min(iSelect, ListView_GetItemCount(hwndList) - 1));
    s_fFilling = FALSE;
}

/* The groups that are to be taken, each with its number in the plan. */
static void FillChooser(HWND hwndPage)
{
    HWND hwndGroup = GetDlgItem(hwndPage, IDC_IMPORT_GROUP);
    int iEntry, iSelect = 0;
    UINT i;

    SendMessageW(hwndGroup, CB_RESETCONTENT, 0, 0);
    for (i = 0; i < s_plan.cGroups; i++)
    {
        if (!s_plan.pGroups[i].fTake)
            continue;
        iEntry = (int)SendMessageW(hwndGroup, CB_ADDSTRING, 0, (LPARAM)s_plan.pGroups[i].pg->pszTitle);
        SendMessageW(hwndGroup, CB_SETITEMDATA, iEntry, i);
        if (i == s_iGroup)
            iSelect = iEntry;
    }
    SendMessageW(hwndGroup, CB_SETCURSEL, iSelect, 0);
    s_iGroup = (UINT)SendMessageW(hwndGroup, CB_GETITEMDATA, iSelect, 0);
    if (s_iGroup >= s_plan.cGroups)
        s_iGroup = 0;
    FillItems(hwndPage, 0);
}

static void Replace(HWND hwndPage)
{
    WCHAR szFrom[MAX_PATH], szTo[MAX_PATH], sz[128];
    HWND hwndStatus = GetDlgItem(hwndPage, IDC_IMPORT_STATUS);
    UINT c;

    if (s_iGroup >= s_plan.cGroups || Wizard_IdOf(hwndPage) != DLG_IMPORT_ITEMS)
        return;
    GetDlgItemTextW(hwndPage, IDC_IMPORT_FROM, szFrom, ARRAYSIZE(szFrom));
    GetDlgItemTextW(hwndPage, IDC_IMPORT_TO, szTo, ARRAYSIZE(szTo));
    c = Plan_ReplaceFolder(&s_plan, szFrom, szTo);
    if (c > 0)
        FillItems(hwndPage, max(ListView_GetNextItem(GetDlgItem(hwndPage, IDC_IMPORT_ITEMS), -1, LVNI_SELECTED), 0));
    wnsprintfW(sz, ARRAYSIZE(sz), Str_Load(c == 1 ? IDS_IMPORT_CHANGEDONE : IDS_IMPORT_CHANGED), c);
    SetWindowTextW(hwndStatus, sz);
    A11y_AnnounceStatus(hwndStatus);
}

/* All of this group that can be, also what would not start: the program may come yet. */
static void TakeAll(HWND hwndPage)
{
    const PLANGROUP *pp = &s_plan.pGroups[s_iGroup];
    UINT i;

    /* Another program may send this at any time. */
    if (s_iGroup >= s_plan.cGroups || Wizard_IdOf(hwndPage) != DLG_IMPORT_ITEMS)
        return;
    for (i = 0; i < pp->pg->cItems; i++)
        if (pp->pItems[i].nTwin != TWIN_SAME)
            Plan_TakeItem(&s_plan, s_iGroup, i, TRUE);
    FillItems(hwndPage, 0);
    SendMessageW(hwndPage, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(hwndPage, IDC_IMPORT_ITEMS), TRUE);
}

static void OnCheck(const NMLISTVIEW *pnm)
{
    BOOL fCheck = ListView_GetCheckState(pnm->hdr.hwndFrom, pnm->iItem) != 0;

    if (pnm->hdr.idFrom == IDC_IMPORT_GROUPS && (UINT)pnm->iItem < s_plan.cGroups)
        Plan_TakeGroup(&s_plan, (UINT)pnm->iItem, fCheck);
    else if (pnm->hdr.idFrom == IDC_IMPORT_ITEMS && s_iGroup < s_plan.cGroups)
    {
        const PLANGROUP *pp = &s_plan.pGroups[s_iGroup];

        Plan_TakeItem(&s_plan, s_iGroup, (UINT)pnm->iItem, fCheck);

        /* One that cannot be taken says why in its line, and loses the mark again. */
        if (fCheck && ((UINT)pnm->iItem >= pp->pg->cItems || !pp->pItems[pnm->iItem].fTake))
        {
            s_fFilling = TRUE;
            ListView_SetCheckState(pnm->hdr.hwndFrom, pnm->iItem, FALSE);
            s_fFilling = FALSE;
            MessageBeep(MB_OK);
        }
    }
}

/* ---- At the end ---- */

/* "Games, Main and 3 more": whoever says yes knows that it is not all. */
typedef struct NAMELIST {
    WCHAR sz[400];
    UINT  cNames, cMore;
} NAMELIST;

static void AddName(NAMELIST *pn, const WCHAR *pszName)
{
    pn->cNames++;
    if (pn->cMore > 0 || lstrlenW(pn->sz) + lstrlenW(pszName) > (int)ARRAYSIZE(pn->sz) - 80)
    {
        pn->cMore++;
        return;
    }
    Str_Cat(pn->sz, ARRAYSIZE(pn->sz), pn->sz[0] != L'\0' ? L", " : L"");
    Str_Cat(pn->sz, ARRAYSIZE(pn->sz), pszName);
}

static const WCHAR *EndNames(NAMELIST *pn)
{
    WCHAR sz[60];

    if (pn->cMore > 0)
    {
        wnsprintfW(sz, ARRAYSIZE(sz), Str_Load(pn->cMore == 1 ? IDS_EXPORT_MORELEFT : IDS_EXPORT_MORELEFT + 1), pn->cMore);
        Str_Cat(pn->sz, ARRAYSIZE(pn->sz), L", ");
        Str_Cat(pn->sz, ARRAYSIZE(pn->sz), sz);
    }
    return pn->sz;
}

/* Only after the registry: nobody sees there what is left over, and a file is the user's own to keep. */
static void AskToDelete(HWND hwndPage)
{
    NAMELIST names;
    UINT i;

    ZeroMemory(&names, sizeof(names));

    for (i = 0; s_fFromReg && i < s_plan.cGroups; i++)
    {
        if (s_plan.pGroups[i].fWhole && !s_plan.pGroups[i].fShared)
            AddName(&names, s_plan.pGroups[i].pg->pszTitle);
    }
    if (names.cNames == 0 || Msg_Show(hwndPage, IDS_IMPORT_DELETEOLD, EndNames(&names), NULL,
        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        return;

    ZeroMemory(&names, sizeof(names));
    for (i = 0; i < s_plan.cGroups; i++)
    {
        const GROUPFOUND *pf = &s_source.pFound[s_plan.pGroups[i].iFound];

        if (s_plan.pGroups[i].fWhole && !s_plan.pGroups[i].fShared && !g_sysint.DeleteOldGroup(pf->szFile, pf->pb, pf->cb))
            AddName(&names, s_plan.pGroups[i].pg->pszTitle);
    }
    if (names.cNames > 0)
        Msg_Show(hwndPage, IDS_IMPORT_DELETEFAIL, EndNames(&names), NULL, MB_OK | MB_ICONEXCLAMATION);
}

/* ---- The pages ---- */

static void OnInit(HWND hwndPage)
{
    switch (Wizard_IdOf(hwndPage))
    {
    case DLG_IMPORT_FROM:
        CheckRadioButton(hwndPage, IDC_IMPORT_FROMFILES, IDC_IMPORT_FROMFOLDER, IDC_IMPORT_FROMFILES);
        break;
    case DLG_IMPORT_GROUPS:
        InitList(GetDlgItem(hwndPage, IDC_IMPORT_GROUPS), 29, 27);
        InitLetters(hwndPage);
        break;
    case DLG_IMPORT_HERE:
        CheckRadioButton(hwndPage, IDC_IMPORT_MAKENEW, IDC_IMPORT_ADD, IDC_IMPORT_MAKENEW);
        break;
    case DLG_IMPORT_ITEMS:
        InitList(GetDlgItem(hwndPage, IDC_IMPORT_ITEMS), 32, 30);
        break;
    }
}

static void OnShown(HWND hwndPage)
{
    HWND hwndSheet = GetParent(hwndPage);
    WCHAR *pszText = Mem_Alloc(TEXT_CCH * sizeof(WCHAR));
    DWORD fButtons = PSWIZB_BACK | PSWIZB_NEXT;
    BOOL fLetters;

    switch (Wizard_IdOf(hwndPage))
    {
    case DLG_IMPORT_FROM:
        fButtons = PSWIZB_NEXT;
        break;
    case DLG_IMPORT_GROUPS:
        fLetters = GroupSource_HasCodePage(&s_source);
        EnableWindow(GetDlgItem(hwndPage, IDC_IMPORT_LETTERS), fLetters);
        EnableWindow(GetDlgItem(hwndPage, IDC_IMPORT_LETTERSLABEL), fLetters);
        SendDlgItemMessageW(hwndPage, IDC_IMPORT_LETTERS, CB_SETCURSEL, s_iLetters, 0);
        FillGroups(hwndPage);
        break;
    case DLG_IMPORT_ITEMS:
        SetDlgItemTextW(hwndPage, IDC_IMPORT_STATUS, L"");
        FillChooser(hwndPage);
        break;
    case DLG_IMPORT_READY:
        if (pszText != NULL)
            Plan_Describe(&s_plan, pszText, TEXT_CCH);
        Wizard_SetText(hwndPage, pszText != NULL ? pszText : L"");
        break;
    case DLG_IMPORT_DONE:
        if (pszText != NULL)
            Plan_DescribeDone(&s_done, pszText, TEXT_CCH);
        Wizard_SetText(hwndPage, pszText != NULL ? pszText : L"");
        fButtons = PSWIZB_FINISH;
        SendMessageW(hwndSheet, PSM_CANCELTOCLOSE, 0, 0);
        break;
    }
    Mem_Free(pszText);
    PropSheet_SetWizButtons(hwndSheet, fButtons);
}

static BOOL OnNext(HWND hwndPage)
{
    switch (Wizard_IdOf(hwndPage))
    {
    case DLG_IMPORT_FROM:
        return ReadSource(hwndPage) ? Wizard_GoTo(hwndPage, DLG_IMPORT_GROUPS) : Wizard_Stay(hwndPage);

    case DLG_IMPORT_GROUPS:
        if (Plan_CountTaken(&s_plan) == 0)
        {
            Msg_Show(hwndPage, IDS_IMPORT_NONE, NULL, NULL, MB_OK | MB_ICONINFORMATION);
            return Wizard_Stay(hwndPage);
        }
        if (Plan_CountHere(&s_plan) > 0)
            return Wizard_GoTo(hwndPage, DLG_IMPORT_HERE);
        Plan_SetAdd(&s_plan, FALSE);
        return Wizard_GoTo(hwndPage, DLG_IMPORT_ITEMS);

    case DLG_IMPORT_HERE:
        Plan_SetAdd(&s_plan, IsDlgButtonChecked(hwndPage, IDC_IMPORT_ADD) == BST_CHECKED);
        return Wizard_GoTo(hwndPage, DLG_IMPORT_ITEMS);

    case DLG_IMPORT_READY:
        Plan_Do(&s_plan, &s_done);
        s_fDone = TRUE;
        return Wizard_GoTo(hwndPage, DLG_IMPORT_DONE);
    }
    return Wizard_Go(hwndPage);
}

static INT_PTR CALLBACK PageProc(HWND hwndPage, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    const NMLISTVIEW *pnm = (const NMLISTVIEW *)lParam;

    switch (uMsg)
    {
    case WM_INITDIALOG:
        Wizard_InitPage(hwndPage, lParam);
        OnInit(hwndPage);
        return TRUE;

    case WM_NOTIFY:
        switch (pnm->hdr.code)
        {
        case PSN_SETACTIVE:
            OnShown(hwndPage);
            return Wizard_Go(hwndPage);
        case PSN_WIZNEXT:
            return OnNext(hwndPage);
        case PSN_WIZBACK:
            return Wizard_IdOf(hwndPage) == DLG_IMPORT_ITEMS && Plan_CountHere(&s_plan) == 0 ?
                Wizard_GoTo(hwndPage, DLG_IMPORT_GROUPS) : Wizard_Go(hwndPage);
        case PSN_WIZFINISH:
            AskToDelete(hwndPage);
            return Wizard_Go(hwndPage);
        case LVN_ITEMCHANGED:
            if (!s_fFilling && ((pnm->uNewState ^ pnm->uOldState) & LVIS_STATEIMAGEMASK))
                OnCheck(pnm);
            break;
        }
        break;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDC_IMPORT_LETTERS:
            if (HIWORD(wParam) == CBN_SELCHANGE)
                TakeLetters(hwndPage);
            return TRUE;
        case IDC_IMPORT_GROUP:
            if (HIWORD(wParam) == CBN_SELCHANGE)
            {
                int i = (int)SendDlgItemMessageW(hwndPage, IDC_IMPORT_GROUP, CB_GETCURSEL, 0, 0);
                UINT iGroup = (UINT)SendDlgItemMessageW(hwndPage, IDC_IMPORT_GROUP, CB_GETITEMDATA, i, 0);

                if (iGroup < s_plan.cGroups)
                {
                    s_iGroup = iGroup;
                    FillItems(hwndPage, 0);
                }
            }
            return TRUE;
        case IDC_IMPORT_ALL:
            TakeAll(hwndPage);
            return TRUE;
        case IDC_IMPORT_REPLACE:
            Replace(hwndPage);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

void ImportWiz_Show(HWND hwndOwner)
{
    static BOOL s_fOpen;
    WIZARD wiz;

    if (s_fOpen)
        return;
    s_fOpen = TRUE;
    s_fDone = FALSE;
    s_iGroup = 0;

    wiz.idsTitle = IDS_IMPORT_WIZARD;
    wiz.idiPicture = IDI_WIZARD;
    wiz.pidPages = c_aidPages;
    wiz.cPages = ARRAYSIZE(c_aidPages);
    wiz.pfnPage = PageProc;
    Wizard_Show(hwndOwner, &wiz);

    Plan_Free(&s_plan);
    GroupSource_Free(&s_source);
    s_fOpen = FALSE;

    if (s_fDone && s_done.cNew + s_done.cAdded > 0)
        Workspace_Reload(s_done.szFirst, TRUE);
}
