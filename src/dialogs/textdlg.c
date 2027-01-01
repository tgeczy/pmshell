/*
 * TEXTDLG.C
 *   A dialog with a longer text to read.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "textdlg.h"

typedef struct TEXTDLG {
    const WCHAR *pszText;
    const WCHAR *pszTitle;
    const WCHAR *pszName;
    const WCHAR *pszAbove;
} TEXTDLG;

static WNDPROC s_pfnField;

/* A dialog selects all that is in a field one comes to. Here one goes on reading where one was. */
static LRESULT CALLBACK FieldProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    LRESULT lResult = CallWindowProcW(s_pfnField, hwnd, uMsg, wParam, lParam);

    return uMsg == WM_GETDLGCODE ? lResult & ~DLGC_HASSETSEL : lResult;
}

/* A field ends its lines with "\r\n" only. */
static void SetLines(HWND hwndField, const WCHAR *psz)
{
    WCHAR *pszLines = (WCHAR *)LocalAlloc(LPTR, (2 * lstrlenW(psz) + 1) * sizeof(WCHAR));
    WCHAR *pch = pszLines;

    if (pszLines == NULL)
        return;

    for (; *psz != L'\0'; psz++)
    {
        if (*psz == L'\r')
            continue;
        if (*psz == L'\n')
            *pch++ = L'\r';
        *pch++ = *psz;
    }
    SetWindowTextW(hwndField, pszLines);
    LocalFree(pszLines);
}

void TextDlg_SetField(HWND hwndField, const WCHAR *pszText)
{
    s_pfnField = (WNDPROC)SetWindowLongPtrW(hwndField, GWLP_WNDPROC, (LONG_PTR)FieldProc);
    SetLines(hwndField, pszText);
    SetFocus(hwndField);
}

static INT_PTR CALLBACK TextDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    const TEXTDLG *ptd = (const TEXTDLG *)lParam;

    switch (uMsg)
    {
    case WM_INITDIALOG:
        if (GetWindowLongPtrW(hwndDlg, DWLP_USER) != 0)
            return TRUE;        /* not from Windows */
        SetWindowLongPtrW(hwndDlg, DWLP_USER, lParam);
        if (ptd->pszTitle != NULL)
            SetWindowTextW(hwndDlg, ptd->pszTitle);
        if (ptd->pszName != NULL)
            SetDlgItemTextW(hwndDlg, IDC_TEXTNAME, ptd->pszName);
        if (ptd->pszAbove != NULL)
            SetDlgItemTextW(hwndDlg, IDC_TEXTABOVE, ptd->pszAbove);

        TextDlg_SetField(GetDlgItem(hwndDlg, IDC_TEXTFIELD), ptd->pszText);
        return FALSE;

    case WM_COMMAND:
        if (LOWORD(wParam) >= IDOK && LOWORD(wParam) <= IDNO)
        {
            EndDialog(hwndDlg, LOWORD(wParam));
            return TRUE;
        }
        break;
    }
    return FALSE;
}

int TextDlg_Show(HINSTANCE hInst, HWND hwndOwner, int idDialog, const WCHAR *pszText,
    const WCHAR *pszTitle, const WCHAR *pszName, const WCHAR *pszAbove)
{
    TEXTDLG td;

    td.pszText = pszText;
    td.pszTitle = pszTitle;
    td.pszName = pszName;
    td.pszAbove = pszAbove;
    return (int)DialogBoxParamW(hInst, MAKEINTRESOURCEW(idDialog), hwndOwner, TextDlgProc, (LPARAM)&td);
}
