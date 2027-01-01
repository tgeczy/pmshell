/*
 * PLACEDLG.C
 *   Asks for a folder that every account can open.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "placedlg.h"
#include "place.h"
#include "sysint.h"
#include "util.h"

static BOOL Read(HWND hwndDlg, WCHAR *pszFolder)
{
    GetDlgItemTextW(hwndDlg, IDC_PLACEFOLDER, pszFolder, MAX_PATH);
    PathUnquoteSpacesW(pszFolder);
    PathRemoveBackslashW(pszFolder);
    if (!PathIsRelativeW(pszFolder) && Place_IsForAll(pszFolder))
        return TRUE;

    Msg_Show(hwndDlg, IDS_PLACENOTFORALL, pszFolder, NULL, MB_OK | MB_ICONEXCLAMATION);
    SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(hwndDlg, IDC_PLACEFOLDER), TRUE);
    return FALSE;
}

/* In the folder that is chosen goes one of ours, unless it is one already. */
static void Browse(HWND hwndDlg)
{
    WCHAR szFolder[MAX_PATH];

    GetDlgItemTextW(hwndDlg, IDC_PLACEFOLDER, szFolder, ARRAYSIZE(szFolder));
    if (!g_sysint.BrowseForFolder(hwndDlg, Str_Load(IDS_CHOOSEPLACE), szFolder))
        return;
    if (lstrcmpiW(PathFindFileNameW(szFolder), L"PMShell") != 0)
        PathAppendW(szFolder, L"PMShell");
    SetDlgItemTextW(hwndDlg, IDC_PLACEFOLDER, szFolder);
}

static INT_PTR CALLBACK PlaceDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    WCHAR szOffer[MAX_PATH];

    switch (uMsg)
    {
    case WM_INITDIALOG:
        if (GetWindowLongPtrW(hwndDlg, DWLP_USER) != 0)
            return TRUE;        /* not from Windows */
        SetWindowLongPtrW(hwndDlg, DWLP_USER, lParam);
        Place_GetOffer(szOffer, ARRAYSIZE(szOffer));
        SendDlgItemMessageW(hwndDlg, IDC_PLACEFOLDER, EM_LIMITTEXT, MAX_PATH - 32, 0);
        SetDlgItemTextW(hwndDlg, IDC_PLACEFOLDER, szOffer);
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDC_PLACEBROWSE:
            Browse(hwndDlg);
            return TRUE;

        case IDOK:
            if (Read(hwndDlg, (WCHAR *)GetWindowLongPtrW(hwndDlg, DWLP_USER)))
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

BOOL PlaceDlg_Ask(HWND hwndOwner, WCHAR *pszFolder)
{
    return DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_PLACE), hwndOwner, PlaceDlgProc, (LPARAM)pszFolder) == TRUE;
}
