/*
 * GROUPSOURCE.H
 *   The old groups that files have in them: .GRP files themselves, and
 *   PROGMAN.INI, which is a list of some. The groups of such a list are
 *   taken from the folder it lies in, wherever they have been before, so
 *   that a copy of an old Windows folder is enough.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "grouprec.h"

typedef struct GROUPFOUND {
    WCHAR     szFile[MAX_PATH];
    BYTE     *pb;
    UINT      cb;
    int       nResult;      /* GRP_* */
    GROUPREC *pg;           /* NULL unless that is GRP_READ */
} GROUPFOUND;

typedef struct GROUPSOURCE {
    GROUPFOUND *pFound;
    UINT        cFound;
    UINT        cRoom;
} GROUPSOURCE;

/* One file, of either kind; begin with a source that is all zero. FALSE only if there is no memory. */
BOOL GroupSource_Add(GROUPSOURCE *ps, const WCHAR *pszFile);

/* Reads them all, again if need be, with the text in this code page. Returns how many are groups. */
UINT GroupSource_Read(GROUPSOURCE *ps, UINT uCodePage);

/* TRUE if the code page matters for one of them. */
BOOL GroupSource_HasCodePage(const GROUPSOURCE *ps);
void GroupSource_Free(GROUPSOURCE *ps);
