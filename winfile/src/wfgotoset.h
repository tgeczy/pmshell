/********************************************************************

   wfgotoset.h

   What Go To looks through: the drives chosen in the preferences.

   They are kept in winfile.ini as they always were, CachedPath, with a
   semicolon between them. A folder can stand there as well; it is shown
   in the list with the drives.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Reads the settings of Go To from winfile.ini; to be called before anything is saved. */
VOID GotoReadSettings(VOID);

/* Puts all drives there are now into the list, with a check mark at the chosen ones. */
VOID GotoFillDrives(HWND hwndList);

/* Takes over what is checked. TRUE if it is something else than before. */
BOOL GotoSaveDrives(HWND hwndList);

/* wfgoto.cpp: reads the names of the folders again, if they have been read at all. */
VOID GotoReadAgain(VOID);

#ifdef __cplusplus
}
#endif
