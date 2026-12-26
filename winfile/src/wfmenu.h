/********************************************************************

   wfmenu.h

   The Applications key on a file: File Manager's own short menu, and in
   it "Open With..." and the whole menu that Windows has for the file,
   with what 7-Zip and other programs have added to it.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* Puts "Open With..." under Edit in the File menu. */
VOID MenuAddOpenWith(HMENU hmenu);

/* Asks which program is to open the selected file. */
VOID MenuOpenWith(HWND hwnd);

/*
 * Shows the menu with both additions, and does what is chosen from the
 * Windows menu. Returns the command if it was one of File Manager's.
 */
DWORD MenuTrack(HMENU hmenu, INT x, INT y, HWND hwnd);
