/*
 * SAFENAME.H
 *   A name that came from elsewhere, from a server or out of an old group
 *   file, as the name of a file here. File Manager uses it, too.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include <windows.h>

/*
 * Makes a name of it that Windows can have for a file, without any path in
 * it: "..\\a:b" becomes ".._a_b", and NUL becomes _NUL. What is there stays as
 * it is if it is good already. cch is the room, with the zero.
 */
void SafeName_Make(WCHAR *pszName, UINT cch);
