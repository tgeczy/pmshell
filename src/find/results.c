/*
 * RESULTS.C
 *   What a search has found, as the items of one group.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "results.h"
#include "setfind.h"
#include "util.h"

/* So many settings under the programs; the rest is one Enter away. */
#define SETTINGS_BEST   12

/* What the lines between have for a path. No file can be called that. */
static const WCHAR *const c_apszLines[] = { L"?All", L"?Programs", L"?Settings" };

/* ---- Programs ---- */

/* Adds the items that match to the results, named "Item, Group". */
static void AddMatches(PMGROUP *pgTo, const WCHAR *pszText, BOOL fAtStart)
{
    int cchText = lstrlenW(pszText);
    UINT iGroup, iItem;

    /* Also those the workspace does not show. */
    for (iGroup = 0; iGroup < Model_CountAll(); iGroup++)
    {
        PMGROUP *pg = Model_GetAny(iGroup);

        for (iItem = 0; iItem < pg->cItems; iItem++)
        {
            const PMITEM *pi = &pg->pItems[iItem];
            BOOL fStarts = (StrCmpNIW(pi->pszName, pszText, cchText) == 0);
            WCHAR szName[2 * MAX_PATH];

            if (fStarts != fAtStart || StrStrIW(pi->pszName, pszText) == NULL)
                continue;

            /* A comma, not brackets: a screen reader reads brackets out. */
            wnsprintfW(szName, ARRAYSIZE(szName), L"%s, %s", pi->pszName, pg->pszName);
            if (Model_AddItem(pgTo, szName, pi->pszPath))
            {
                pgTo->pItems[pgTo->cItems - 1].pgHome = pg;
                pgTo->pItems[pgTo->cItems - 1].fPlace = pi->fPlace;
            }
        }
    }
}

/* The names that begin with the text come first, then the names that hold it further in. */
static void AddPrograms(PMGROUP *pg, const WCHAR *pszText)
{
    UINT cBefore = pg->cItems;

    AddMatches(pg, pszText, TRUE);
    Model_SortItems(pg, cBefore);
    cBefore = pg->cItems;

    AddMatches(pg, pszText, FALSE);
    Model_SortItems(pg, cBefore);
}

/* ---- Settings ---- */

/* Those of one rank, with names of this length, or of any if that is 0. At most cMost are added; returns how many there are. */
static UINT AddRank(PMGROUP *pg, const SETLIST *psl, const WCHAR *pszTyped, int nRank, int cchName, UINT cMost)
{
    WCHAR szName[SETTING_NAME + 64];
    UINT i, c = 0;

    for (i = 0; i < psl->c; i++)
    {
        const SETTING *ps = psl->pps[i];

        if ((cchName != 0 && lstrlenW(ps->pszName) != cchName) || SetList_Rank(ps, pszTyped) != nRank)
            continue;
        if (c++ >= cMost)
            continue;

        wnsprintfW(szName, ARRAYSIZE(szName), Str_Load(IDS_FIND_SETTING), ps->pszName);
        if (Model_AddItem(pg, szName, ps->pszPath))
            pg->pItems[pg->cItems - 1].nKind = ITEM_SETTING;
    }
    return c;
}

/* No more than cMost are added; returns how many there are. */
static UINT AddSettings(PMGROUP *pg, const WCHAR *pszText, UINT cMost)
{
    const SETLIST *psl = SetFind_Get();
    WCHAR szTyped[MAX_PATH];
    UINT c = 0;
    int nRank, cch;

    if (psl == NULL)
        return 0;

    Str_Copy(szTyped, ARRAYSIZE(szTyped), pszText);
    CharLowerBuffW(szTyped, (DWORD)lstrlenW(szTyped));

    /* Of those that begin with it the shortest first: "Display settings" before "Display additional keys when ...". */
    for (cch = 1; cch <= SETTING_NAME; cch++)
        c += AddRank(pg, psl, szTyped, 0, cch, cMost - min(c, cMost));

    /* The list is in order of name, and so is each of the other ranks by that. */
    for (nRank = 1; nRank < SETRANKS; nRank++)
        c += AddRank(pg, psl, szTyped, nRank, 0, cMost - min(c, cMost));
    return c;
}

/* ---- The lines between ---- */

static void AddLine(PMGROUP *pg, UINT iAt, const WCHAR *pszName, SHOWKIND nShow)
{
    PMITEM item;

    if (!Model_AddItem(pg, pszName, c_apszLines[nShow]))
        return;

    item = pg->pItems[pg->cItems - 1];
    item.nKind = ITEM_LINE;
    MoveMemory(&pg->pItems[iAt + 1], &pg->pItems[iAt], (pg->cItems - 1 - iAt) * sizeof(item));
    pg->pItems[iAt] = item;
}

/* One way back that is seen, beside Escape. */
static void AddWayBack(PMGROUP *pg)
{
    if (pg->cItems > 0)
        AddLine(pg, 0, Str_Load(IDS_FIND_BACK), SHOW_ALL);
}

static void AddLines(PMGROUP *pg, const FOUND *pf, UINT cPrograms)
{
    UINT cShown = pg->cItems - cPrograms;
    WCHAR szName[128];

    if (cShown == 0)
        return;

    /* If some are left out, it says so. */
    wnsprintfW(szName, ARRAYSIZE(szName), Str_Load(cShown < pf->cSettings ? IDS_FIND_SETTINGSBEST : IDS_FIND_SETTINGS),
        pf->cSettings, cShown);
    AddLine(pg, cPrograms, szName, SHOW_SETTINGS);

    if (cPrograms > 0)
    {
        wnsprintfW(szName, ARRAYSIZE(szName), Str_Load(IDS_FIND_PROGRAMS), pf->cPrograms);
        AddLine(pg, 0, szName, SHOW_PROGRAMS);
    }
}

/* ---- For the search ---- */

void Results_Build(PMGROUP *pg, const WCHAR *pszText, SHOWKIND nShow, FOUND *pf)
{
    UINT cPrograms;

    ZeroMemory(pf, sizeof(*pf));
    Model_ClearItems(pg);

    if (nShow != SHOW_SETTINGS)
        AddPrograms(pg, pszText);
    cPrograms = pf->cPrograms = pg->cItems;

    if (nShow != SHOW_PROGRAMS)
        pf->cSettings = AddSettings(pg, pszText, nShow == SHOW_SETTINGS ? (UINT)-1 : SETTINGS_BEST);

    if (nShow == SHOW_ALL)
        AddLines(pg, pf, cPrograms);
    else
        AddWayBack(pg);
}

int Results_GetBest(const PMGROUP *pg)
{
    UINT i;

    for (i = 0; i < pg->cItems; i++)
    {
        if (pg->pItems[i].nKind != ITEM_LINE)
            return (int)i;
    }
    return -1;
}

SHOWKIND Results_GetKind(const PMITEM *pi)
{
    int i = ARRAYSIZE(c_apszLines) - 1;

    while (i > 0 && lstrcmpW(pi->pszPath, c_apszLines[i]) != 0)
        i--;
    return (SHOWKIND)i;
}

int Results_FindLine(const PMGROUP *pg, SHOWKIND nShow)
{
    return Model_FindItemByPath(pg, c_apszLines[nShow]);
}
