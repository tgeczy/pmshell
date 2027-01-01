/*
 * WORKSPACE.C
 *   All the group windows together.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "workspace.h"
#include "apps.h"
#include "desktop.h"
#include "a11y.h"
#include "group.h"
#include "grouporder.h"
#include "icons.h"
#include "itemops.h"
#include "search.h"
#include "settings.h"
#include "shortcutkeys.h"
#include "startmenu.h"
#include "util.h"
#include "workspaces.h"

/* The folder of the group of programs that was current last; a group itself does not outlive a reload. */
static WCHAR s_szPrograms[MAX_PATH];

/* The group to make current: the named one, else the first open one. */
static PMGROUP *ChooseActive(const WCHAR *pszRel)
{
    PMGROUP *pg = pszRel ? Model_FindGroup(&g_model, pszRel) : NULL;
    UINT i;

    for (i = 0; pg == NULL && i < g_model.cGroups; i++)
    {
        if (g_model.ppGroups[i]->nState != GS_MINIMIZED)
            pg = g_model.ppGroups[i];
    }

    if (pg == NULL && g_model.cGroups > 0)
        pg = g_model.ppGroups[0];

    return pg;
}

/* Makes a window for every group of the model. */
static void CreateWindows(const WCHAR *pszActiveRel, BOOL fOpenActive)
{
    PMGROUP *pgActive;
    UINT i;

    SendMessageW(g_hwndMDI, WM_SETREDRAW, FALSE, 0);

    for (i = 0; i < g_model.cGroups; i++)
    {
        PMGROUP *pg = g_model.ppGroups[i];

        GroupWnd_Create(pg, pg->nState == GS_MINIMIZED);
    }

    pgActive = ChooseActive(pszActiveRel);
    if (pgActive != NULL && pgActive->hwnd != NULL)
    {
        SendMessageW(g_hwndMDI, WM_MDIACTIVATE, (WPARAM)pgActive->hwnd, 0);

        if (fOpenActive && IsIconic(pgActive->hwnd))
            SendMessageW(g_hwndMDI, WM_MDIRESTORE, (WPARAM)pgActive->hwnd, 0);

        /* Only one MDI child can be maximized, and it is the current one. */
        if (pgActive->nState == GS_MAXIMIZED)
            SendMessageW(g_hwndMDI, WM_MDIMAXIMIZE, (WPARAM)pgActive->hwnd, 0);
    }

    Icons_Update();
    SendMessageW(g_hwndMDI, WM_SETREDRAW, TRUE, 0);
    RedrawWindow(g_hwndMDI, NULL, NULL, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
}

static void ReadGroups(void)
{
    Model_Free(&g_away);
    StartMenu_Scan(&g_model);
    Desktop_AddGroup(&g_model);
    Apps_AddGroup(&g_model);
    Model_PutAway(Workspaces_Shows);
}

/* The groups as the settings have them. With fOnlyMain all but Main are icons, and Main is current. */
static void Load(BOOL fOnlyMain)
{
    WCHAR szActive[MAX_PATH] = L"";
    BOOL fActive = fOnlyMain || Settings_GetActiveGroup(szActive, ARRAYSIZE(szActive));
    UINT i;

    ReadGroups();

    for (i = 0; i < g_model.cGroups; i++)
    {
        PMGROUP *pg = g_model.ppGroups[i];

        pg->nState = !fOnlyMain ? Settings_GetGroupState(pg->pszRel) :
            pg->pszRel[0] == L'\0' ? GS_NORMAL : GS_MINIMIZED;
        pg->cVisits = Settings_GetVisits(pg->pszRel);
        pg->nPlace = Settings_GetPlace(pg->pszRel);
        pg->fHasPlace = Settings_GetWindow(pg->pszRel, &pg->rcPlace);
    }

    CreateWindows(fActive ? szActive : NULL, FALSE);
    s_szPrograms[0] = L'\0';
}

void Workspace_Load(void)
{
    if (g_settings.nStartGroups == STARTGROUPS_SAVED)
        Settings_ReturnGroupStates();
    Workspaces_Load();
    Load(g_settings.nStartGroups == STARTGROUPS_MAIN);
}

static BOOL s_fHadFocus;        /* the keyboard was here when the workspace was left */

void Workspace_Leave(void)
{
    UINT i;

    /* Search results point into the groups that go. */
    Search_Cancel();
    Workspace_SaveStates();
    Workspace_SaveWindows();

    /* Keep the keyboard out of the windows that are about to go. */
    s_fHadFocus = GetFocus() != NULL;
    if (s_fHadFocus)
        SetFocus(g_hwndFrame);

    SendMessageW(g_hwndMDI, WM_SETREDRAW, FALSE, 0);
    for (i = 0; i < g_model.cGroups; i++)
    {
        PMGROUP *pg = g_model.ppGroups[i];

        pg->nState = pg->fPassing ? GS_MINIMIZED : GroupWnd_GetState(pg);
        if (pg->hwnd != NULL)
            SendMessageW(g_hwndMDI, WM_MDIDESTROY, (WPARAM)pg->hwnd, 0);
    }

    /* No group is current now; nothing of the old ones may be remembered. */
    Workspace_DescribeActive();
}

void Workspace_Enter(void)
{
    Model_Free(&g_model);
    Load(FALSE);
    if (s_fHadFocus)
        Workspace_FocusActive();
    ShortcutKeys_Update();
}

void Workspace_Reload(const WCHAR *pszActiveRel, BOOL fOpen)
{
    PMMODEL old;
    PMGROUP *pgActive;
    WCHAR szActiveRel[MAX_PATH];
    WCHAR szChosen[MAX_PATH] = L"";
    WCHAR szPrograms[MAX_PATH];
    int iItem;
    /* From within a dialog the keyboard stays in the dialog. */
    BOOL fHadFocus = (GetFocus() != NULL && IsWindowEnabled(g_hwndFrame));
    BOOL fSameGroup;
    UINT i;

    /* Search results point into the groups that are about to be replaced. */
    Search_Cancel();

    old = g_model;
    pgActive = Workspace_GetActive();

    /* The group that is current now stays current, unless one is named. */
    szActiveRel[0] = L'\0';
    if (pszActiveRel != NULL)
        Str_Copy(szActiveRel, ARRAYSIZE(szActiveRel), pszActiveRel);
    else if (pgActive != NULL)
        Str_Copy(szActiveRel, ARRAYSIZE(szActiveRel), pgActive->pszRel);
    fSameGroup = pgActive != NULL && lstrcmpiW(szActiveRel, pgActive->pszRel) == 0;

    /* And so does its item, wherever in the list it comes now. */
    iItem = pgActive != NULL ? GroupWnd_GetSelection(pgActive) : -1;
    if (iItem >= 0 && (UINT)iItem < pgActive->cItems)
        Str_Copy(szChosen, ARRAYSIZE(szChosen), pgActive->pItems[iItem].pszPath);

    /* Keep the keyboard out of the windows that are about to go. */
    if (fHadFocus)
        SetFocus(g_hwndFrame);

    SendMessageW(g_hwndMDI, WM_SETREDRAW, FALSE, 0);
    for (i = 0; i < old.cGroups; i++)
    {
        PMGROUP *pg = old.ppGroups[i];

        pg->nState = GroupWnd_GetState(pg);
        /* A group that was never open has no item the user was on: it begins with the first. */
        pg->iChosen = !pg->fPopulated && pg->iChosen == 0 ? -1 : GroupWnd_GetChosen(pg);
        GroupWnd_NotePlace(pg);
        if (pg->hwnd != NULL)
            SendMessageW(g_hwndMDI, WM_MDIDESTROY, (WPARAM)pg->hwnd, 0);
    }

    /* No group is current now; nothing of the old ones may be remembered. */
    Workspace_DescribeActive();
    Str_Copy(szPrograms, ARRAYSIZE(szPrograms), s_szPrograms);

    g_model.ppGroups = NULL;
    g_model.cGroups = 0;
    g_model.cGroupsAlloc = 0;
    ReadGroups();

    /* A group that was here before comes back as it stood, and on the item it was on. */
    for (i = 0; i < g_model.cGroups; i++)
    {
        PMGROUP *pg = g_model.ppGroups[i];
        const PMGROUP *pgOld = Model_FindGroup(&old, pg->pszRel);
        int iWas = pgOld ? pgOld->iChosen : -1;

        if (iWas >= 0 && (UINT)iWas < pgOld->cItems)
        {
            pg->iChosen = Model_FindItemByPath(pg, pgOld->pItems[iWas].pszPath);
            if (pg->iChosen < 0)
                pg->iChosen = iWas;
        }

        pg->nState = pgOld ? pgOld->nState : Settings_GetGroupState(pg->pszRel);
        pg->cVisits = pgOld ? pgOld->cVisits : Settings_GetVisits(pg->pszRel);
        pg->nPlace = pgOld ? pgOld->nPlace : Settings_GetPlace(pg->pszRel);
        pg->fPassing = pgOld != NULL && pgOld->fPassing;
        if (pgOld != NULL)
        {
            pg->fHasPlace = pgOld->fHasPlace;
            pg->rcPlace = pgOld->rcPlace;
        }
        else
            pg->fHasPlace = Settings_GetWindow(pg->pszRel, &pg->rcPlace);
    }

    Model_Free(&old);
    CreateWindows((pszActiveRel != NULL || pgActive != NULL) ? szActiveRel : NULL, fOpen);

    /* Each window was current for a moment as it was made. */
    Str_Copy(s_szPrograms, ARRAYSIZE(s_szPrograms), szPrograms);

    pgActive = Workspace_GetActive();
    if (pgActive != NULL && Model_FindItemByPath(pgActive, szChosen) >= 0)
        iItem = Model_FindItemByPath(pgActive, szChosen);
    else if (!fSameGroup)
        iItem = -1;

    /* Gone from the disk, or in a folder with a new name: then the same place in the list. */
    if (pgActive != NULL && iItem >= 0 && pgActive->cItems > 0)
        GroupWnd_Select(pgActive, min(iItem, (int)pgActive->cItems - 1));

    if (fHadFocus)
        Workspace_FocusActive();

    ShortcutKeys_Update();
}

void Workspace_SaveStates(void)
{
    const PMGROUP *pgActive = Workspace_GetActive();
    UINT i;

    Settings_ClearGroupStates();

    for (i = 0; i < g_model.cGroups; i++)
    {
        PMGROUP *pg = g_model.ppGroups[i];

        Settings_SetGroupState(pg->pszRel, pg->fPassing ? GS_MINIMIZED : GroupWnd_GetState(pg));
    }

    /* From the results of a search it is the one the user came from, which is not known here: the one before stays. */
    if (pgActive != NULL && !pgActive->fResults)
        Settings_SetActiveGroup(pgActive->pszRel);
}

void Workspace_SaveWindows(void)
{
    UINT i;

    for (i = 0; i < g_model.cGroups; i++)
        GroupWnd_NotePlace(g_model.ppGroups[i]);
    Settings_SaveWindows(g_model.ppGroups, g_model.cGroups);
}

PMGROUP *Workspace_GetActive(void)
{
    HWND hwnd = (HWND)SendMessageW(g_hwndMDI, WM_MDIGETACTIVE, 0, 0);

    return hwnd ? (PMGROUP *)GetWindowLongPtrW(hwnd, GWLP_USERDATA) : NULL;
}

static void NotePrograms(const PMGROUP *pg)
{
    if (pg != NULL && !pg->fDesktop && !pg->fResults && pg->hwnd != NULL && !IsIconic(pg->hwnd))
        Str_Copy(s_szPrograms, ARRAYSIZE(s_szPrograms), pg->pszRel);
}

PMGROUP *Workspace_GetPrograms(void)
{
    PMGROUP *pg;

    NotePrograms(Workspace_GetActive());
    pg = Model_FindGroup(&g_model, s_szPrograms);
    return pg != NULL ? pg : Model_FindGroup(&g_model, L"");
}

static void PutOthersAway(const PMGROUP *pgKeep)
{
    UINT i;

    for (i = 0; i < g_model.cGroups; i++)
    {
        PMGROUP *pg = g_model.ppGroups[i];

        if (pg != pgKeep && pg->hwnd != NULL && !IsIconic(pg->hwnd))
            ShowWindow(pg->hwnd, SW_SHOWMINNOACTIVE);
    }
}

void Workspace_KeepOne(void)
{
    const PMGROUP *pg = Workspace_GetActive();

    if (!g_settings.fOwnWindows && pg != NULL && !pg->fResults && pg->hwnd != NULL && !IsIconic(pg->hwnd))
        PutOthersAway(pg);
}

void Workspace_OpenGroup(PMGROUP *pg, int iItem)
{
    PMGROUP *pgFrom = Workspace_GetActive();

    if (pg->hwnd == NULL)
        return;

    /* Opened before it is current, or a screen reader hears of a minimized group on the way. */
    if (IsIconic(pg->hwnd))
        ShowWindow(pg->hwnd, SW_SHOWNOACTIVATE);
    SendMessageW(g_hwndMDI, WM_MDIACTIVATE, (WPARAM)pg->hwnd, 0);
    pg->fPassing = FALSE;

    if (iItem >= 0)
        GroupWnd_Select(pg, iItem);

    GroupWnd_TakeFocus(pg);

    if (pgFrom != NULL && pgFrom != pg && pgFrom->fPassing)
        ShowWindow(pgFrom->hwnd, SW_SHOWMINNOACTIVE);

    if (!g_settings.fOwnWindows && !pg->fResults)
        PutOthersAway(pg);
}

/* The search results are a window beside the groups, but not in the model. */
static PMGROUP *FindResults(void)
{
    HWND hwnd;

    for (hwnd = GetWindow(g_hwndMDI, GW_CHILD); hwnd != NULL; hwnd = GetWindow(hwnd, GW_HWNDNEXT))
    {
        PMGROUP *pg = GroupWnd_FromWindow(hwnd);

        if (pg != NULL && pg->fResults)
            return pg;
    }

    return NULL;
}

/* The next group from the current one in the order of F6, round and round; the results come last. NULL if there is none. */
static PMGROUP *FindNext(BOOL fBack)
{
    PMGROUP **ppGroups = GroupOrder_Make();
    PMGROUP *pgFrom = Workspace_GetActive();
    PMGROUP *pgResults = FindResults();
    PMGROUP *pgFound = NULL;
    UINT cGroups = g_model.cGroups;
    UINT i;

    if (ppGroups == NULL)
        return NULL;

    /* GroupOrder_Make leaves room for one more. */
    if (pgResults != NULL)
        ppGroups[cGroups++] = pgResults;

    for (i = 0; i < cGroups && ppGroups[i] != pgFrom; i++)
        ;

    if (cGroups > 0)
        pgFound = ppGroups[(i + (fBack ? cGroups - 1 : 1)) % cGroups];

    Mem_Free(ppGroups);
    return pgFound;
}

/* The open window used last before this one or, with fOldest, the one not used for the longest. NULL if no other is open. */
static PMGROUP *FindOpen(const PMGROUP *pgNot, BOOL fOldest)
{
    PMGROUP *pgFound = NULL;
    HWND hwnd;

    /* Each window that becomes current goes on top of the others, so they lie in the order of use. */
    for (hwnd = GetWindow(g_hwndMDI, GW_CHILD); hwnd != NULL; hwnd = GetWindow(hwnd, GW_HWNDNEXT))
    {
        PMGROUP *pg = GroupWnd_FromWindow(hwnd);

        if (pg == NULL || pg == pgNot || IsIconic(hwnd) || !IsWindowVisible(hwnd))
            continue;

        pgFound = pg;
        if (!fOldest)
            break;
    }

    return pgFound;
}

void Workspace_Step(BOOL fBack)
{
    PMGROUP *pgTo = FindNext(fBack);
    BOOL fWasIcon;

    if (pgTo == NULL)
        return;

    if (pgTo->fDesktop)
        Items_UpdateDesktop();
    fWasIcon = pgTo->hwnd != NULL && IsIconic(pgTo->hwnd);
    Workspace_OpenGroup(pgTo, -1);
    pgTo->fPassing = fWasIcon;
}

void Workspace_StepOpen(BOOL fBack)
{
    PMGROUP *pgFrom = Workspace_GetActive();
    PMGROUP *pgTo;

    if (!g_settings.fOwnWindows)
    {
        Workspace_Step(fBack);
        return;
    }

    pgTo = FindOpen(pgFrom, fBack);
    if (pgTo == NULL)
    {
        /* What there is beside it is the names of the groups. If F3 shows none, the next group. */
        if (Icons_Step(fBack))
            Workspace_FocusActive();
        else
            Workspace_Step(fBack);
        return;
    }

    if (pgTo->fDesktop)
        Items_UpdateDesktop();
    Workspace_OpenGroup(pgTo, -1);

    /* The one left goes to the end of the row, so that pressing on comes to all of them. */
    if (!fBack && pgFrom != NULL && pgFrom->hwnd != NULL)
        SetWindowPos(pgFrom->hwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void Workspace_PutAway(PMGROUP *pg)
{
    PMGROUP *pgTo = FindOpen(pg, FALSE);

    if (pgTo != NULL)
    {
        if (pgTo->fDesktop)
            Items_UpdateDesktop();
        Workspace_OpenGroup(pgTo, -1);
        ShowWindow(pg->hwnd, SW_SHOWMINNOACTIVE);
        return;
    }

    /* The MDI client would now go to some other icon. The user stays on this one, and hears its name. */
    ShowWindow(pg->hwnd, SW_MINIMIZE);
    SendMessageW(g_hwndMDI, WM_MDIACTIVATE, (WPARAM)pg->hwnd, 0);
}

/* Windows has Ctrl+F4 for this; web browsers and Explorer have taught people Ctrl+W. AltGr is Ctrl and Alt. */
static BOOL TakeCtrlW(const MSG *pmsg)
{
    MSG msg = *pmsg;

    if (pmsg->wParam != 'W' || GetKeyState(VK_SHIFT) < 0 || GetKeyState(VK_MENU) < 0)
        return FALSE;

    msg.wParam = VK_F4;
    TranslateMDISysAccel(g_hwndMDI, &msg);
    return TRUE;
}

BOOL Workspace_PreTranslate(const MSG *pmsg)
{
    if (pmsg->message != WM_KEYDOWN || GetKeyState(VK_CONTROL) >= 0)
        return FALSE;
    if (pmsg->wParam != VK_TAB)
        return TakeCtrlW(pmsg);

    Workspace_StepOpen(GetKeyState(VK_SHIFT) < 0);
    return TRUE;
}

void Workspace_VisitGroup(PMGROUP *pg)
{
    if (pg->fDesktop)
        Items_UpdateDesktop();

    GroupOrder_CountVisit(pg);
    Workspace_OpenGroup(pg, -1);

    /* The visit may have changed the order, even if the group was open already. */
    Icons_Update();
}

void Workspace_FocusActive(void)
{
    PMGROUP *pg = Workspace_GetActive();

    if (pg != NULL)
        GroupWnd_TakeFocus(pg);
    else
        SetFocus(g_hwndMDI);
}

static const PMGROUP *s_pgDescribed;

void Workspace_DescribeAgain(void)
{
    s_pgDescribed = NULL;
    Workspace_DescribeActive();
}

void Workspace_DescribeActive(void)
{
    const PMGROUP *pg = Workspace_GetActive();
    WCHAR szName[MAX_PATH + 64];

    NotePrograms(pg);
    if (pg != NULL && (pg->hwnd == NULL || !IsIconic(pg->hwnd)))
        pg = NULL;

    /* Said once for each group the user lands on, not on every resize. */
    if (pg == s_pgDescribed)
        return;
    s_pgDescribed = pg;

    if (pg == NULL)
    {
        /* As Windows itself calls it. */
        A11y_SetName(g_hwndMDI, Str_Load(IDS_WORKSPACE));
        A11y_SetDescription(g_hwndMDI, L"");
        return;
    }

    wnsprintfW(szName, ARRAYSIZE(szName), Str_Load(IDS_ICONNAME), pg->pszName);
    A11y_SetName(g_hwndMDI, szName);
    Workspaces_GetViewName(szName, ARRAYSIZE(szName));
    A11y_SetDescription(g_hwndMDI, szName);
    A11y_NameChanged(g_hwndMDI);
}
