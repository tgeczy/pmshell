/*
 * REGTEXT.H
 *   .reg files, as regedit saves them: both the one of Windows NT 4 and the
 *   one since Windows 2000. Only the groups of Program Manager are taken out
 *   of them. Nothing of it ever goes into the registry here.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "groupsource.h"

BOOL RegText_IsOne(const BYTE *pb, UINT cb);

/* Every group in it. One whose contents regedit has left out is added as well, as one that is not there. */
BOOL RegText_AddGroups(GROUPSOURCE *ps, const BYTE *pb, UINT cb);
