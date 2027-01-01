/*
 * IMPORTPLAN.C
 *   What an import will do, and does.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "importplan.h"
#include "twins.h"
#include "util.h"
#include "workspace.h"
#include "workspaces.h"

#define LINES_CCH   8192        /* one for each group */

/* ---- The groups and their items ---- */

static PMGROUP *TargetOf(const IMPORTPLAN *pPlan, const PLANGROUP *pp)
{
    return pPlan->fAdd && pp->fHere ? GroupIn_FindHere(pp->pg->pszTitle) : NULL;
}

/* One that is the same as another is not taken. If it is not the same any more, it is as the user wanted it before. */
static void FindTwins(const IMPORTPLAN *pPlan, PLANGROUP *pp)
{
    const PMGROUP *pgThere = TargetOf(pPlan, pp);
    int *pnWas = Mem_Alloc((pp->pg->cItems + 1) * sizeof(int));
    const PLANGROUP *ppFirst;
    UINT i, j;

    for (i = 0; pnWas != NULL && i < pp->pg->cItems; i++)
        pnWas[i] = pp->pItems[i].nTwin;
    GroupIn_FindTwins(pp->pg, pp->pItems, pgThere);

    /* Another one may go into the same group before it. */
    for (ppFirst = pPlan->pGroups; pgThere != NULL && ppFirst < pp; ppFirst++)
        for (i = 0; ppFirst->fTake && TargetOf(pPlan, ppFirst) == pgThere && i < ppFirst->pg->cItems; i++)
            for (j = 0; ppFirst->pItems[i].fTake && j < pp->pg->cItems; j++)
                GroupIn_CompareTwo(&ppFirst->pg->pItems[i], &ppFirst->pItems[i], &pp->pg->pItems[j], &pp->pItems[j]);

    for (i = 0; pnWas != NULL && i < pp->pg->cItems; i++)
    {
        TAKEITEM *pt = &pp->pItems[i];

        if (pt->nTwin == TWIN_SAME && pnWas[i] != TWIN_SAME)
            pt->fTake = FALSE;
        else if (pt->nTwin != TWIN_SAME && pnWas[i] == TWIN_SAME)
            pt->fTake = pt->fWanted;
    }
    Mem_Free(pnWas);
}

/*
 * Those that would start are wanted, unless the user says otherwise. Looked
 * at again, only those that have become ready are new: what the user has
 * checked, or not, stays as it is.
 */
static void LookAt(const IMPORTPLAN *pPlan, PLANGROUP *pp, BOOL fAgain)
{
    UINT i;

    for (i = 0; i < pp->pg->cItems; i++)
    {
        TAKEITEM *pt = &pp->pItems[i];
        BOOL fWasReady = fAgain && pt->nState == ITEM_READY;

        GroupIn_LookAt(&pp->pg->pItems[i], pt);
        if (pt->nState == ITEM_READY && !fWasReady)
        {
            pt->fTake = pt->fWanted = TRUE;

            /* A group that the user has left out stays out. */
            if (!fAgain)
                pp->fTake = TRUE;
        }
        else if (pt->nState == ITEM_BARE)
            pt->fTake = pt->fWanted = FALSE;
    }
    FindTwins(pPlan, pp);
}

/* Two with the same title in one go get different names. */
static void GiveName(IMPORTPLAN *pPlan, UINT iGroup)
{
    WCHAR szTitle[PLANNAME_CCH];
    PLANGROUP *pp = &pPlan->pGroups[iGroup];
    UINT i, n = 2;

    /* So many have that title already, and each of them has a number. */
    for (i = 0; i < iGroup; i++)
        n += lstrcmpiW(pPlan->pGroups[i].pg->pszTitle, pp->pg->pszTitle) == 0;
    Str_Copy(szTitle, ARRAYSIZE(szTitle), pp->pg->pszTitle);
    if (n > 2)
        wnsprintfW(szTitle, ARRAYSIZE(szTitle), L"%.90s (%u)", pp->pg->pszTitle, n - 1);
    GroupIn_GetName(szTitle, pp->szName, ARRAYSIZE(pp->szName));

    /* GroupIn_GetName has room for the number behind 90 letters; if that were not so, this has an end all the same. */
    i = 0;
    while (i < iGroup && n < 10000)
    {
        if (lstrcmpiW(pPlan->pGroups[i++].szName, pp->szName) != 0)
            continue;
        wnsprintfW(szTitle, ARRAYSIZE(szTitle), L"%.90s (%u)", pp->pg->pszTitle, n++);
        GroupIn_GetName(szTitle, pp->szName, ARRAYSIZE(pp->szName));
        i = 0;
    }
}

