/********************************************************************

   wfbook.h

   The help: the book, winfile.chm, and the list of keys.

   File Manager came with a WINFILE.HLP, which Windows has had no viewer
   for since Windows Vista.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/*
 * Shows the book at the page for a help context, see wfhelp.h, or where it
 * begins if that is 0. Without the book the list of keys is shown.
 */
VOID BookShow(HWND hwndOwner, DWORD dwHelpContext);

/* Shows all keys: those in the menus, as they stand there, and the others. */
VOID BookShowKeys(HWND hwndOwner);
