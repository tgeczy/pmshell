/*
 * GROUPORDER.C
 *   Which group comes first in the list on F6 and on the Window menu.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "grouporder.h"
#include "settings.h"
#include "util.h"

/* g_model is in order of name with Main first, so this only moves up those with more visits. */
PMGROUP **GroupOrder_Make(void)
{
    PMGROUP **ppGroups = Mem_Alloc((g_model.cGroups + 1) * sizeof(*ppGroups));
    UINT i, j;

    if (ppGroups == NULL)
        return NULL;

    for (i = 0; i < g_model.cGroups; i++)
    {
        PMGROUP *pg = g_model.ppGroups[i];

        j = i;
        if (g_settings.nGroupOrder == GROUPS_BYVISITS && pg->pszRel[0] != L'\0')
        {
            for (; j > 0 && ppGroups[j - 1]->pszRel[0] != L'\0' && ppGroups[j - 1]->cVisits < pg->cVisits; j--)
                ppGroups[j] = ppGroups[j - 1];
        }
        ppGroups[j] = pg;
    }

    return ppGroups;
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
