/*
 * MODEL.C
 *   The groups and their items, as plain data.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "model.h"
#include "util.h"

#define GROUPS_GROW     32
#define ITEMS_GROW      16

PMMODEL g_model;
PMMODEL g_away;

/* ---- Groups ---- */

static BOOL MakeRoom(PMMODEL *pm)
{
    if (pm->cGroups == pm->cGroupsAlloc)
    {
        UINT cNew = pm->cGroupsAlloc + GROUPS_GROW;
        PMGROUP **ppNew = Mem_Realloc(pm->ppGroups, cNew * sizeof(PMGROUP *));

        if (ppNew == NULL)
            return FALSE;

        pm->ppGroups = ppNew;
        pm->cGroupsAlloc = cNew;
    }
    return TRUE;
}

PMGROUP *Model_AddGroup(PMMODEL *pm, const WCHAR *pszRel, const WCHAR *pszName)
{
    PMGROUP *pg;

    if (!MakeRoom(pm))
        return NULL;

    pg = Mem_Alloc(sizeof(PMGROUP));
    if (pg == NULL)
        return NULL;

    pg->pszRel = Str_Dup(pszRel);
    pg->pszName = Str_Dup(pszName);
    pg->nState = GS_MINIMIZED;

    if (pg->pszRel == NULL || pg->pszName == NULL)
    {
        Mem_Free(pg->pszRel);
        Mem_Free(pg->pszName);
        Mem_Free(pg);
        return NULL;
    }

    pm->ppGroups[pm->cGroups++] = pg;
    return pg;
}

PMGROUP *Model_FindGroup(const PMMODEL *pm, const WCHAR *pszRel)
{
    UINT i;

    for (i = 0; i < pm->cGroups; i++)
    {
        if (lstrcmpiW(pm->ppGroups[i]->pszRel, pszRel) == 0)
            return pm->ppGroups[i];
    }

    return NULL;
}

UINT Model_CountAll(void)
{
    return g_model.cGroups + g_away.cGroups;
}

PMGROUP *Model_GetAny(UINT i)
{
    return i < g_model.cGroups ? g_model.ppGroups[i] : g_away.ppGroups[i - g_model.cGroups];
}

PMGROUP *Model_FindAny(const WCHAR *pszRel)
{
    PMGROUP *pg = Model_FindGroup(&g_model, pszRel);

    return pg != NULL ? pg : Model_FindGroup(&g_away, pszRel);
}

void Model_PutAway(BOOL (*pfnStays)(const PMGROUP *pg))
{
    UINT cKept = 0;
    UINT i;

    for (i = 0; i < g_model.cGroups; i++)
    {
        PMGROUP *pg = g_model.ppGroups[i];

        /* Without memory for that it stays. */
        if (pfnStays(pg) || !MakeRoom(&g_away))
            g_model.ppGroups[cKept++] = pg;
        else
            g_away.ppGroups[g_away.cGroups++] = pg;
    }
    g_model.cGroups = cKept;
}

/* The folder of the group has another name now. */
BOOL Model_SetGroupFolder(PMGROUP *pg, const WCHAR *pszNewRel)
{
    WCHAR *pszNew = Str_Dup(pszNewRel);

    if (pszNew == NULL)
        return FALSE;

    Mem_Free(pg->pszRel);
    pg->pszRel = pszNew;
    return TRUE;
}

int Model_IndexOfGroup(const PMMODEL *pm, const PMGROUP *pg)
{
    UINT i;

    for (i = 0; i < pm->cGroups; i++)
    {
        if (pm->ppGroups[i] == pg)
            return (int)i;
    }

    return -1;
}

/* The group of Programs itself goes first, the others follow by name. */
static int CompareGroups(const PMGROUP *pgA, const PMGROUP *pgB)
{
    BOOL fRootA = (pgA->pszRel[0] == L'\0');
    BOOL fRootB = (pgB->pszRel[0] == L'\0');

    if (fRootA != fRootB)
        return fRootA ? -1 : 1;

    return StrCmpLogicalW(pgA->pszName, pgB->pszName);
}

