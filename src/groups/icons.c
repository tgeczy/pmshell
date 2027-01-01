/*
 * ICONS.C
 *   The minimized groups, which lie in the workspace as icons.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "icons.h"
#include "dpi.h"
#include "grouporder.h"
#include "settings.h"
#include "util.h"
#include "workspace.h"

static BOOL IsIcon(const PMGROUP *pg)
{
    return pg->hwnd != NULL && IsIconic(pg->hwnd);
}

/* TRUE if the group at this place in the order has a place in the workspace too. */
static BOOL HasPlace(const PMGROUP *pg, int iPlace, const PMGROUP *pgCurrent)
{
    return iPlace < g_settings.nMenuGroups || pg == pgCurrent;
}

/* ---- Where they lie ---- */

/* Counted from the bottom left to the right, then the row above, as Windows itself does it. */
static void PlaceIcon(HWND hwnd, int iPlace, const RECT *prcClient)
{
    int cxStep = Dpi_Metric(SM_CXMINSPACING);
    int cyStep = Dpi_Metric(SM_CYMINSPACING);
    int cInRow = max(1, prcClient->right / cxStep);
    POINT pt;
    RECT rc;

    pt.x = (iPlace % cInRow) * cxStep;
    pt.y = prcClient->bottom - (iPlace / cInRow + 1) * cyStep;

    GetWindowRect(hwnd, &rc);
    MapWindowPoints(NULL, g_hwndMDI, (POINT *)&rc, 2);

    if (rc.left != pt.x || rc.top != pt.y || !IsWindowVisible(hwnd))
        SetWindowPos(hwnd, NULL, pt.x, pt.y, 0, 0,
            SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
}

void Icons_Update(void)
{
    PMGROUP **ppGroups = GroupOrder_Make();
    PMGROUP *pgCurrent = Workspace_GetActive();
    int cPlaces = min(g_settings.nMenuGroups, (int)g_model.cGroups);
    RECT rcClient;
    int i;

    if (ppGroups == NULL)
        return;

    GetClientRect(g_hwndMDI, &rcClient);

    for (i = 0; i < (int)g_model.cGroups; i++)
    {
        PMGROUP *pg = ppGroups[i];

        if (!IsIcon(pg))
            continue;

        if (HasPlace(pg, i, pgCurrent))
            PlaceIcon(pg->hwnd, min(i, cPlaces), &rcClient);
        else if (IsWindowVisible(pg->hwnd))
            ShowWindow(pg->hwnd, SW_HIDE);
    }

    /* The search results are no group, but can be put away like one. */
    if (pgCurrent != NULL && pgCurrent->fResults && IsIcon(pgCurrent))
        PlaceIcon(pgCurrent->hwnd, cPlaces, &rcClient);

    Mem_Free(ppGroups);
}

void Icons_UpdateSoon(void)
{
    PostMessageW(g_hwndFrame, WM_UPDATEICONS, 0, 0);
}

/* ---- The keys ---- */

/* The first icon from iPlace on, in steps of nStep; with none left, the user stays. */
static void GoToIcon(PMGROUP **ppGroups, const PMGROUP *pgCurrent, int iPlace, int nStep)
{
    for (; iPlace >= 0 && iPlace < (int)g_model.cGroups; iPlace += nStep)
    {
        PMGROUP *pg = ppGroups[iPlace];

        if (IsIcon(pg) && HasPlace(pg, iPlace, pgCurrent))
        {
            SendMessageW(g_hwndMDI, WM_MDIACTIVATE, (WPARAM)pg->hwnd, 0);
            return;
        }
    }
}

/* The next icon after iFrom, going round, whose name begins with the letter. */
static BOOL GoToLetter(PMGROUP **ppGroups, const PMGROUP *pgCurrent, int iFrom, WCHAR chLetter)
{
    int cGroups = (int)g_model.cGroups;
    WCHAR szLetter[2];
    int iStep;

    szLetter[0] = chLetter;
    szLetter[1] = L'\0';

    for (iStep = 1; iStep <= cGroups; iStep++)
    {
        int iPlace = (iFrom + iStep) % cGroups;
        const PMGROUP *pg = ppGroups[iPlace];

        if (IsIcon(pg) && HasPlace(pg, iPlace, pgCurrent) && StrCmpNIW(pg->pszName, szLetter, 1) == 0)
        {
            GoToIcon(ppGroups, pgCurrent, iPlace, 1);
            return TRUE;
        }
    }

    return FALSE;
}

static BOOL OnKey(PMGROUP **ppGroups, const PMGROUP *pgCurrent, int iCurrent, UINT vkKey)
{
    switch (vkKey)
    {
    case VK_RIGHT:
    case VK_DOWN:
        GoToIcon(ppGroups, pgCurrent, iCurrent + 1, 1);
        return TRUE;

    case VK_LEFT:
    case VK_UP:
        GoToIcon(ppGroups, pgCurrent, iCurrent - 1, -1);
        return TRUE;

    case VK_HOME:
        GoToIcon(ppGroups, pgCurrent, 0, 1);
        return TRUE;

    case VK_END:
        GoToIcon(ppGroups, pgCurrent, (int)g_model.cGroups - 1, -1);
        return TRUE;
    }

    return FALSE;
}

/* The place of the current group in the order; -1 for the search results, so that the first group is next. */
static int FindPlace(PMGROUP **ppGroups, const PMGROUP *pgCurrent)
{
    int i;

    for (i = (int)g_model.cGroups - 1; i >= 0 && ppGroups[i] != pgCurrent; i--)
        ;

    return i;
}

BOOL Icons_Step(BOOL fBack)
{
    PMGROUP **ppGroups = GroupOrder_Make();
    PMGROUP *pgCurrent = Workspace_GetActive();
    int cGroups = (int)g_model.cGroups;
    int iCurrent, iStep;
    BOOL fFound = FALSE;

    if (ppGroups == NULL)
        return FALSE;

    /* From an open group to the first name, or the last; from a name to the one beside it. */
    iCurrent = pgCurrent != NULL && IsIcon(pgCurrent) ? FindPlace(ppGroups, pgCurrent) : -1;
    if (iCurrent < 0 && fBack)
        iCurrent = 0;

    for (iStep = 1; iStep <= cGroups && !fFound; iStep++)
    {
        int iPlace = (iCurrent + (fBack ? cGroups - iStep : iStep)) % cGroups;
        PMGROUP *pg = ppGroups[iPlace];

        if (pg != pgCurrent && IsIcon(pg) && HasPlace(pg, iPlace, pgCurrent))
        {
            SendMessageW(g_hwndMDI, WM_MDIACTIVATE, (WPARAM)pg->hwnd, 0);
            fFound = TRUE;
        }
    }

    Mem_Free(ppGroups);
    return fFound;
}

BOOL Icons_PreTranslate(const MSG *pmsg)
{
    const PMGROUP *pgCurrent;
    PMGROUP **ppGroups;
    int iCurrent;
    BOOL fDone = FALSE;

    if (pmsg->hwnd != g_hwndMDI || g_model.cGroups == 0)
        return FALSE;

    if (pmsg->message != WM_CHAR &&
        (pmsg->message != WM_KEYDOWN || GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0))
        return FALSE;

    ppGroups = GroupOrder_Make();
    if (ppGroups == NULL)
        return FALSE;

    pgCurrent = Workspace_GetActive();
    iCurrent = FindPlace(ppGroups, pgCurrent);

    if (pmsg->message == WM_KEYDOWN)
        fDone = OnKey(ppGroups, pgCurrent, iCurrent, (UINT)pmsg->wParam);
    else if (pmsg->wParam > L' ')
        fDone = GoToLetter(ppGroups, pgCurrent, iCurrent, (WCHAR)pmsg->wParam);

    Mem_Free(ppGroups);
    return fDone;
}
