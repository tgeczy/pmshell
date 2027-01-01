/*
 * SETMODERN.H
 *   The settings of Windows 10 and 11, out of the file by which Settings
 *   itself finds them.
 *
 *   Windows has more than one such file, and their names differ from
 *   version to version. The one of use says for each setting by which word
 *   after "ms-settings:" its page is opened. Older versions of Windows 10
 *   may have none.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "setlist.h"

/* Turns a name such as "@{windows?ms-resource:...}" into words. FALSE if there are none. */
typedef BOOL (*PFNLOADWORDS)(const WCHAR *pszName, WCHAR *pszOut, UINT cchOut);

/*
 * Adds the settings of one such file, which is in memory: cb bytes in UTF-8.
 * Only what it takes is read, and all the rest is passed over. Returns how many settings
 * it says how to open; 0 if it is another file.
 */
UINT SetModern_ReadText(SETLIST *psl, const char *pText, UINT cb, PFNLOADWORDS pfnLoad);

/* Adds those of this Windows, if it has any. */
void SetModern_Read(SETLIST *psl);
