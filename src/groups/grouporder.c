/*
 * GROUPORDER.C
 *   Which group comes first wherever there are groups.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "grouporder.h"
#include "settings.h"
#include "util.h"

/* TRUE if the first of the two goes before the other, which is the earlier one by name. */
static BOOL GoesBefore(const PMGROUP *pg, const PMGROUP *pgOther)
{
    switch (g_settings.nGroupOrder)
    {
    case GROUPS_BYVISITS:
        return pg->pszRel[0] != L'\0' && pgOther->pszRel[0] != L'\0' && pg->cVisits > pgOther->cVisits;

    case GROUPS_BYHAND:
        /* What is new comes after all that have a place. 0 less 1 is the greatest number there is. */
        return pg->nPlace - 1 < pgOther->nPlace - 1;
    }

    return FALSE;
}

/* g_model is in order of name with Main first, so this only moves up those that go before others. */
PMGROUP **GroupOrder_Make(void)
{
    PMGROUP **ppGroups = Mem_Alloc((g_model.cGroups + 1) * sizeof(*ppGroups));
    UINT i, j;

    if (ppGroups == NULL)
        return NULL;

    for (i = 0; i < g_model.cGroups; i++)
    {
        PMGROUP *pg = g_model.ppGroups[i];

        for (j = i; j > 0 && GoesBefore(pg, ppGroups[j - 1]); j--)
            ppGroups[j] = ppGroups[j - 1];
        ppGroups[j] = pg;
    }

    return ppGroups;
}

BOOL GroupOrder_Move(PMGROUP *pg, BOOL fUp)
{
    PMGROUP **ppGroups = GroupOrder_Make();
    UINT i, iTo;
    BOOL fMoved = FALSE;

    if (ppGroups == NULL)
        return FALSE;

    for (i = 0; i < g_model.cGroups && ppGroups[i] != pg; i++)
        ;

    /* Up from 0 is past the end as well. */
    iTo = fUp ? i - 1 : i + 1;
    if (i < g_model.cGroups && iTo < g_model.cGroups)
    {
        ppGroups[i] = ppGroups[iTo];
        ppGroups[iTo] = pg;

        for (i = 0; i < g_model.cGroups; i++)
            ppGroups[i]->nPlace = i + 1;

        g_settings.nGroupOrder = GROUPS_BYHAND;
        fMoved = TRUE;
    }

    Mem_Free(ppGroups);
    return fMoved;
}

/* The user's own order, if there is one, also while the groups go by something else. */
static void SavePlaces(void)
{
    int nOrder = g_settings.nGroupOrder;
    PMGROUP **ppGroups;
    UINT i;

    for (i = 0; i < g_model.cGroups && g_model.ppGroups[i]->nPlace == 0; i++)
        ;
    if (i == g_model.cGroups)
        return;

    g_settings.nGroupOrder = GROUPS_BYHAND;
    ppGroups = GroupOrder_Make();
    g_settings.nGroupOrder = nOrder;
    if (ppGroups == NULL)
        return;

    for (i = 0; i < g_model.cGroups; i++)
        ppGroups[i]->nPlace = i + 1;
    Settings_SavePlaces(ppGroups, g_model.cGroups);
    Mem_Free(ppGroups);
}

BOOL GroupOrder_Save(void)
{
    SavePlaces();
    return Settings_SaveOptions();
}

struct KEPTORDER {
    int  nOrder;
    UINT cGroups;
    struct {
        UINT  nPlace;
        WCHAR szRel[MAX_PATH];
    } aGroups[1];
};

KEPTORDER *GroupOrder_Keep(void)
{
    KEPTORDER *pko = Mem_Alloc(sizeof(*pko) + g_model.cGroups * sizeof(pko->aGroups[0]));
    UINT i;

    if (pko == NULL)
        return NULL;

    pko->nOrder = g_settings.nGroupOrder;
    pko->cGroups = g_model.cGroups;
    for (i = 0; i < g_model.cGroups; i++)
    {
        pko->aGroups[i].nPlace = g_model.ppGroups[i]->nPlace;
        Str_Copy(pko->aGroups[i].szRel, MAX_PATH, g_model.ppGroups[i]->pszRel);
    }
    return pko;
}

