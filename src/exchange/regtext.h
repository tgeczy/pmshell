/*
 * REGTEXT.H
 *   .reg files, as regedit saves them: both the one of Windows NT 4 and the
 *   one since Windows 2000. Only the groups of Program Manager are taken out
 *   of them. Nothing of it ever goes into the registry here.
 *
 *   Those that are written here have at most REGGROUP_MOST bytes for a
 *   group: the regedit of Windows 2000 takes 16,384 and leaves out 20,000,
 *   without a word, and then Program Manager complains at every start.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "groupsource.h"

BOOL RegText_IsOne(const BYTE *pb, UINT cb);

#define REGGROUP_MOST   16384

typedef struct REGGROUP {
    WCHAR szName[MAX_PATH];
    BYTE *pb;
    UINT  cb;
} REGGROUP;

/*
 * A new file with these groups, and the lines that show them in Program
 * Manager. Those are numbered from uNumber on, which is to be a high one:
 * another group of that computer with the same number would vanish.
 */
BOOL RegText_Write(const WCHAR *pszFile, const REGGROUP *pGroups, UINT cGroups, UINT uNumber);

/* Every group in it. One whose contents regedit has left out is added as well, as one that is not there. */
BOOL RegText_AddGroups(GROUPSOURCE *ps, const BYTE *pb, UINT cb);