/* TRUE if an item that is taken before this one gets the key. */
static BOOL IsKeyGiven(const IMPORTPLAN *pPlan, UINT iGroup, UINT iItem, WORD wKey)
{
    UINT i, j;

    for (i = 0; i <= iGroup; i++)
    {
        const PLANGROUP *pp = &pPlan->pGroups[i];

        for (j = 0; pp->fTake && j < (i < iGroup ? pp->pg->cItems : iItem); j++)
            if (pp->pItems[j].fTake && pp->pg->pItems[j].wKey == wKey)
                return TRUE;
    }
    return FALSE;
}

void Plan_SettleKeys(IMPORTPLAN *pPlan)
{
    UINT i, j;
    TWIN twin;

    for (i = 0; i < pPlan->cGroups; i++)
        for (j = 0; j < pPlan->pGroups[i].pg->cItems; j++)
        {
            GROUPITEM *pi = &pPlan->pGroups[i].pg->pItems[j];

            if (pi->wKeyWished == 0)
                pi->wKeyWished = pi->wKey;
            if (pi->wKeyWished == 0)
                continue;
            pi->fKeyTaken = Twins_FindKey(pi->wKeyWished, &twin) || IsKeyGiven(pPlan, i, j, pi->wKeyWished);
            pi->wKey = pi->fKeyTaken ? 0 : pi->wKeyWished;
        }
}

/* ---- The checks ---- */

/* For each group a byte for itself and one for each item. */
static UINT CountChecks(const IMPORTPLAN *pPlan)
{
    UINT i, c = 0;

    for (i = 0; i < pPlan->cGroups; i++)
        c += 1 + pPlan->pGroups[i].pg->cItems;
    return c;
}

BYTE *Plan_KeepChecks(const IMPORTPLAN *pPlan)
{
    UINT c = CountChecks(pPlan), i, j;
    BYTE *pbChecks = Mem_Alloc(sizeof(c) + c), *pb;

    if (pbChecks == NULL)
        return NULL;
    CopyMemory(pbChecks, &c, sizeof(c));
    pb = pbChecks + sizeof(c);
    for (i = 0; i < pPlan->cGroups; i++)
    {
        *pb++ = (BYTE)pPlan->pGroups[i].fTake;
        for (j = 0; j < pPlan->pGroups[i].pg->cItems; j++)
            *pb++ = (BYTE)pPlan->pGroups[i].pItems[j].fTake;
    }
    return pbChecks;
}

void Plan_SetChecks(IMPORTPLAN *pPlan, const BYTE *pbChecks)
{
    UINT c, i, j;

    /* Only if it has as many of all. */
    if (pbChecks == NULL)
        return;
    CopyMemory(&c, pbChecks, sizeof(c));
    if (c != CountChecks(pPlan))
        return;
    pbChecks += sizeof(c);
    for (i = 0; i < pPlan->cGroups; i++)
    {
        pPlan->pGroups[i].fTake = *pbChecks++;
        for (j = 0; j < pPlan->pGroups[i].pg->cItems; j++, pbChecks++)
        {
            TAKEITEM *pt = &pPlan->pGroups[i].pItems[j];

            if (pt->nState != ITEM_BARE)
                pt->fTake = pt->fWanted = *pbChecks;
        }
    }
}

