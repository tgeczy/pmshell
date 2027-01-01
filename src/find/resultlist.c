/*
 * RESULTLIST.C
 *   The list in the window of search results.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "resultlist.h"
#include "a11y.h"
#include "dpi.h"
#include "setfind.h"

#define LINE_GAP    6       /* left and right of the words of a line between, and of the stroke after them */

static HIMAGELIST GetSmallImages(void)
{
    SHFILEINFOW sfi;

    return (HIMAGELIST)SHGetFileInfoW(L".lnk", FILE_ATTRIBUTE_NORMAL, &sfi, sizeof(sfi),
        SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES);
}

HWND ResultList_Create(HWND hwndGroup, const WCHAR *pszName)
{
    LVCOLUMNW lvc;
    HWND hwndList;
    RECT rc;

    GetClientRect(hwndGroup, &rc);
    hwndList = CreateWindowExW(0, WC_LISTVIEWW, pszName,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP |
        LVS_REPORT | LVS_NOCOLUMNHEADER | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS,
        0, 0, rc.right, rc.bottom, hwndGroup, (HMENU)(UINT_PTR)IDC_GROUPLIST, g_hInst, NULL);
    if (hwndList == NULL)
        return NULL;

    ListView_SetExtendedListViewStyle(hwndList, LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP | LVS_EX_FULLROWSELECT);
    ListView_SetImageList(hwndList, GetSmallImages(), LVSIL_SMALL);

    lvc.mask = LVCF_WIDTH;
    lvc.cx = rc.right;
    SendMessageW(hwndList, LVM_INSERTCOLUMNW, 0, (LPARAM)&lvc);
    A11y_SetName(hwndList, pszName);
    return hwndList;
}

void ResultList_Fit(HWND hwndList)
{
    RECT rc;

    /* Without the scroll bar, if there is one by now. */
    GetClientRect(hwndList, &rc);
    if (ListView_GetColumnWidth(hwndList, 0) != rc.right)
        ListView_SetColumnWidth(hwndList, 0, rc.right);
}

int ResultList_GetIcon(const PMITEM *pi)
{
    if (pi->nKind == ITEM_SETTING)
        return SetFind_GetIcon(pi->pszPath);
    return pi->nKind == ITEM_LINE ? 0 : -1;
}

/* ---- Drawing ---- */

/* In bold, with a stroke after it up to the edge. */
static void DrawLine(HDC hdc, HWND hwndList, int iItem, const PMITEM *pi)
{
    BOOL fSelected = ListView_GetItemState(hwndList, iItem, LVIS_SELECTED) != 0;
    HFONT hFont = (HFONT)SendMessageW(hwndList, WM_GETFONT, 0, 0);
    HFONT hFontBold = NULL;
    int cxGap = Dpi_Scale(LINE_GAP);
    LOGFONTW lf;
    HGDIOBJ hOld;
    RECT rc, rcText, rcStroke;

    if (!ListView_GetItemRect(hwndList, iItem, &rc, LVIR_BOUNDS))
        return;

    if (GetObjectW(hFont, sizeof(lf), &lf) == sizeof(lf))
    {
        lf.lfWeight = FW_BOLD;
        hFontBold = CreateFontIndirectW(&lf);
    }
    hOld = SelectObject(hdc, hFontBold != NULL ? hFontBold : hFont);

    FillRect(hdc, &rc, GetSysColorBrush(fSelected ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    SetTextColor(hdc, GetSysColor(fSelected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    SetBkMode(hdc, TRANSPARENT);

    rcText = rc;
    rcText.left += cxGap;
    rcText.right = max(rcText.left, rc.right - cxGap);
    rcStroke = rcText;
    DrawTextW(hdc, pi->pszName, -1, &rcStroke, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
    DrawTextW(hdc, pi->pszName, -1, &rcText, DT_SINGLELINE | DT_NOPREFIX | DT_VCENTER | DT_END_ELLIPSIS);

    rcStroke.left = rcStroke.right + cxGap;
    rcStroke.right = rcText.right;
    rcStroke.top = (rc.top + rc.bottom) / 2;
    rcStroke.bottom = rcStroke.top + Dpi_Scale(1);
    if (rcStroke.left < rcStroke.right)
        FillRect(hdc, &rcStroke, GetSysColorBrush(fSelected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));

    if (GetFocus() == hwndList && ListView_GetItemState(hwndList, iItem, LVIS_FOCUSED) != 0 &&
        !(SendMessageW(hwndList, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS))
    {
        SetTextColor(hdc, GetSysColor(COLOR_WINDOWTEXT));
        SetBkColor(hdc, GetSysColor(COLOR_WINDOW));
        DrawFocusRect(hdc, &rc);
    }

    SelectObject(hdc, hOld);
    if (hFontBold != NULL)
        DeleteObject(hFontBold);
}

LRESULT ResultList_Draw(NMLVCUSTOMDRAW *pcd, const PMGROUP *pg)
{
    UINT iItem = (UINT)pcd->nmcd.dwItemSpec;

    if (pcd->nmcd.dwDrawStage == CDDS_PREPAINT)
        return CDRF_NOTIFYITEMDRAW;
    if (pcd->nmcd.dwDrawStage != CDDS_ITEMPREPAINT || iItem >= pg->cItems)
        return CDRF_DODEFAULT;

    if (pg->pItems[iItem].nKind != ITEM_LINE)
    {
        if (ListView_GetItemState(pcd->nmcd.hdr.hwndFrom, iItem, LVIS_SELECTED) == 0)
            return CDRF_DODEFAULT;

        /* In the same colours while the keyboard is in the Find box: it is the one Enter starts there. */
        pcd->nmcd.uItemState &= ~(UINT)CDIS_SELECTED;
        pcd->clrText = GetSysColor(COLOR_HIGHLIGHTTEXT);
        pcd->clrTextBk = GetSysColor(COLOR_HIGHLIGHT);
        return CDRF_NEWFONT;
    }

    DrawLine(pcd->nmcd.hdc, pcd->nmcd.hdr.hwndFrom, (int)iItem, &pg->pItems[iItem]);
    return CDRF_SKIPDEFAULT;
}

/* ---- The keyboard ---- */

void ResultList_OnKey(HWND hwndList, UINT vkKey)
{
    int iItem = ListView_GetNextItem(hwndList, -1, LVNI_FOCUSED);

    if (vkKey == VK_LEFT && iItem > 0)
        A11y_SelectListItem(hwndList, iItem - 1);
    else if (vkKey == VK_RIGHT && iItem >= 0 && iItem + 1 < ListView_GetItemCount(hwndList))
        A11y_SelectListItem(hwndList, iItem + 1);
}
