/*
 * GROUPREG.H
 *   The groups that Program Manager of Windows NT has in the registry, for
 *   this user and for all. Windows since NT 4 has them there only if somebody
 *   has used the old Program Manager, or has opened a .reg file with groups.
 *   They are only read, but that the user may have those of their own
 *   deleted after an import. Those of all users stay.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "groupsource.h"

/* The key with the groups of this user, or of all; NULL if there is none. For g_sysint. */
HKEY GroupReg_Open(BOOL fShared);

/*
 * Deletes one of this user's groups, if it is still the one with these
 * bytes, and its line in the list of Program Manager. For g_sysint.
 */
BOOL GroupReg_Delete(const WCHAR *pszGroup, const BYTE *pb, UINT cb);

/* Adds them all. FALSE only if there is no memory. */
BOOL GroupReg_AddGroups(GROUPSOURCE *ps);
