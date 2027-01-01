/*
 * ITEMORDER.C
 *   Which item comes first in a group.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "itemorder.h"
#include "settings.h"
#include "util.h"

/* After all that have a place of their own. */
#define NO_PLACE    0xFFFFFFFF

static UINT CountPlaces(const PMGROUP *pg)
{
    UINT c = 0;

    while (c < pg->cItems && pg->pItems[c].fPlace)
        c++;
    return c;
}

int ItemOrder_Get(const PMGROUP *pg)
{
    int nOrder = Settings_GetItemOrder(pg->pszRel);

    return nOrder > ITEMS_BYNAME && nOrder < ITEMS_ORDERS ? nOrder : ITEMS_BYNAME;
}

void ItemOrder_Set(const PMGROUP *pg, int nOrder)
{
    Settings_SetItemOrder(pg->pszRel, nOrder);
}

static void Reverse(PMITEM *pi, UINT c)
{
    UINT i;

    for (i = 0; i < c / 2; i++)
    {
        PMITEM item = pi[i];

        pi[i] = pi[c - 1 - i];
        pi[c - 1 - i] = item;
    }
}

/* Each item gets the number it has in the user's own order. */
static void ReadOwnPlaces(const PMGROUP *pg, PMITEM *pi, UINT c)
{
    WCHAR *pszAll = Settings_ReadItemPlaces(pg->pszRel);
    const WCHAR *pszLine;
    const WCHAR *pszFile;
    UINT nLine = 0;
    UINT i;

    for (i = 0; i < c; i++)
        pi[i].nSort = NO_PLACE;

    for (pszLine = pszAll; pszLine != NULL && *pszLine != L'\0'; pszLine += lstrlenW(pszLine) + 1)
    {
        pszFile = StrChrW(pszLine, L'=');
        for (i = 0; pszFile != NULL && i < c; i++)
        {
            if (pi[i].nSort == NO_PLACE && lstrcmpiW(pszFile + 1, PathFindFileNameW(pi[i].pszPath)) == 0)
            {
                pi[i].nSort = nLine;
                break;
            }
        }
        nLine++;
    }

    Mem_Free(pszAll);
}

/* Those with the same number stay as they are: in order of name. */
static void SortByNumber(PMITEM *pi, UINT c)
{
    UINT i, j;

    for (i = 1; i < c; i++)
    {
        PMITEM item = pi[i];

        for (j = i; j > 0 && pi[j - 1].nSort > item.nSort; j--)
            pi[j] = pi[j - 1];
        pi[j] = item;
    }
}

void ItemOrder_Sort(PMGROUP *pg)
{
    UINT cPlaces = CountPlaces(pg);
    UINT c = pg->cItems - cPlaces;
    PMITEM *pi = pg->pItems + cPlaces;
    UINT i;

    Model_SortItems(pg, cPlaces);

    switch (ItemOrder_Get(pg))
    {
    case ITEMS_BYNAMEBACK:
        Reverse(pi, c);
        break;

    case ITEMS_BYOPENED:
        for (i = 0; i < c; i++)
            pi[i].nSort = NO_PLACE - Settings_GetOpened(pi[i].pszPath);
        SortByNumber(pi, c);
        break;

    case ITEMS_BYHAND:
        ReadOwnPlaces(pg, pi, c);
        SortByNumber(pi, c);
        break;
    }
}

int ItemOrder_Move(PMGROUP *pg, int iItem, BOOL fUp)
{
    int cPlaces = (int)CountPlaces(pg);
    int iTo = fUp ? iItem - 1 : iItem + 1;
    PMITEM item;

    if (iItem < cPlaces || iItem >= (int)pg->cItems || iTo < cPlaces || iTo >= (int)pg->cItems)
        return -1;

    item = pg->pItems[iItem];
    pg->pItems[iItem] = pg->pItems[iTo];
    pg->pItems[iTo] = item;

    Settings_SaveItemPlaces(pg->pszRel, pg->pItems + cPlaces, pg->cItems - (UINT)cPlaces);
    ItemOrder_Set(pg, ITEMS_BYHAND);
    return iTo;
}

void ItemOrder_CountOpened(const WCHAR *pszPath)
{
    UINT i;

    for (i = 0; i < Model_CountAll(); i++)
    {
        int iItem = Model_FindItemByPath(Model_GetAny(i), pszPath);

        if (iItem < 0)
            continue;

        if (!Model_GetAny(i)->pItems[iItem].fPlace)
            Settings_SetOpened(pszPath, Settings_GetOpened(pszPath) + 1);
        return;
    }
}

void ItemOrder_MoveOpened(const WCHAR *pszPath, const WCHAR *pszNewPath)
{
    int cOpened = Settings_GetOpened(pszPath);

    /* The old one first: only the capitals may be new. */
    if (cOpened == 0)
        return;
    Settings_SetOpened(pszPath, 0);
    Settings_SetOpened(pszNewPath, cOpened);
}

void ItemOrder_OnRenamed(const PMGROUP *pg, const WCHAR *pszPath, const WCHAR *pszNewPath)
{
    UINT cPlaces = CountPlaces(pg), c = pg->cItems - cPlaces, i;
    WCHAR *pszAll = Settings_ReadItemPlaces(pg->pszRel);
    BOOL fHasOwn = pszAll != NULL && pszAll[0] != L'\0';
    PMITEM *pItems;

    Mem_Free(pszAll);
    ItemOrder_MoveOpened(pszPath, pszNewPath);

    /* The user's own order is kept also while the group is in another one. */
    if (!fHasOwn || (pItems = Mem_Alloc((c + 1) * sizeof(*pItems))) == NULL)
        return;
    CopyMemory(pItems, pg->pItems + cPlaces, c * sizeof(*pItems));
    ReadOwnPlaces(pg, pItems, c);
    SortByNumber(pItems, c);
    for (i = 0; i < c; i++)
        if (lstrcmpiW(pItems[i].pszPath, pszPath) == 0)
            pItems[i].pszPath = (WCHAR *)pszNewPath;
    Settings_SaveItemPlaces(pg->pszRel, pItems, c);
    Mem_Free(pItems);
}
