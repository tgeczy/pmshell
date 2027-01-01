/*
 * NUMBERDLG.C
 *   The ten numbers and their programs.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "numberdlg.h"
#include "buttonpic.h"
#include "linelist.h"
#include "numberkeys.h"
#include "util.h"

typedef struct CHOICE {
    const WCHAR *pszPath;
    const WCHAR *pszName;
} CHOICE;

/* nWant is the number to be on, or 0 to stay. */
static void Fill(HWND hwndList, UINT nWant)
{
    LINEFILL fill;
    WCHAR szPath[MAX_PATH], szName[MAX_PATH], szKey[32];
    WCHAR szLine[MAX_PATH + 48];
    UINT n;

    LineList_Begin(&fill, hwndList, FALSE);
    if (nWant != 0)
        LineList_Want(&fill, nWant, 0);

    for (n = 1; n <= NUMBERKEYS; n++)
    {
        if (NumberKeys_Get(n, szPath, ARRAYSIZE(szPath)))
            NumberKeys_GetProgramName(szPath, szName, ARRAYSIZE(szName));
        else
            Str_Copy(szName, ARRAYSIZE(szName), Str_Load(IDS_NUMBERFREE));

        NumberKeys_GetKeyName(n, szKey, ARRAYSIZE(szKey));
        Str_Copy(szLine, ARRAYSIZE(szLine), szKey);
        Str_Cat(szLine, ARRAYSIZE(szLine), L", ");
        Str_Cat(szLine, ARRAYSIZE(szLine), szName);
        LineList_Add(&fill, n, szLine, NULL, NULL);
    }

    LineList_End(&fill);
}

static UINT GetFirst(const WCHAR *pszPath)
{
    WCHAR szPath[MAX_PATH];
    UINT n = NumberKeys_Find(pszPath);

    if (n != 0)
        return n;
    for (n = 1; n <= NUMBERKEYS; n++)
    {
        if (!NumberKeys_Get(n, szPath, ARRAYSIZE(szPath)))
            return n;
    }

    return 1;
}

/* A program has one key: whoever chooses again is told which one, and that the new one takes its place. */
static void ShowLabel(HWND hwndDlg, const CHOICE *pc)
{
    WCHAR szLabel[MAX_PATH + 128];
    WCHAR szKey[32];
    UINT nKey = NumberKeys_Find(pc->pszPath);

    NumberKeys_GetKeyName(nKey, szKey, ARRAYSIZE(szKey));
    if (nKey != 0)
        wnsprintfW(szLabel, ARRAYSIZE(szLabel), Str_Load(IDS_NUMBERHAS), pc->pszName, szKey);
    else
        wnsprintfW(szLabel, ARRAYSIZE(szLabel), Str_Load(IDS_NUMBERLABEL), pc->pszName);
    SetDlgItemTextW(hwndDlg, IDC_NUMBERSLABEL, szLabel);
}

static void OnInit(HWND hwndDlg, const CHOICE *pc)
{
    static const int c_acx[LINE_COLUMNS] = { 100, 0, 0 };
    HWND hwndList = GetDlgItem(hwndDlg, IDC_NUMBERS);
    int cx = GetSystemMetrics(SM_CXSMICON);

    if (GetWindowLongPtrW(hwndDlg, DWLP_USER) != 0)
        return;                 /* not from Windows */
    SetWindowLongPtrW(hwndDlg, DWLP_USER, (LONG_PTR)pc);
    ShowLabel(hwndDlg, pc);
    ButtonPic_Set(GetDlgItem(hwndDlg, IDOK), IDI_PLUS, cx, cx / 4);
    LineList_Init(hwndList, c_acx);
    Fill(hwndList, GetFirst(pc->pszPath));
}

static void OnCommand(HWND hwndDlg, UINT id)
{
    const CHOICE *pc = (const CHOICE *)GetWindowLongPtrW(hwndDlg, DWLP_USER);
    HWND hwndList = GetDlgItem(hwndDlg, IDC_NUMBERS);
    UINT nKey = (UINT)LineList_GetChosen(hwndList);

    if (id == IDCANCEL)
        EndDialog(hwndDlg, IDCANCEL);
    else if (id == IDOK && nKey != 0)
    {
        NumberKeys_Set(nKey, pc->pszPath);
        EndDialog(hwndDlg, IDOK);
    }
    else if (id == IDC_NUMBERFREE && nKey != 0)
    {
        NumberKeys_Set(nKey, NULL);
        ShowLabel(hwndDlg, pc);
        Fill(hwndList, 0);
        LineList_TakeKeyboard(hwndList);
    }
}

static INT_PTR CALLBACK NumberDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
        OnInit(hwndDlg, (const CHOICE *)lParam);
        return TRUE;

    case WM_NOTIFY:
        if (((const NMHDR *)lParam)->idFrom != IDC_NUMBERS)
            break;
        if (LineList_IsDoubleClick((const NMHDR *)lParam))
            OnCommand(hwndDlg, IDOK);
        else if (((const NMHDR *)lParam)->code == LVN_KEYDOWN && ((const NMLVKEYDOWN *)lParam)->wVKey == VK_DELETE)
            /* Later: the list is still busy with the key. */
            PostMessageW(hwndDlg, WM_COMMAND, IDC_NUMBERFREE, 0);
        break;

    case WM_DESTROY:
        ButtonPic_Free(GetDlgItem(hwndDlg, IDOK));
        break;

    case WM_COMMAND:
        OnCommand(hwndDlg, LOWORD(wParam));
        return TRUE;
    }

    return FALSE;
}

void NumberDlg_Show(HWND hwndOwner, const WCHAR *pszPath, const WCHAR *pszName)
{
    CHOICE choice;

    choice.pszPath = pszPath;
    choice.pszName = pszName;
    DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_NUMBERS), hwndOwner, NumberDlgProc, (LPARAM)&choice);
}
