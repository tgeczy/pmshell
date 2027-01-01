/*
 * EXPORTWIZ.C
 *   The pages of the Program Group Export Wizard.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "exportwiz.h"
#include "a11y.h"
#include "dialogs.h"
#include "exportplan.h"
#include "sysint.h"
#include "util.h"
#include "wizard.h"
#include "workspace.h"

#define TEXT_CCH    10240

static EXPORTPLAN s_plan;
static EXPORTDONE s_done;
static BOOL s_fFilling;

/* Only .reg files have a choice. */
static const int c_aidFiles[] = { IDC_EXPORT_FILES, IDC_EXPORT_ONEFILE, IDC_EXPORT_MANYFILES };

static const UINT c_aidPages[] = { DLG_EXPORT_WHAT, DLG_EXPORT_GROUPS, DLG_EXPORT_WHERE, DLG_EXPORT_READY, DLG_EXPORT_DONE };

static void InitGroups(HWND hwndPage)
{
    HWND hwndList = GetDlgItem(hwndPage, IDC_EXPORT_GROUPS);
    LVCOLUMNW lvc;
    LVITEMW lvi;
    RECT rc;
    int iSelect = 0;
    UINT i;

    ListView_SetExtendedListViewStyle(hwndList, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT);
    GetClientRect(hwndList, &rc);
    lvc.mask = LVCF_WIDTH;
    lvc.cx = rc.right - GetSystemMetrics(SM_CXVSCROLL);
    SendMessageW(hwndList, LVM_INSERTCOLUMNW, 0, (LPARAM)&lvc);

    s_fFilling = TRUE;
    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_TEXT;
    for (i = 0; i < s_plan.cGroups; i++)
    {
        lvi.iItem = (int)i;
        lvi.pszText = s_plan.pGroups[i].pszName;
        SendMessageW(hwndList, LVM_INSERTITEMW, 0, (LPARAM)&lvi);
        ListView_SetCheckState(hwndList, (int)i, s_plan.pGroups[i].fTake);
        if (s_plan.pGroups[i].fTake)
            iSelect = (int)i;
    }
    A11y_SelectListItem(hwndList, iSelect);
    s_fFilling = FALSE;
}

static void CheckAll(HWND hwndPage, BOOL fCheck)
{
    HWND hwndList = GetDlgItem(hwndPage, IDC_EXPORT_GROUPS);
    UINT i;

    for (i = 0; i < s_plan.cGroups; i++)
        ListView_SetCheckState(hwndList, (int)i, fCheck);
    SendMessageW(hwndPage, WM_NEXTDLGCTL, (WPARAM)hwndList, TRUE);
}

static void Browse(HWND hwndPage)
{
    WCHAR szFolder[MAX_PATH];

    GetDlgItemTextW(hwndPage, IDC_EXPORT_FOLDER, szFolder, ARRAYSIZE(szFolder));
    if (g_sysint.BrowseForFolder(hwndPage, Str_Load(IDS_EXPORT_BROWSE), szFolder))
        SetDlgItemTextW(hwndPage, IDC_EXPORT_FOLDER, szFolder);
}

/* FALSE if there is no such folder; the user knows then. */
static BOOL TakeFolder(HWND hwndPage)
{
    GetDlgItemTextW(hwndPage, IDC_EXPORT_FOLDER, s_plan.szFolder, ARRAYSIZE(s_plan.szFolder));
    StrTrimW(s_plan.szFolder, L" \"");
    s_plan.fOneFile = IsDlgButtonChecked(hwndPage, IDC_EXPORT_ONEFILE) == BST_CHECKED;
    if (!PathIsRelativeW(s_plan.szFolder) && PathIsDirectoryW(s_plan.szFolder))
        return TRUE;
    Msg_Show(hwndPage, IDS_EXPORT_NOFOLDER, NULL, NULL, MB_OK | MB_ICONINFORMATION);
    SendMessageW(hwndPage, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(hwndPage, IDC_EXPORT_FOLDER), TRUE);
    return FALSE;
}

/* ---- The pages ---- */

static void OnInit(HWND hwndPage)
{
    WCHAR szFolder[MAX_PATH] = L"";

    switch (Wizard_IdOf(hwndPage))
    {
    case DLG_EXPORT_WHAT:
        CheckRadioButton(hwndPage, IDC_EXPORT_FORPMSHELL, IDC_EXPORT_FOR31, IDC_EXPORT_FORPMSHELL);
        break;
    case DLG_EXPORT_GROUPS:
        InitGroups(hwndPage);
        break;
    case DLG_EXPORT_WHERE:
        SHGetSpecialFolderPathW(NULL, szFolder, CSIDL_PERSONAL, FALSE);
        SendDlgItemMessageW(hwndPage, IDC_EXPORT_FOLDER, EM_LIMITTEXT, MAX_PATH - 1, 0);
        SetDlgItemTextW(hwndPage, IDC_EXPORT_FOLDER, szFolder);
        CheckRadioButton(hwndPage, IDC_EXPORT_ONEFILE, IDC_EXPORT_MANYFILES, IDC_EXPORT_ONEFILE);
        break;
    case DLG_EXPORT_DONE:
        CheckDlgButton(hwndPage, IDC_EXPORT_OPEN, BST_CHECKED);
        break;
    }
}

