/*
 * GROUPIN.H
 *   From a group in memory to one of the Start Menu: a new one, or if the
 *   user wants it, into one that is there. Nothing that is there is ever
 *   replaced or renamed. What an old group says of programs is only text
 *   until then; none is started, and no other computer is asked for one.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "grouprec.h"
#include "model.h"

/* What would become of an item. */
enum {
    ITEM_READY,         /* the program is there */
    ITEM_MISSING,       /* it is not */
    ITEM_BARE,          /* only a name, and nothing says where it is: no shortcut can be made of it */
    ITEM_FOUND,         /* the same, but Windows knows a program by that name, which may be another one */
    ITEM_REMOTE         /* something of it is on another computer: Windows would ask that one as soon as it is shown */
};

/*
 * Old groups have "CALC.EXE" alone, and beside it where the icon is from:
 * C:\WINDOWS\CALC.EXE. Then that is the program.
 */
BOOL GroupIn_Complete(GROUPREC *pg);

/*
 * Another folder for programs, working folders and icons: C:\VOICE becomes
 * D:\Old\VOICE, and C:\VOICE2 stays. What a program is told stays, too.
 * Returns how many items have changed.
 */
UINT GroupIn_ReplaceFolder(GROUPREC *pg, const WCHAR *pszFrom, const WCHAR *pszTo);

/* How an item stands to those in the group already, and to those before it. */
enum {
    TWIN_NONE,
    TWIN_SAME,          /* the same name, program, arguments and working folder; or the same file */
    TWIN_NAME           /* the name only: it gets a number */
};

/* What is shown of an item, and what is then made of it: nothing is looked up a second time. */
typedef struct TAKEITEM {
    BOOL   fTake;
    BOOL   fWanted;     /* fTake, if nothing like it were here already */
    int    nState;      /* ITEM_* */
    int    nTwin;       /* TWIN_* */
    WCHAR *pszProgram;  /* what the shortcut would start; NULL for ITEM_BARE */
} TAKEITEM;

/* Fills in nState and pszProgram. FALSE if there is no memory. */
BOOL GroupIn_LookAt(const GROUPITEM *pi, TAKEITEM *pt);

/* Fills in nTwin of all. pgThere is the group they would be added to, or NULL for a new one. */
void GroupIn_FindTwins(const GROUPREC *pg, TAKEITEM *pTake, const PMGROUP *pgThere);

/* The same between two that are both still to be made: nTwin of the second gets worse, never better. */
void GroupIn_CompareTwo(const GROUPITEM *piFirst, const TAKEITEM *ptFirst, const GROUPITEM *pi, TAKEITEM *pt);

/*
 * The name the new group will have: that of the old one, if it can be one
 * and is free. One called Startup is never the real one, or its programs
 * would run at the next sign-in. FALSE if there is none.
 */
BOOL GroupIn_GetName(const WCHAR *pszTitle, WCHAR *pszOut, UINT cchOut);

/* The group with this title that is here already, and can be added to; NULL if there is none. */
PMGROUP *GroupIn_FindHere(const WCHAR *pszTitle);

/*
 * Makes a new group with the items that are to be taken, in their order.
 * pszName is from GroupIn_GetName. If nothing can be made, the folder goes
 * again. The two counts are of items. TRUE if there is a group.
 */
BOOL GroupIn_Make(const GROUPREC *pg, const TAKEITEM *pTake, const WCHAR *pszName, UINT *pcMade, UINT *pcFailed);

/* Adds them to one that is here. If its order is the user's own, they come behind all others. */
BOOL GroupIn_AddTo(const GROUPREC *pg, const TAKEITEM *pTake, PMGROUP *pgThere, UINT *pcMade, UINT *pcFailed);
