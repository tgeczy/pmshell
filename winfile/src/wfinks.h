/********************************************************************

   wfinks.h

   The colours of the names of files that are compressed, encrypted or have several names.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* For the background that windows have: each can be told apart and read on it. */
COLORREF InkOf(DWORD dwAttrs);