void Model_SortGroups(PMMODEL *pm)
{
    UINT i, j;

    /* Insertion sort: a few dozen groups, and it keeps equal names in order. */
    for (i = 1; i < pm->cGroups; i++)
    {
        PMGROUP *pg = pm->ppGroups[i];

        for (j = i; j > 0 && CompareGroups(pm->ppGroups[j - 1], pg) > 0; j--)
            pm->ppGroups[j] = pm->ppGroups[j - 1];

        pm->ppGroups[j] = pg;
    }
}

void Model_Free(PMMODEL *pm)
{
    UINT i;

    for (i = 0; i < pm->cGroups; i++)
    {
        PMGROUP *pg = pm->ppGroups[i];

        Model_ClearItems(pg);
        Mem_Free(pg->pItems);
        Mem_Free(pg->pszRel);
        Mem_Free(pg->pszName);
        Mem_Free(pg);
    }

    Mem_Free(pm->ppGroups);
    pm->ppGroups = NULL;
    pm->cGroups = 0;
    pm->cGroupsAlloc = 0;
}

/* ---- Items ---- */

BOOL Model_AddItem(PMGROUP *pg, const WCHAR *pszName, const WCHAR *pszPath)
{
    PMITEM *pi;

    if (pg->cItems == pg->cItemsAlloc)
    {
        UINT cNew = pg->cItemsAlloc + ITEMS_GROW;
        PMITEM *pNew = Mem_Realloc(pg->pItems, cNew * sizeof(PMITEM));

        if (pNew == NULL)
            return FALSE;

        pg->pItems = pNew;
        pg->cItemsAlloc = cNew;
    }

    pi = &pg->pItems[pg->cItems];
    pi->pszName = Str_Dup(pszName);
    pi->pszPath = Str_Dup(pszPath);
    pi->pgHome = NULL;
    pi->fPlace = FALSE;
    pi->nKind = ITEM_PROGRAM;

    if (pi->pszName == NULL || pi->pszPath == NULL)
    {
        Mem_Free(pi->pszName);
        Mem_Free(pi->pszPath);
        return FALSE;
    }

    pg->cItems++;
    return TRUE;
}

int Model_FindItemByPath(const PMGROUP *pg, const WCHAR *pszPath)
{
    UINT i;

    for (i = 0; i < pg->cItems; i++)
    {
        if (lstrcmpiW(pg->pItems[i].pszPath, pszPath) == 0)
            return (int)i;
    }

    return -1;
}

void Model_ClearItems(PMGROUP *pg)
{
    UINT i;

    for (i = 0; i < pg->cItems; i++)
    {
        Mem_Free(pg->pItems[i].pszName);
        Mem_Free(pg->pItems[i].pszPath);
    }

    pg->cItems = 0;
}

void Model_SortItems(PMGROUP *pg, UINT iFirst)
{
    UINT i, j;

    for (i = iFirst + 1; i < pg->cItems; i++)
    {
        PMITEM item = pg->pItems[i];

        for (j = i; j > iFirst && StrCmpLogicalW(pg->pItems[j - 1].pszName, item.pszName) > 0; j--)
            pg->pItems[j] = pg->pItems[j - 1];

        pg->pItems[j] = item;
    }
}

BOOL Model_HasSameItems(const PMGROUP *pgA, const PMGROUP *pgB)
{
    UINT i;

    if (pgA->cItems != pgB->cItems)
        return FALSE;

    for (i = 0; i < pgA->cItems; i++)
    {
        if (lstrcmpW(pgA->pItems[i].pszPath, pgB->pItems[i].pszPath) != 0 ||
            lstrcmpW(pgA->pItems[i].pszName, pgB->pItems[i].pszName) != 0)
            return FALSE;
    }

    return TRUE;
}

void Model_SwapItems(PMGROUP *pgA, PMGROUP *pgB)
{
    PMITEM *pItems = pgA->pItems;
    UINT cItems = pgA->cItems;
    UINT cItemsAlloc = pgA->cItemsAlloc;

    pgA->pItems = pgB->pItems;
    pgA->cItems = pgB->cItems;
    pgA->cItemsAlloc = pgB->cItemsAlloc;
    pgB->pItems = pItems;
    pgB->cItems = cItems;
    pgB->cItemsAlloc = cItemsAlloc;
}