void Plan_Free(IMPORTPLAN *pPlan)
{
    UINT i, j;

    for (i = 0; i < pPlan->cGroups; i++)
    {
        PLANGROUP *pp = &pPlan->pGroups[i];

        for (j = 0; pp->pItems != NULL && j < pp->pg->cItems; j++)
            Mem_Free(pp->pItems[j].pszProgram);
        Mem_Free(pp->pItems);
    }
    Mem_Free(pPlan->pGroups);
    ZeroMemory(pPlan, sizeof(*pPlan));
}

BOOL Plan_Make(IMPORTPLAN *pPlan, const GROUPSOURCE *ps)
{
    UINT i, c = 0;

    Plan_Free(pPlan);
    for (i = 0; i < ps->cFound; i++)
        c += ps->pFound[i].pg != NULL;
    pPlan->pGroups = c > 0 ? Mem_Alloc(c * sizeof(*pPlan->pGroups)) : NULL;
    if (pPlan->pGroups == NULL)
        return FALSE;

    for (i = 0; i < ps->cFound; i++)
    {
        PLANGROUP *pp = &pPlan->pGroups[pPlan->cGroups];
        GROUPREC *pg = ps->pFound[i].pg;

        if (pg == NULL || !GroupIn_Complete(pg))
            continue;
        pp->pg = pg;
        pp->iFound = i;
        pp->fShared = ps->pFound[i].fShared;
        pp->fHere = GroupIn_FindHere(pg->pszTitle) != NULL;
        pPlan->cGroups++;
        pp->pItems = Mem_Alloc((pg->cItems + 1) * sizeof(*pp->pItems));
        if (pp->pItems == NULL)
        {
            Plan_Free(pPlan);
            return FALSE;
        }
        GiveName(pPlan, pPlan->cGroups - 1);
        LookAt(pPlan, pp, FALSE);
    }
    Plan_SettleKeys(pPlan);
    return pPlan->cGroups > 0;
}

/* ---- What the user changes ---- */

void Plan_TakeGroup(IMPORTPLAN *pPlan, UINT iGroup, BOOL fTake)
{
    PLANGROUP *pp = &pPlan->pGroups[iGroup];
    BOOL fAny = FALSE;
    UINT i;

    pp->fTake = fTake;
    for (i = 0; i < pp->pg->cItems; i++)
        fAny |= pp->pItems[i].fTake;
    if (!fTake || fAny)
        return;

    /* What is on another computer only if there is nothing else; what cannot become a shortcut never. */
    for (i = 0; i < pp->pg->cItems; i++)
    {
        TAKEITEM *pt = &pp->pItems[i];

        pt->fTake = pt->fWanted = pt->nState != ITEM_REMOTE && pt->nState != ITEM_BARE && pt->nTwin != TWIN_SAME;
        fAny |= pt->fTake;
    }
    for (i = 0; !fAny && i < pp->pg->cItems; i++)
        pp->pItems[i].fTake = pp->pItems[i].fWanted = pp->pItems[i].nState == ITEM_REMOTE &&
            pp->pItems[i].nTwin != TWIN_SAME;
}

void Plan_TakeItem(IMPORTPLAN *pPlan, UINT iGroup, UINT iItem, BOOL fTake)
{
    PLANGROUP *pp = &pPlan->pGroups[iGroup];

    if (iItem >= pp->pg->cItems || pp->pItems[iItem].nState == ITEM_BARE)
        return;
    pp->pItems[iItem].fTake = pp->pItems[iItem].fWanted = fTake;
    if (fTake)
        pp->fTake = TRUE;
}

UINT Plan_CountTaken(const IMPORTPLAN *pPlan)
{
    UINT i, c = 0;

    for (i = 0; i < pPlan->cGroups; i++)
        c += pPlan->pGroups[i].fTake ? 1 : 0;
    return c;
}

UINT Plan_CountHere(const IMPORTPLAN *pPlan)
{
    UINT i, c = 0;

    for (i = 0; i < pPlan->cGroups; i++)
        c += pPlan->pGroups[i].fTake && pPlan->pGroups[i].fHere ? 1 : 0;
    return c;
}

