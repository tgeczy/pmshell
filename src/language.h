/*
 * LANGUAGE.H
 *   Windows+Space: the next keyboard language, in the program the user is in.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Goes to the next one and gives its name; with only one, that one's. FALSE if it cannot be told. */
BOOL Language_Next(WCHAR *pszName, UINT cchName);