/* The folder a group had before, also when it lies in the one that has another name. */
static void GetOldRel(const WCHAR *pszRel, const WCHAR *pszOld, const WCHAR *pszNew, WCHAR *pszOut)
{
    int cch = pszNew != NULL ? lstrlenW(pszNew) : 0;

    if (cch == 0 || StrCmpNIW(pszRel, pszNew, cch) != 0 || (pszRel[cch] != L'\0' && pszRel[cch] != L'\\'))
    {
        Str_Copy(pszOut, MAX_PATH, pszRel);
        return;
    }
    Str_Copy(pszOut, MAX_PATH, pszOld);
    Str_Cat(pszOut, MAX_PATH, pszRel + cch);
}

void GroupOrder_PutBack(const KEPTORDER *pko, const WCHAR *pszOld, const WCHAR *pszNew)
{
    WCHAR szRel[MAX_PATH];
    UINT i, j;

    g_settings.nGroupOrder = pko->nOrder;
    for (i = 0; i < g_model.cGroups; i++)
    {
        GetOldRel(g_model.ppGroups[i]->pszRel, pszOld, pszNew, szRel);
        for (j = 0; j < pko->cGroups && lstrcmpiW(pko->aGroups[j].szRel, szRel) != 0; j++)
            ;
        g_model.ppGroups[i]->nPlace = j < pko->cGroups ? pko->aGroups[j].nPlace : 0;
    }
}

void GroupOrder_CountVisit(PMGROUP *pg)
{
    if (pg->fResults)
        return;

    /* Not worth a word if it cannot be written. */
    pg->cVisits++;
    Settings_SetVisits(pg->pszRel, pg->cVisits);
}

/* "&1 Main": the first nine have a digit to press. An & in a name is not a letter to press. */
static void FormatEntry(UINT iEntry, const WCHAR *pszName, WCHAR *pszOut, UINT cchOut)
{
    UINT cch;

    pszOut[0] = L'\0';
    if (iEntry < 9)
        wnsprintfW(pszOut, (int)cchOut, L"&%u ", iEntry + 1);

    for (cch = (UINT)lstrlenW(pszOut); *pszName != L'\0' && cch + 2 < cchOut; pszName++)
    {
        if (*pszName == L'&')
            pszOut[cch++] = L'&';
        pszOut[cch++] = *pszName;
    }
    pszOut[cch] = L'\0';
}

void GroupOrder_FillMenu(HMENU hMenu, const PMGROUP *pgCurrent)
{
    static int s_cFixed;        /* entries the menu has without the groups */
    WCHAR szEntry[2 * MAX_PATH];
    PMGROUP **ppGroups = GroupOrder_Make();
    UINT cShown = min((UINT)g_settings.nMenuGroups, g_model.cGroups);
    UINT i;

    if (s_cFixed == 0)
        s_cFixed = GetMenuItemCount(hMenu);
    while (GetMenuItemCount(hMenu) > s_cFixed)
        DeleteMenu(hMenu, (UINT)s_cFixed, MF_BYPOSITION);

    if (ppGroups == NULL)
        return;

    if (cShown > 0)
        AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);

    for (i = 0; i < cShown; i++)
    {
        FormatEntry(i, ppGroups[i]->pszName, szEntry, ARRAYSIZE(szEntry));
        AppendMenuW(hMenu, MF_STRING | (ppGroups[i] == pgCurrent ? MF_CHECKED : MF_UNCHECKED),
            IDM_WINDOW_CHILDSTART + (UINT)Model_IndexOfGroup(&g_model, ppGroups[i]), szEntry);
    }

    Mem_Free(ppGroups);
}

PMGROUP *GroupOrder_FromMenu(UINT id)
{
    UINT iGroup = id - IDM_WINDOW_CHILDSTART;

    return iGroup < g_model.cGroups ? g_model.ppGroups[iGroup] : NULL;
}
