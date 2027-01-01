/*
 * LINELIST.C
 *   A list of lines in a dialog, which can be filled again while it is open.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "linelist.h"
#include "a11y.h"
#include "util.h"

#define LINE_CCH    700

void LineList_Init(HWND hwndList, const int acxPercent[LINE_COLUMNS])
{
    LVCOLUMNW lvc;
    RECT rc;
    int i;

    ListView_SetExtendedListViewStyle(hwndList, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);

    GetClientRect(hwndList, &rc);
    ZeroMemory(&lvc, sizeof(lvc));
    lvc.mask = LVCF_WIDTH;
    for (i = 0; i < LINE_COLUMNS && acxPercent[i] > 0; i++)
    {
        lvc.cx = MulDiv(rc.right - GetSystemMetrics(SM_CXVSCROLL), acxPercent[i], 100);
        SendMessageW(hwndList, LVM_INSERTCOLUMNW, (WPARAM)i, (LPARAM)&lvc);
    }
}

static DWORD_PTR GetId(HWND hwndList, int iLine)
{
    LVITEMW lvi;

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_PARAM;
    lvi.iItem = iLine;
    return iLine >= 0 && SendMessageW(hwndList, LVM_GETITEMW, 0, (LPARAM)&lvi) ? (DWORD_PTR)lvi.lParam : 0;
}

/* The one with the focus: a click beside the lines takes the selection away, but not that. */
static int GetChosenLine(HWND hwndList)
{
    return ListView_GetNextItem(hwndList, -1, LVNI_FOCUSED);
}

DWORD_PTR LineList_GetChosen(HWND hwndList)
{
    return GetId(hwndList, GetChosenLine(hwndList));
}

void LineList_Begin(LINEFILL *pf, HWND hwndList, BOOL fQuiet)
{
    pf->hwndList = hwndList;
    pf->iNext = 0;
    pf->iChosen = GetChosenLine(hwndList);
    pf->idChosen = GetId(hwndList, pf->iChosen);
    pf->fQuiet = fQuiet;
    pf->fMoved = FALSE;
}

void LineList_Want(LINEFILL *pf, DWORD_PTR id, int iElse)
{
    pf->idChosen = id;
    pf->iChosen = iElse;
}

static void SetText(HWND hwndList, int iLine, int iColumn, const WCHAR *pszText)
{
    WCHAR szNow[LINE_CCH] = L"";
    LVITEMW lvi;

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.iSubItem = iColumn;
    lvi.pszText = szNow;
    lvi.cchTextMax = ARRAYSIZE(szNow);
    SendMessageW(hwndList, LVM_GETITEMTEXTW, (WPARAM)iLine, (LPARAM)&lvi);

    /* It is read out if it is set, and the picture would flicker. */
    if (lstrcmpW(lvi.pszText, pszText) == 0)
        return;

    lvi.pszText = (WCHAR *)pszText;
    SendMessageW(hwndList, LVM_SETITEMTEXTW, (WPARAM)iLine, (LPARAM)&lvi);
}

static int FindId(HWND hwndList, int iFrom, DWORD_PTR id)
{
    int cLines = ListView_GetItemCount(hwndList);
    int i;

    for (i = iFrom; i < cLines; i++)
    {
        if (GetId(hwndList, i) == id)
            return i;
    }

    return -1;
}

/* If there is a line with this id, those before it have gone, and it is the next one. */
static BOOL BringUp(LINEFILL *pf, DWORD_PTR id)
{
    int iLine = FindId(pf->hwndList, pf->iNext, id);
    int iChosen = GetChosenLine(pf->hwndList);
    int i;

    /* It has come past the user, who must not lose their line for it: it is taken out, and put in again. */
    if (iChosen >= pf->iNext && iChosen < iLine)
    {
        ListView_DeleteItem(pf->hwndList, iLine);
        pf->fMoved = TRUE;
        return FALSE;
    }

    for (i = pf->iNext; i < iLine; i++)
    {
        ListView_DeleteItem(pf->hwndList, pf->iNext);
        pf->fMoved = TRUE;
    }

    return iLine >= 0;
}

void LineList_InitPictures(HWND hwndList, LINEPICTURES *pPictures)
{
    pPictures->himl = ImageList_Create(GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
        ILC_COLOR32 | ILC_MASK, 16, 16);
    pPictures->cPictures = 0;

    /* The list destroys it in the end. */
    ListView_SetImageList(hwndList, pPictures->himl, LVSIL_SMALL);
}

void LineList_ForgetPictures(LINEPICTURES *pPictures)
{
    ImageList_RemoveAll(pPictures->himl);
    pPictures->cPictures = 0;
}

