/*
 * COLORDLG.C
 *   Choosing a colour.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "colordlg.h"
#include "a11y.h"
#include "colors.h"
#include "sysint.h"
#include "util.h"

/* Their names are the strings from IDS_COLOR_FIRST on. Light ones first, as most will want them. */
static const COLORREF c_acrNamed[] = {
    RGB(255, 255, 255),     /* white */
    RGB(255, 247, 200),     /* light yellow */
    RGB(255, 225, 190),     /* peach */
    RGB(250, 215, 224),     /* pink */
    RGB(228, 216, 246),     /* lavender */
    RGB(208, 230, 250),     /* light blue */
    RGB(206, 238, 216),     /* mint */
    RGB(222, 222, 222),     /* light gray */
    RGB(96, 125, 145),      /* slate blue */
    RGB(0, 128, 128),       /* teal */
    RGB(31, 47, 92),        /* navy */
    RGB(28, 74, 44),        /* dark green */
    RGB(98, 30, 46),        /* burgundy */
    RGB(64, 64, 64),        /* dark gray */
    RGB(0, 0, 0),           /* black */
};

/* The lines: the default, those with names, and then the one out of Windows' dialog, if there is one. */
#define LINE_DEFAULT    0
#define LINE_OWN        (1 + (int)ARRAYSIZE(c_acrNamed))

typedef struct COLORDATA {
    const WCHAR *pszTitle;
    COLORREF     crDefault;
    COLORREF     cr;
    COLORREF     crOwn;     /* of LINE_OWN; CLR_DEFAULT if that is not there */
} COLORDATA;

static int FindNamed(COLORREF cr)
{
    int i;

    for (i = (int)ARRAYSIZE(c_acrNamed) - 1; i >= 0 && c_acrNamed[i] != cr; i--)
        ;
    return i;
}

void ColorDlg_GetName(COLORREF cr, WCHAR *pszOut, UINT cchOut)
{
    int i = FindNamed(cr);

    if (cr == CLR_DEFAULT || i >= 0)
        Str_Copy(pszOut, cchOut, Str_Load(cr == CLR_DEFAULT ? IDS_COLOR_DEFAULT : IDS_COLOR_FIRST + (UINT)i));
    else
        wnsprintfW(pszOut, (int)cchOut, Str_Load(IDS_COLOR_MIXED), GetRValue(cr), GetGValue(cr), GetBValue(cr));
}

/* A field of the colour with two letters on it, as a group would have them. */
static int AddPicture(HIMAGELIST himl, int iPicture, HFONT hFont, COLORREF cr)
{
    HDC hdcScreen = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(hdcScreen);
    int cx = 0, cy = 0;
    int iAdded = -1;
    HBITMAP hbm;
    HGDIOBJ hbmOld, hFontOld;
    RECT rc;

    ImageList_GetIconSize(himl, &cx, &cy);
    hbm = CreateCompatibleBitmap(hdcScreen, cx, cy);
    ReleaseDC(NULL, hdcScreen);
    if (hdc != NULL && hbm != NULL)
    {
        hbmOld = SelectObject(hdc, hbm);
        hFontOld = SelectObject(hdc, hFont);
        SetRect(&rc, 0, 0, cx, cy);
        FillRect(hdc, &rc, Colors_TakeBrush(hdc, cr));
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, Colors_TextOn(cr));
        DrawTextW(hdc, L"Aa", -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        FrameRect(hdc, &rc, Colors_TakeBrush(hdc, RGB(128, 128, 128)));
        SelectObject(hdc, hFontOld);
        SelectObject(hdc, hbmOld);

        /* The line of the user's own may come again, with another colour. */
        if (iPicture >= ImageList_GetImageCount(himl))
            iAdded = ImageList_Add(himl, hbm, NULL);
        else if (ImageList_Replace(himl, iPicture, hbm, NULL))
            iAdded = iPicture;
    }
    if (hbm != NULL)
        DeleteObject(hbm);
    if (hdc != NULL)
        DeleteDC(hdc);
    return iAdded;
}

static void AddLine(HWND hwndList, int iLine, COLORREF cr, COLORREF crShown)
{
    WCHAR szName[128];
    LVITEMW lvi;

    ColorDlg_GetName(cr, szName, ARRAYSIZE(szName));
    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_TEXT | LVIF_IMAGE;
    lvi.iItem = iLine;
    lvi.pszText = szName;
    lvi.iImage = AddPicture(ListView_GetImageList(hwndList, LVSIL_SMALL), iLine,
        (HFONT)SendMessageW(hwndList, WM_GETFONT, 0, 0), crShown);
    SendMessageW(hwndList, LVM_INSERTITEMW, 0, (LPARAM)&lvi);
}

static void ShowOwn(HWND hwndList, COLORDATA *pData, COLORREF cr)
{
    if (pData->crOwn != CLR_DEFAULT)
        ListView_DeleteItem(hwndList, LINE_OWN);
    pData->crOwn = cr;
    AddLine(hwndList, LINE_OWN, cr, cr);
}

/* The line of a colour; one without a name gets one. */
static int GetLine(HWND hwndList, COLORDATA *pData, COLORREF cr)
{
    if (cr == CLR_DEFAULT)
        return LINE_DEFAULT;
    if (FindNamed(cr) >= 0)
        return 1 + FindNamed(cr);

    ShowOwn(hwndList, pData, cr);
    return LINE_OWN;
}