void Plan_SetAdd(IMPORTPLAN *pPlan, BOOL fAdd)
{
    UINT i;

    /* Also if it stays: other groups may be taken now. */
    pPlan->fAdd = fAdd;
    for (i = 0; i < pPlan->cGroups; i++)
        FindTwins(pPlan, &pPlan->pGroups[i]);
}

UINT Plan_ReplaceFolder(IMPORTPLAN *pPlan, const WCHAR *pszFrom, const WCHAR *pszTo)
{
    UINT i, c = 0;

    for (i = 0; i < pPlan->cGroups; i++)
    {
        UINT cHere = GroupIn_ReplaceFolder(pPlan->pGroups[i].pg, pszFrom, pszTo);

        if (cHere > 0)
            LookAt(pPlan, &pPlan->pGroups[i], TRUE);
        c += cHere;
    }
    return c;
}

/* ---- In sentences ---- */

/* One line: the words for one, or those for many with the number. Nothing for 0. */
static void Say(WCHAR *pszOut, UINT cchOut, UINT idsOne, UINT c)
{
    WCHAR sz[256];

    if (c == 0)
        return;
    wnsprintfW(sz, ARRAYSIZE(sz), Str_Load(c == 1 ? idsOne : idsOne + 1), c);
    Str_Cat(pszOut, cchOut, sz);
    Str_Cat(pszOut, cchOut, L"\r\n");
}

void Plan_Describe(const IMPORTPLAN *pPlan, WCHAR *pszOut, UINT cchOut)
{
    UINT i, j, cItems = 0, cSame = 0, cNumber = 0, cBare = 0;
    WCHAR *pszLines = Mem_Alloc(LINES_CCH * sizeof(WCHAR));
    WCHAR sz[512], szItems[64];

    pszOut[0] = L'\0';
    if (pszLines == NULL)
        return;

    for (i = 0; i < pPlan->cGroups; i++)
    {
        const PLANGROUP *pp = &pPlan->pGroups[i];
        BOOL fAdd = pPlan->fAdd && pp->fHere;
        UINT c = 0;

        if (!pp->fTake)
            continue;
        for (j = 0; j < pp->pg->cItems; j++)
        {
            const TAKEITEM *pt = &pp->pItems[j];

            c += pt->fTake ? 1 : 0;
            cSame += !pt->fTake && pt->nTwin == TWIN_SAME ? 1 : 0;
            cNumber += pt->fTake && pt->nTwin != TWIN_NONE ? 1 : 0;
            cBare += pt->nState == ITEM_BARE ? 1 : 0;
        }
        cItems += c;
        wnsprintfW(szItems, ARRAYSIZE(szItems), Str_Load(c == 1 ? IDS_PLAN_ITEMS : IDS_PLAN_ITEMS + 1), c);
        wnsprintfW(sz, ARRAYSIZE(sz), Str_Load(fAdd ? IDS_PLAN_ADDED : IDS_PLAN_NEW),
            fAdd ? pp->pg->pszTitle : pp->szName, szItems);
        Str_Cat(pszLines, LINES_CCH, sz);
        Str_Cat(pszLines, LINES_CCH, L"\r\n");
    }

    Say(pszOut, cchOut, IDS_PLAN_GROUPS, Plan_CountTaken(pPlan));
    Say(pszOut, cchOut, IDS_PLAN_ALLITEMS, cItems);
    Str_Cat(pszOut, cchOut, L"\r\n");
    Str_Cat(pszOut, cchOut, pszLines);
    Mem_Free(pszLines);
    if (cSame + cNumber + cBare > 0)
        Str_Cat(pszOut, cchOut, L"\r\n");
    Say(pszOut, cchOut, IDS_PLAN_SAME, cSame);
    Say(pszOut, cchOut, IDS_PLAN_NUMBER, cNumber);
    Say(pszOut, cchOut, IDS_PLAN_BARE, cBare);
    Str_Cat(pszOut, cchOut, L"\r\n");
    Str_Cat(pszOut, cchOut, Str_Load(IDS_PLAN_NOTYET));
}

