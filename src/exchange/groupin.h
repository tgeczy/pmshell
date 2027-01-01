/*
 * GROUPIN.H
 *   From a group in memory to one of the Start Menu. It is always a new
 *   folder: nothing that is there is added to, replaced or renamed. What
 *   an old group says of programs is only text until then; none is started,
 *   and no other computer is asked for one.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "grouprec.h"

/* Keys that items have here already are not taken from them: wKey is 0 then, and fKeyTaken says so. */
void GroupIn_CheckKeys(GROUPREC *pg);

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

int  GroupIn_StateOf(const GROUPITEM *pi);

/* For ITEM_FOUND: the program it would be. pszOut has MAX_PATH. */
BOOL GroupIn_FindBare(const GROUPITEM *pi, WCHAR *pszOut);

/*
 * The name the new group will have: that of the old one, if it can be one
 * and is free. One called Startup is never the real one, or its programs
 * would run at the next sign-in. FALSE if there is none.
 */
BOOL GroupIn_GetName(const WCHAR *pszTitle, WCHAR *pszOut, UINT cchOut);

/*
 * Makes the group, with those items for which pfTake is TRUE, in their
 * order. pszName is from the function above. If it cannot be made, what
 * was made of it goes again. pcFailed gets how many items Windows refused.
 */
BOOL GroupIn_Make(const GROUPREC *pg, const BOOL *pfTake, const WCHAR *pszName, UINT *pcFailed);
