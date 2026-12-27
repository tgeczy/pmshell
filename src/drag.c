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
#include "group.h"
#include "itemops.h"
#include "model.h"
#include "search.h"

static HWND    s_hwndFrom;      /* the group window that has the mouse, or NULL */
static HCURSOR s_hcurItem;

static HCURSOR MakeCursor(HWND hwndList, int iItem)
{
    HCURSOR hcur = NULL;
    ICONINFO ii;
    LVITEMW lvi;
    HICON hicon;

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_IMAGE;
    lvi.iItem = iItem;
    if (!ListView_GetItem(hwndList, &lvi))
        return NULL;

    hicon = ImageList_GetIcon(ListView_GetImageList(hwndList, LVSIL_NORMAL), lvi.iImage, ILD_NORMAL);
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
    PMGROUP *pg;

    while (hwnd != NULL && GetParent(hwnd) != g_hwndMDI)
        hwnd = GetParent(hwnd);

    if (hwnd == NULL || hwnd == s_hwndFrom)
        return NULL;

    pg = GroupWnd_FromWindow(hwnd);
    return pg != NULL && !pg->fApps && !pg->fResults ? pg : NULL;
}

BOOL Drag_OnMessage(HWND hwndGroup, UINT uMsg, LPARAM lParam)
{
    PMGROUP *pgTarget;
    POINT pt;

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
    if (pgTarget != NULL)
        Items_MoveOrCopyTo(g_hwndFrame, pgTarget, GetKeyState(VK_CONTROL) >= 0);
    return TRUE;
}
