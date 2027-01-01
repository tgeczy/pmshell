/*
 * IMPORTPLAN.H
 *   What an import will do, without any window: the groups, what is to be
 *   taken of each, and under which name. The wizard shows it and lets the
 *   user change it; what it says at the end is made from the same plan that
 *   is then carried out. Nothing is written before Plan_Do.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "groupin.h"
#include "groupsource.h"

#define PLANNAME_CCH    (MAX_PATH / 2)

typedef struct PLANGROUP {
    GROUPREC  *pg;                      /* belongs to the source */
    UINT       iFound;                  /* in the source */
    BOOL       fShared;                 /* was there for all users */
    BOOL       fTake;
    BOOL       fHere;                   /* a group by that name is here, and can be added to */
    BOOL       fWhole;                  /* after Plan_Do: all of it is here now */
    WCHAR      szName[PLANNAME_CCH];    /* of the new group */
    TAKEITEM  *pItems;
} PLANGROUP;

typedef struct IMPORTPLAN {
    PLANGROUP *pGroups;
    UINT       cGroups;
    BOOL       fAdd;                    /* to the groups that are here, where there are any */
} IMPORTPLAN;

/* What has come of it. */
typedef struct IMPORTDONE {
    UINT  cNew, cAdded;                 /* groups */
    UINT  cItems, cSame, cFailed;
    WCHAR szFirst[MAX_PATH];            /* the first of the groups, for the workspace */
    WCHAR szFailed[256];                /* those that could not be made, or not all of them */
} IMPORTDONE;

/* Begin with a plan that is all zero. FALSE if there is no group to be read, or no memory. */
BOOL Plan_Make(IMPORTPLAN *pPlan, const GROUPSOURCE *ps);
void Plan_Free(IMPORTPLAN *pPlan);

/*
 * Each item with a key: gets it, if no item here has it and none that is
 * taken before it. Call it when the user has chosen, before it is told.
 */
void Plan_SettleKeys(IMPORTPLAN *pPlan);

/* What is checked, to be put into a plan that is made anew of the same groups, with other letters. NULL without memory. */
BYTE *Plan_KeepChecks(const IMPORTPLAN *pPlan);
void  Plan_SetChecks(IMPORTPLAN *pPlan, const BYTE *pbChecks);

/* Who takes a group takes something of it: if nothing is checked, all that can be. */
void Plan_TakeGroup(IMPORTPLAN *pPlan, UINT iGroup, BOOL fTake);
void Plan_TakeItem(IMPORTPLAN *pPlan, UINT iGroup, UINT iItem, BOOL fTake);

/* How many of the groups that are to be taken are here already. */
UINT Plan_CountHere(const IMPORTPLAN *pPlan);
UINT Plan_CountTaken(const IMPORTPLAN *pPlan);
void Plan_SetAdd(IMPORTPLAN *pPlan, BOOL fAdd);

/* As GroupIn_ReplaceFolder, for all. What the user has checked stays so. */
UINT Plan_ReplaceFolder(IMPORTPLAN *pPlan, const WCHAR *pszFrom, const WCHAR *pszTo);

/* In sentences, one on a line: what will happen, and what has. */
void Plan_Describe(const IMPORTPLAN *pPlan, WCHAR *pszOut, UINT cchOut);
void Plan_Do(IMPORTPLAN *pPlan, IMPORTDONE *pDone);
void Plan_DescribeDone(const IMPORTDONE *pDone, WCHAR *pszOut, UINT cchOut);