void Plan_DescribeDone(const IMPORTDONE *pDone, WCHAR *pszOut, UINT cchOut)
{
    WCHAR sz[512];

    pszOut[0] = L'\0';
    Say(pszOut, cchOut, IDS_DONE_NEW, pDone->cNew);
    Say(pszOut, cchOut, IDS_DONE_ADDED, pDone->cAdded);
    Say(pszOut, cchOut, IDS_DONE_ITEMS, pDone->cItems);
    Say(pszOut, cchOut, IDS_DONE_SAME, pDone->cSame);
    Say(pszOut, cchOut, IDS_DONE_FAILED, pDone->cFailed);
    if (pDone->szFailed[0] != L'\0')
    {
        wnsprintfW(sz, ARRAYSIZE(sz), Str_Load(IDS_DONE_WHICH), pDone->szFailed);
        Str_Cat(pszOut, cchOut, sz);
        Str_Cat(pszOut, cchOut, L"\r\n");
    }
    if (pDone->cNew + pDone->cAdded == 0)
        Str_Cat(pszOut, cchOut, Str_Load(IDS_DONE_NOTHING));
}

/* ---- Doing it ---- */

static BOOL IsAddedToLater(const IMPORTPLAN *pPlan, UINT iGroup, const PMGROUP *pgThere)
{
    UINT i;

    for (i = iGroup + 1; i < pPlan->cGroups; i++)
        if (pPlan->pGroups[i].fTake && TargetOf(pPlan, &pPlan->pGroups[i]) == pgThere)
            return TRUE;
    return FALSE;
}

void Plan_Do(IMPORTPLAN *pPlan, IMPORTDONE *pDone)
{
    UINT i, j;

    ZeroMemory(pDone, sizeof(*pDone));
    Plan_SettleKeys(pPlan);
    for (i = 0; i < pPlan->cGroups; i++)
    {
        PLANGROUP *pp = &pPlan->pGroups[i];
        PMGROUP *pgThere = pp->fTake ? TargetOf(pPlan, pp) : NULL;
        UINT cMade = 0, cFailed = 0, cLeft = 0;
        const WCHAR *pszRel = pgThere != NULL ? pgThere->pszRel : pp->szName;
        BOOL fDone;

        if (!pp->fTake)
            continue;
        fDone = pgThere != NULL ? GroupIn_AddTo(pp->pg, pp->pItems, pgThere, &cMade, &cFailed) :
            GroupIn_Make(pp->pg, pp->pItems, pp->szName, &cMade, &cFailed);

        for (j = 0; j < pp->pg->cItems; j++)
        {
            BOOL fSame = !pp->pItems[j].fTake && pp->pItems[j].nTwin == TWIN_SAME;

            pDone->cSame += fSame ? 1 : 0;
            cLeft += !pp->pItems[j].fTake && !fSame ? 1 : 0;
        }
        pp->fWhole = fDone && cFailed == 0 && cLeft == 0 && pp->pg->cBad == 0;
        pDone->cItems += cMade;
        pDone->cFailed += cFailed;
        if (!fDone || cFailed > 0)
        {
            if (pDone->szFailed[0] != L'\0')
                Str_Cat(pDone->szFailed, ARRAYSIZE(pDone->szFailed), L", ");
            Str_Cat(pDone->szFailed, ARRAYSIZE(pDone->szFailed), pp->pg->pszTitle);
        }
        if (!fDone)
            continue;
        if (pgThere != NULL)
            pDone->cAdded++;
        else
            pDone->cNew++;
        if (pDone->szFirst[0] == L'\0')
            Str_Copy(pDone->szFirst, ARRAYSIZE(pDone->szFirst), pszRel);
        Workspaces_PutIn(pszRel);

        /* The next one may go into the same group, and has to find there what this one has brought. */
        if (pgThere != NULL && IsAddedToLater(pPlan, i, pgThere))
            Workspace_Reload(NULL, FALSE);
    }
}
