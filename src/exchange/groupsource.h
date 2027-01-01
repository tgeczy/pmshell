/*
 * GROUPSOURCE.H
 *   Where old groups are: .GRP files, PROGMAN.INI, which is a list of some,
 *   the registry of this computer, and .reg files saved from one. The
 *   groups of a PROGMAN.INI are taken from the folder it lies in, wherever
 *   they have been before, so that a copy of an old Windows folder is enough.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "grouprec.h"

typedef struct GROUPFOUND {
    WCHAR     szFile[MAX_PATH];     /* or the name it has in the registry */
    BOOL      fShared;              /* there for all users of that computer */
    BYTE     *pb;
    UINT      cb;
    int       nResult;      /* GRP_* */
    BOOL      fReady;       /* pg was there from the beginning, and has no bytes */
    GROUPREC *pg;           /* NULL unless that is GRP_READ */
} GROUPFOUND;

typedef struct GROUPSOURCE {
    GROUPFOUND *pFound;
    UINT        cFound;
    UINT        cRoom;
    BOOL        fMore;      /* there was more than can be taken at a time */
} GROUPSOURCE;

/* One file, of either kind; begin with a source that is all zero. FALSE only if there is no memory. */
BOOL GroupSource_Add(GROUPSOURCE *ps, const WCHAR *pszFile);

/* The bytes of one, which belong to the source from now on. pb may be NULL: a group that is named, but is not there. */
BOOL GroupSource_AddBytes(GROUPSOURCE *ps, const WCHAR *pszName, BYTE *pb, UINT cb, BOOL fShared);

/* A group that is in memory already, and belongs to the source from now on. */
BOOL GroupSource_AddReady(GROUPSOURCE *ps, GROUPREC *pg);

/* No more than so many groups at a time. */
BOOL GroupSource_IsFull(const GROUPSOURCE *ps);

/* Reads them all, again if need be, with the text in this code page. Returns how many are groups. */
UINT GroupSource_Read(GROUPSOURCE *ps, UINT uCodePage);

/* TRUE if the code page matters for one of them. */
BOOL GroupSource_HasCodePage(const GROUPSOURCE *ps);
void GroupSource_Free(GROUPSOURCE *ps);
