/*
 * EXPORTPLAN.H
 *   What an export will do, without any window: which groups, for which
 *   Windows, and what of them cannot go along. All of it goes into a new
 *   folder; nothing that is there is replaced. What has been written is read
 *   again and compared, before it is said to be done.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "grouprec.h"
#include "model.h"

enum {
    EXPORT_FOLDER,      /* shortcuts: for PMShell, and for the Start Menu of today */
    EXPORT_REG,         /* Windows NT and 2000 */
    EXPORT_GRP          /* Windows 3.1 */
};

typedef struct EXPORTGROUP {
    WCHAR    *pszRel;
    WCHAR    *pszName;
    BOOL      fTake;
    GROUPREC *pg;       /* the items that go along; NULL before Export_Read */
    UINT      cParts;   /* more than 1 if it is too large for one old group */
    BYTE     *pbTaken;  /* how many items are in each of them */
} EXPORTGROUP;

typedef struct EXPORTPLAN {
    int          nFormat;
    BOOL         fOneFile;              /* for EXPORT_REG */
    WCHAR        szFolder[MAX_PATH];    /* where the new folder comes */
    EXPORTGROUP *pGroups;
    UINT         cGroups;
    UINT         cItems;
    UINT         cNoProgram, cLetters, cLong;   /* these stay behind */
    UINT         cLongNames;                    /* these go, but Windows 3.1 cannot start them */
    UINT         cTitles;                       /* groups whose names have letters that Windows 3.1 does not have */
    UINT         cPlain;                        /* these go without their picture */
    WCHAR       *pszLeft;               /* the names of those that stay behind, a line for each; those too many are not in it */
    UINT         cNamed;
} EXPORTPLAN;

typedef struct EXPORTDONE {
    BOOL  fDone;                /* written, read again, and the same */
    UINT  cGroups, cItems, cFiles;
    WCHAR szFolder[MAX_PATH];   /* the new one; "" if it could not be made */
} EXPORTDONE;

/* All groups of the Start Menu, and this one is taken; pgCurrent may be NULL. Begin with a plan that is all zero. */
BOOL Export_Begin(EXPORTPLAN *pPlan, const PMGROUP *pgCurrent);
void Export_Free(EXPORTPLAN *pPlan);
UINT Export_CountTaken(const EXPORTPLAN *pPlan);

/* Reads the items of those that are taken, and finds out what stays behind. */
BOOL Export_Read(EXPORTPLAN *pPlan);
void Export_Describe(const EXPORTPLAN *pPlan, WCHAR *pszOut, UINT cchOut);
void Export_Do(EXPORTPLAN *pPlan, EXPORTDONE *pDone);
void Export_DescribeDone(const EXPORTPLAN *pPlan, const EXPORTDONE *pDone, WCHAR *pszOut, UINT cchOut);