static void OnShown(HWND hwndPage)
{
    HWND hwndSheet = GetParent(hwndPage);
    WCHAR *pszText = Mem_Alloc(TEXT_CCH * sizeof(WCHAR));
    DWORD fButtons = PSWIZB_BACK | PSWIZB_NEXT;
    BOOL fFiles;
    UINT i;

    switch (Wizard_IdOf(hwndPage))
    {
    case DLG_EXPORT_WHAT:
        fButtons = PSWIZB_NEXT;
        break;
    case DLG_EXPORT_WHERE:
        fFiles = s_plan.nFormat == EXPORT_REG;
        for (i = 0; i < ARRAYSIZE(c_aidFiles); i++)
            ShowWindow(GetDlgItem(hwndPage, c_aidFiles[i]), fFiles ? SW_SHOWNA : SW_HIDE);
        break;
    case DLG_EXPORT_READY:
        if (pszText != NULL)
            Export_Describe(&s_plan, pszText, TEXT_CCH);
        Wizard_SetText(hwndPage, pszText != NULL ? pszText : L"");
        break;
    case DLG_EXPORT_DONE:
        if (pszText != NULL)
            Export_DescribeDone(&s_plan, &s_done, pszText, TEXT_CCH);
        Wizard_SetText(hwndPage, pszText != NULL ? pszText : L"");
        EnableWindow(GetDlgItem(hwndPage, IDC_EXPORT_OPEN), s_done.szFolder[0] != L'\0');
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
    case DLG_EXPORT_WHAT:
        s_plan.nFormat = IsDlgButtonChecked(hwndPage, IDC_EXPORT_FORNT) ? EXPORT_REG :
            IsDlgButtonChecked(hwndPage, IDC_EXPORT_FOR31) ? EXPORT_GRP : EXPORT_FOLDER;
        break;

    case DLG_EXPORT_GROUPS:
        if (Export_CountTaken(&s_plan) == 0)
        {
            Msg_Show(hwndPage, IDS_IMPORT_NONE, NULL, NULL, MB_OK | MB_ICONINFORMATION);
            return Wizard_Stay(hwndPage);
        }
        break;

    case DLG_EXPORT_WHERE:
        if (!TakeFolder(hwndPage))
            return Wizard_Stay(hwndPage);
        if (!Export_Read(&s_plan))
        {
            Msg_Show(hwndPage, IDS_EXPORT_FAILED, NULL, NULL, MB_OK | MB_ICONEXCLAMATION);
            return Wizard_Stay(hwndPage);
        }
        break;

    case DLG_EXPORT_READY:
        Export_Do(&s_plan, &s_done);
        break;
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
        case PSN_WIZFINISH:
            if (s_done.szFolder[0] != L'\0' && IsDlgButtonChecked(hwndPage, IDC_EXPORT_OPEN) == BST_CHECKED)
                g_sysint.Launch(g_hwndFrame, s_done.szFolder, 0);
            return Wizard_Go(hwndPage);
        case LVN_ITEMCHANGED:
            if (!s_fFilling && ((pnm->uNewState ^ pnm->uOldState) & LVIS_STATEIMAGEMASK) && (UINT)pnm->iItem < s_plan.cGroups)
                s_plan.pGroups[pnm->iItem].fTake = ListView_GetCheckState(pnm->hdr.hwndFrom, pnm->iItem) != 0;
            break;
        }
        break;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDC_EXPORT_ALL:
        case IDC_EXPORT_NONE:
            CheckAll(hwndPage, LOWORD(wParam) == IDC_EXPORT_ALL);
            return TRUE;
        case IDC_EXPORT_BROWSE:
            Browse(hwndPage);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

void ExportWiz_Show(HWND hwndOwner)
{
    static BOOL s_fOpen;
    WIZARD wiz;

    if (s_fOpen)
        return;
    s_fOpen = TRUE;
    ZeroMemory(&s_done, sizeof(s_done));
    if (Export_Begin(&s_plan, Workspace_GetActive()))
    {
        wiz.idsTitle = IDS_EXPORT_WIZARD;
        wiz.idiPicture = IDI_WIZARD;
        wiz.pidPages = c_aidPages;
        wiz.cPages = ARRAYSIZE(c_aidPages);
        wiz.pfnPage = PageProc;
        Wizard_Show(hwndOwner, &wiz);
    }
    Export_Free(&s_plan);
    s_fOpen = FALSE;
}