static void Fill(HWND hwndList, COLORDATA *pData)
{
    TEXTMETRICW tm;
    LVCOLUMNW lvc;
    HGDIOBJ hOld;
    HDC hdc = GetDC(hwndList);
    RECT rc;
    int cy;
    UINT i;

    hOld = SelectObject(hdc, (HFONT)SendMessageW(hwndList, WM_GETFONT, 0, 0));
    GetTextMetricsW(hdc, &tm);
    SelectObject(hdc, hOld);
    ReleaseDC(hwndList, hdc);

    cy = tm.tmHeight + 4;
    ListView_SetExtendedListViewStyle(hwndList, LVS_EX_FULLROWSELECT);
    ListView_SetImageList(hwndList, ImageList_Create(2 * cy, cy, ILC_COLOR24, LINE_OWN + 1, 1), LVSIL_SMALL);

    GetClientRect(hwndList, &rc);
    ZeroMemory(&lvc, sizeof(lvc));
    lvc.mask = LVCF_WIDTH;
    lvc.cx = rc.right - GetSystemMetrics(SM_CXVSCROLL);
    SendMessageW(hwndList, LVM_INSERTCOLUMNW, 0, (LPARAM)&lvc);

    AddLine(hwndList, LINE_DEFAULT, CLR_DEFAULT, pData->crDefault);
    for (i = 0; i < ARRAYSIZE(c_acrNamed); i++)
        AddLine(hwndList, 1 + (int)i, c_acrNamed[i], c_acrNamed[i]);
    A11y_SelectListItem(hwndList, GetLine(hwndList, pData, pData->cr));
}

static COLORREF GetChosen(HWND hwndList, const COLORDATA *pData)
{
    int iLine = ListView_GetNextItem(hwndList, -1, LVNI_FOCUSED);

    return iLine <= LINE_DEFAULT ? CLR_DEFAULT : iLine >= LINE_OWN ? pData->crOwn : c_acrNamed[iLine - 1];
}

/* Windows' dialog begins at the one that is chosen here. */
static void AskWindows(HWND hwndDlg, HWND hwndList, COLORDATA *pData)
{
    COLORREF cr = GetChosen(hwndList, pData);

    if (cr == CLR_DEFAULT)
        cr = pData->crDefault;
    if (!g_sysint.PickColor(hwndDlg, &cr))
        return;

    cr &= 0xFFFFFF;
    SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndList, TRUE);
    A11y_SelectListItem(hwndList, GetLine(hwndList, pData, cr));
}

/* The list lays the colour of a selection over the picture of the chosen line, which is the one to be seen as it is. */
static LRESULT DrawColor(const NMLVCUSTOMDRAW *pcd)
{
    HWND hwndList = pcd->nmcd.hdr.hwndFrom;
    LVITEMW lvi;
    RECT rc;

    if (pcd->nmcd.dwDrawStage == CDDS_PREPAINT)
        return CDRF_NOTIFYITEMDRAW;
    if (pcd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT)
        return CDRF_NOTIFYPOSTPAINT;
    if (pcd->nmcd.dwDrawStage != CDDS_ITEMPOSTPAINT)
        return CDRF_DODEFAULT;

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_IMAGE;
    lvi.iItem = (int)pcd->nmcd.dwItemSpec;
    if (SendMessageW(hwndList, LVM_GETITEMW, 0, (LPARAM)&lvi) &&
        ListView_GetItemRect(hwndList, lvi.iItem, &rc, LVIR_ICON))
        ImageList_Draw(ListView_GetImageList(hwndList, LVSIL_SMALL), lvi.iImage, pcd->nmcd.hdc, rc.left, rc.top,
            ILD_NORMAL);
    return CDRF_DODEFAULT;
}

static INT_PTR CALLBACK ColorDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    COLORDATA *pData = (COLORDATA *)GetWindowLongPtrW(hwndDlg, DWLP_USER);
    HWND hwndList = GetDlgItem(hwndDlg, IDC_COLORLIST);

    switch (uMsg)
    {
    case WM_INITDIALOG:
        if (pData != NULL)
            return TRUE;        /* not from Windows */
        SetWindowLongPtrW(hwndDlg, DWLP_USER, lParam);
        pData = (COLORDATA *)lParam;
        SetWindowTextW(hwndDlg, pData->pszTitle);
        Fill(hwndList, pData);
        return TRUE;

    case WM_NOTIFY:
        if (((const NMHDR *)lParam)->hwndFrom != hwndList)
            break;
        if (((const NMHDR *)lParam)->code == LVN_ITEMACTIVATE)
            PostMessageW(hwndDlg, WM_COMMAND, IDOK, 0);
        else if (((const NMHDR *)lParam)->code == NM_CUSTOMDRAW)
        {
            SetWindowLongPtrW(hwndDlg, DWLP_MSGRESULT, (LONG_PTR)DrawColor((const NMLVCUSTOMDRAW *)lParam));
            return TRUE;
        }
        break;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDC_OTHERCOLOR:
            AskWindows(hwndDlg, hwndList, pData);
            return TRUE;

        case IDOK:
            pData->cr = GetChosen(hwndList, pData);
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

BOOL ColorDlg_Ask(HWND hwndOwner, const WCHAR *pszTitle, COLORREF crDefault, COLORREF *pcr)
{
    COLORDATA data;

    data.pszTitle = pszTitle;
    data.crDefault = crDefault;
    data.cr = *pcr;
    data.crOwn = CLR_DEFAULT;
    if (DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_COLOR), hwndOwner, ColorDlgProc, (LPARAM)&data) != TRUE)
        return FALSE;

    *pcr = data.cr;
    return TRUE;
}
