/********************************************************************

   wfdeskmenu.h

   The menu of the empty spot of the desktop, with what programs have
   added to it: Explorer's desktop has it, and PMShell has none to
   click on. "winfile.exe /desktopmenu X Y" shows it there, does what is
   chosen, and ends; no window of File Manager comes up. PMShell does not
   show it itself, since it brings code of other programs along.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* TRUE if that is what this run is for, and then it has been done. */
BOOL DeskMenuRun(HINSTANCE hInst, LPCWSTR pszCmdLine);
