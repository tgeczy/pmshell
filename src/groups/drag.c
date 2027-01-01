/*
 * DRAG.C
 *   Drags an item from one group to another. The pointer is the item's own
 *   icon, as in Program Manager, and the No sign where it cannot go.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "drag.h"
#include "frame.h"
#include "group.h"
#include "icons.h"
#include "itemops.h"
#include "model.h"
#include "search.h"
#include "util.h"
#include "workspace.h"

static HWND    s_hwndFrom;      /* the group window that has the mouse, or NULL */
static HCURSOR s_hcurItem;
static WCHAR   s_szItem[MAX_PATH];  /* the path of what is dragged */

static HCURSOR MakeCursor(HWND hwndList, int iItem)
{
    HCURSOR hcur = NULL;
    ICONINFO ii;
    LVITEMW lvi;
    HIMAGELIST himl;
    HICON hicon;

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_IMAGE;
    lvi.iItem = iItem;
    if (!ListView_GetItem(hwndList, &lvi))
        return NULL;

    /* The results of a search have only small ones. */
    himl = ListView_GetImageList(hwndList, LVSIL_NORMAL);
    if (himl == NULL)
        himl = ListView_GetImageList(hwndList, LVSIL_SMALL);
    hicon = ImageList_GetIcon(himl, lvi.iImage, ILD_NORMAL);
    if (hicon != NULL && GetIconInfo(hicon, &ii))
    {
        ii.fIcon = FALSE;
        hcur = (HCURSOR)CreateIconIndirect(&ii);
        DeleteObject(ii.hbmColor);
        DeleteObject(ii.hbmMask);
    }
    if (hicon != NULL)
        DestroyIcon(hicon);
    return hcur;
}

void Drag_Begin(HWND hwndGroup, HWND hwndList, int iItem)
{
    PMGROUP *pg = GroupWnd_FromWindow(hwndGroup);

    s_szItem[0] = L'\0';
    if (pg != NULL && iItem >= 0 && (UINT)iItem < pg->cItems)
        Str_Copy(s_szItem, ARRAYSIZE(s_szItem), pg->pItems[iItem].pszPath);
    s_hcurItem = MakeCursor(hwndList, iItem);
    s_hwndFrom = hwndGroup;
    SetCapture(hwndGroup);
}

BOOL Drag_IsOn(void)
{
    return s_hwndFrom != NULL;
}

static void End(void)
{
    HWND hwndFrom = s_hwndFrom;

    s_hwndFrom = NULL;
    if (GetCapture() == hwndFrom)
        ReleaseCapture();
    SetCursor(LoadCursorW(NULL, IDC_ARROW));
    if (s_hcurItem != NULL)
        DestroyCursor(s_hcurItem);
    s_hcurItem = NULL;
}

void Drag_Cancel(void)
{
    if (s_hwndFrom != NULL)
        End();
}

/* The group under this point that takes items, or NULL. */
static PMGROUP *FindTarget(POINT pt)
{
    HWND hwnd = WindowFromPoint(pt);
    PMGROUP *pg = Icons_FromPoint(pt);

    while (hwnd != NULL && GetParent(hwnd) != g_hwndMDI)
        hwnd = GetParent(hwnd);

    if (pg == NULL && hwnd != NULL && hwnd != s_hwndFrom)
        pg = GroupWnd_FromWindow(hwnd);
    return pg != NULL && !pg->fApps && !pg->fResults ? pg : NULL;
}

BOOL Drag_OnMessage(HWND hwndGroup, UINT uMsg, LPARAM lParam)
{
    PMGROUP *pgTarget;
    PMGROUP *pg;
    POINT pt;
    int iItem;

    if (s_hwndFrom == NULL || hwndGroup != s_hwndFrom)
        return FALSE;

    if (uMsg == WM_CAPTURECHANGED)
    {
        End();
        return TRUE;
    }

    pt.x = GET_X_LPARAM(lParam);
    pt.y = GET_Y_LPARAM(lParam);
    ClientToScreen(hwndGroup, &pt);
    pgTarget = FindTarget(pt);

    if (uMsg == WM_MOUSEMOVE)
    {
        SetCursor(pgTarget == NULL ? LoadCursorW(NULL, IDC_NO) :
            s_hcurItem != NULL ? s_hcurItem : LoadCursorW(NULL, IDC_ARROW));
        return TRUE;
    }

    End();

    /* The item that was taken, whatever is chosen by now. If it is gone, so is the reason to move anything. */
    pg = GroupWnd_FromWindow(hwndGroup);
    iItem = pg != NULL ? Model_FindItemByPath(pg, s_szItem) : -1;
    if (pgTarget == NULL || iItem < 0)
        return TRUE;
    if (iItem != GroupWnd_GetSelection(pg))
        GroupWnd_Select(pg, iItem);
    if (pg == Workspace_GetActive())
    {
        Frame_Hold(TRUE);
        Items_MoveOrCopyTo(g_hwndFrame, pgTarget, GetKeyState(VK_CONTROL) >= 0);
        Frame_Hold(FALSE);
    }
    return TRUE;
}