void LineList_SetPicture(LINEFILL *pf, LINEPICTURES *pPictures, DWORD_PTR id, HICON hIcon)
{
    int iLine = pf->iNext - 1;
    LVITEMW lvi;
    UINT i = 0;

    while (i < pPictures->cPictures && pPictures->aid[i] != id)
        i++;

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_IMAGE;
    lvi.iItem = iLine;
    SendMessageW(pf->hwndList, LVM_GETITEMW, 0, (LPARAM)&lvi);

    if (hIcon == NULL || i == LINE_PICTURES)
    {
        i = (UINT)I_IMAGENONE;
    }
    else if (i == pPictures->cPictures || pPictures->ahIcon[i] != hIcon)
    {
        if (ImageList_ReplaceIcon(pPictures->himl, i == pPictures->cPictures ? -1 : (int)i, hIcon) < 0)
            return;
        pPictures->cPictures = max(pPictures->cPictures, i + 1);
        pPictures->aid[i] = id;
        pPictures->ahIcon[i] = hIcon;
        ListView_RedrawItems(pf->hwndList, iLine, iLine);
    }

    if (lvi.iImage == (int)i)
        return;
    lvi.iImage = (int)i;
    SendMessageW(pf->hwndList, LVM_SETITEMW, 0, (LPARAM)&lvi);
}

void LineList_Keep(LINEFILL *pf, DWORD_PTR id)
{
    int iLine = FindId(pf->hwndList, pf->iNext, id);

    /* Not by BringUp, which may take it out for LineList_Add to put in again. What comes before it is gone. */
    if (iLine < 0)
        return;

    for (; iLine > pf->iNext; iLine--)
    {
        ListView_DeleteItem(pf->hwndList, pf->iNext);
        pf->fMoved = TRUE;
    }
    pf->iNext++;
}

void LineList_TakeKeyboard(HWND hwndList)
{
    HWND hwndDlg = GetParent(hwndList);
    HWND hwndFocus = GetFocus();

    if (hwndFocus != NULL && IsChild(hwndDlg, hwndFocus) && hwndFocus != hwndList &&
        hwndFocus != GetDlgItem(hwndDlg, IDOK) && hwndFocus != GetDlgItem(hwndDlg, IDCANCEL))
        SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndList, TRUE);
}

void LineList_Add(LINEFILL *pf, DWORD_PTR id, const WCHAR *pszFirst, const WCHAR *pszSecond, const WCHAR *pszThird)
{
    BOOL fThere = BringUp(pf, id);
    LVITEMW lvi;

    if (!fThere)
    {
        ZeroMemory(&lvi, sizeof(lvi));
        lvi.mask = LVIF_TEXT | LVIF_PARAM;
        lvi.iItem = pf->iNext;
        lvi.pszText = (WCHAR *)pszFirst;
        lvi.lParam = (LPARAM)id;
        SendMessageW(pf->hwndList, LVM_INSERTITEMW, 0, (LPARAM)&lvi);
        pf->fMoved = TRUE;
    }

    if (!fThere || !pf->fQuiet || id != pf->idChosen)
    {
        SetText(pf->hwndList, pf->iNext, 0, pszFirst);
        if (pszSecond != NULL)
            SetText(pf->hwndList, pf->iNext, 1, pszSecond);
        if (pszThird != NULL)
            SetText(pf->hwndList, pf->iNext, 2, pszThird);
    }

    pf->iNext++;
}

BOOL LineList_End(LINEFILL *pf)
{
    int iLine;

    while (ListView_GetItemCount(pf->hwndList) > pf->iNext)
    {
        ListView_DeleteItem(pf->hwndList, pf->iNext);
        pf->fMoved = TRUE;
    }

    if (!pf->fMoved)
        return FALSE;

    /* Where the line was that is gone, there is the next one now. */
    iLine = pf->iChosen >= 0 ? FindId(pf->hwndList, 0, pf->idChosen) : -1;
    if (iLine >= 0 && iLine == GetChosenLine(pf->hwndList))
    {
        ListView_EnsureVisible(pf->hwndList, iLine, FALSE);
        return FALSE;
    }

    A11y_SelectListItem(pf->hwndList, iLine >= 0 ? iLine : pf->iChosen);
    return iLine < 0;
}

BOOL LineList_IsNewChoice(const NMHDR *pnm)
{
    const NMLISTVIEW *plv = (const NMLISTVIEW *)pnm;

    return pnm->code == LVN_ITEMCHANGED && (plv->uNewState & ~plv->uOldState & LVIS_FOCUSED) != 0;
}

BOOL LineList_IsDoubleClick(const NMHDR *pnm)
{
    return pnm->code == NM_DBLCLK && ((const NMITEMACTIVATE *)pnm)->iItem >= 0;
}
