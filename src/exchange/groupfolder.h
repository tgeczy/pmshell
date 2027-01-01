/*
 * GROUPFOLDER.H
 *   Groups as a folder of shortcuts: how PMShell exchanges them with itself,
 *   and with the Start Menu of any Windows since 95. Each group is a folder.
 *   Beside them lies groups.ini, which has the names and the order; without
 *   it the names are those of the folders, and the order is by name.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "groupsource.h"
#include "model.h"

/*
 * Adds every folder with items below this one. Links to other folders are
 * not followed, and it ends after FOLDERS_MOST folders or when the source is
 * full: somebody may choose a whole drive. FALSE only without memory.
 */
#define FOLDERS_MOST    2000

BOOL GroupFolder_AddGroups(GROUPSOURCE *ps, const WCHAR *pszFolder);

/* Writes a group into this folder, which is a new one. pcLeft gets how many of its items could not be copied. */
BOOL GroupFolder_Write(const PMGROUP *pg, const WCHAR *pszFolder, UINT *pcLeft);
