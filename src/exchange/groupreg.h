/*
 * GROUPREG.H
 *   The groups that Program Manager of Windows NT has in the registry, for
 *   this user and for all. They are only read. Windows since NT 4 has them
 *   there only if somebody has used the old Program Manager, or has opened
 *   a .reg file with groups.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "groupsource.h"

/* The key with the groups of this user, or of all; NULL if there is none. For g_sysint. */
HKEY GroupReg_Open(BOOL fShared);

/* Adds them all. FALSE only if there is no memory. */
BOOL GroupReg_AddGroups(GROUPSOURCE *ps);
