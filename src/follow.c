/*
 * FOLLOW.C
 *   The groups follow the disk.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "follow.h"
#include "a11y.h"
#include "desktop.h"
#include "diskwatch.h"
#include "group.h"
#include "itemops.h"
#include "model.h"
#include "search.h"
#include "shortcutkeys.h"
#include "startmenu.h"
#include "sysint.h"
#include "util.h"
#include "workspace.h"

#define IDT_FOLLOW  41
#define AGAIN_MS    2000

static BOOL s_fGroupsWait;      /* groups have come or gone, and are not shown yet */

void Follow_Start(void)
{
    WCHAR aszFolders[DISKWATCH_MAX][MAX_PATH];
    const WCHAR *apsz[DISKWATCH_MAX];
    UINT i;

    StartMenu_GetRoot(FALSE, aszFolders[0], MAX_PATH);
    StartMenu_GetRoot(TRUE, aszFolders[1], MAX_PATH);
    Desktop_GetFolder(FALSE, aszFolders[2], MAX_PATH);
    Desktop_GetFolder(TRUE, aszFolders[3], MAX_PATH);
    for (i = 0; i < DISKWATCH_MAX; i++)
        apsz[i] = aszFolders[i];

    g_sysint.WatchDisk(apsz, DISKWATCH_MAX, 2);
}

static BOOL IsFromDisk(const PMGROUP *pg)
{
    return !pg->fDesktop && !pg->fApps && !pg->fResults;
}

static BOOL HasSameGroups(const PMMODEL *pmNow)
{
    UINT cOurs = 0;
    UINT i;

    for (i = 0; i < g_model.cGroups; i++)
    {
        const PMGROUP *pgNow;

        if (!IsFromDisk(g_model.ppGroups[i]))
            continue;

        cOurs++;
        pgNow = Model_FindGroup(pmNow, g_model.ppGroups[i]->pszRel);
        if (pgNow == NULL || lstrcmpW(pgNow->pszName, g_model.ppGroups[i]->pszName) != 0)
            return FALSE;
    }

    return cOurs == pmNow->cGroups;
}

/* Shows a group with other items, on the same one if it is still there. */
static void Replace(PMGROUP *pg, PMGROUP *pgNow)
{
    WCHAR szChosen[MAX_PATH] = L"";
    int iItem = GroupWnd_GetChosen(pg);

    if (iItem >= 0 && (UINT)iItem < pg->cItems)
        Str_Copy(szChosen, ARRAYSIZE(szChosen), pg->pItems[iItem].pszPath);

    Model_SwapItems(pg, pgNow);
    GroupWnd_Refresh(pg);

    iItem = Model_FindItemByPath(pg, szChosen);
    if (iItem >= 0)
    {
        pg->iChosen = iItem;
        if (pg->fPopulated)
            A11y_SelectListItem(pg->hwndList, iItem);
    }
}

static void Update(void)
{
    PMMODEL now;
    BOOL fChanged = FALSE;
    UINT i;

    ZeroMemory(&now, sizeof(now));
    StartMenu_Scan(&now);
    s_fGroupsWait = !HasSameGroups(&now);

    /* All the windows are made anew for that, which nobody is to hear. */
    if (s_fGroupsWait && GetFocus() == NULL && !Search_HasResults())
    {
        s_fGroupsWait = FALSE;
        Model_Free(&now);
        Workspace_Reload(NULL, FALSE);

        /* A new window takes the keyboard, and it was not here. */
        SetFocus(NULL);
        return;
    }

    for (i = 0; i < now.cGroups; i++)
    {
        PMGROUP *pg = Model_FindGroup(&g_model, now.ppGroups[i]->pszRel);

        if (pg == NULL || Model_HasSameItems(pg, now.ppGroups[i]))
            continue;

        Replace(pg, now.ppGroups[i]);
        fChanged = TRUE;
    }

    Model_Free(&now);
    if (fChanged)
        Search_Update();

    Items_UpdateDesktop();

    /* Also when a shortcut has got another key and nothing else. */
    ShortcutKeys_Update();
}

void Follow_OnChange(BOOL fBusy)
{
    if (fBusy)
    {
        SetTimer(g_hwndFrame, IDT_FOLLOW, AGAIN_MS, NULL);
        return;
    }

    KillTimer(g_hwndFrame, IDT_FOLLOW);
    Update();
}

void Follow_OnLeave(void)
{
    if (s_fGroupsWait)
        PostMessageW(g_hwndFrame, WM_DISKCHANGED, 0, 0);
}

BOOL Follow_OnTimer(UINT_PTR idTimer)
{
    if (idTimer != IDT_FOLLOW)
        return FALSE;

    PostMessageW(g_hwndFrame, WM_DISKCHANGED, 0, 0);
    return TRUE;
}
