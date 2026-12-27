/********************************************************************

   wfapps.h

   Files that an app of the Microsoft Store opens, when PMShell is the
   shell: an app cannot start then unless PMShell gets it ready.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* TRUE if PMShell has opened it.  FALSE for all else: it is to be opened as ever. */
BOOL AppsOpen(LPCWSTR pszFile, LPCWSTR pszParms, LPCWSTR pszDir);
