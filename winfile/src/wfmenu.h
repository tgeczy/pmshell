/********************************************************************

   wfmenu.h

   The Applications key on a file: File Manager's own short menu, and in
   it "Open With" and the whole menu that Windows has for the file,
   with what 7-Zip and other programs have added to it.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>
#include <shlobj.h>

/*
 * "winfile.exe /folder PATH" is how Windows starts File Manager for a
 * folder or a drive while PMShell is the shell.
 */
#define FOLDER_SWITCH   L"/folder"

/* PMShell's Windows+E: the keyboard begins on the drives, as in Explorer's This PC. */
#define DRIVES_SWITCH   L"/drives"

/*
 * The same with a folder that was chosen in the settings: "/start PATH".
 * If it is not there now, on a drive that is not connected, it begins at
 * the drives. Unlike with /folder, where it ends is remembered.
 */
#define START_SWITCH    L"/start"

/* The menu of the empty spot of the desktop, and nothing else: "/desktopmenu X Y"; see wfdeskmenu.h. */
#define DESKMENU_SWITCH L"/desktopmenu"

/* TRUE if the folder can be opened; if not, the user has been told why. */
BOOL MenuCheckFolder(LPCWSTR pszFolder);

/*
 * TRUE if the tree leaves out this folder of the folder pszPattern is for,
 * "C:\\Users\\me\\*.*", because it is hidden or a junction; *pdwAttrs is
 * then what it is. One that was asked for is shown all the same: File
 * Manager used to go to the last folder on the way that it showed.
 */
BOOL MenuIsLeftOut(LPCWSTR pszPattern, LPCWSTR pszName, DWORD dwShown, DWORD *pdwAttrs);

/*
 * What Windows has for the selected files as one: IID_IContextMenu, their
 * menu, or IID_IDataObject. NULL if they are not all in one folder.
 */
VOID *MenuGetShellObject(HWND hwnd, REFIID riid);

/* Puts "Open With" under Edit in the File menu. */
VOID MenuAddOpenWith(HMENU hmenu);

/* The window of Windows that asks which program is to open the selected file. */
VOID MenuOpenWith(HWND hwnd);

/*
 * Shows a menu of Windows that is not for files, and does what is chosen.
 * FALSE if nothing was; *pfEmpty is TRUE if there was nothing in it. The
 * menu is released.
 */
BOOL MenuTrackOther(IContextMenu *pMenu, LPCWSTR pszTitle, INT x, INT y, BOOL *pfEmpty);

/*
 * Shows the menu with both additions, "Open With" and all that Windows
 * and other programs have for the files, and does what is chosen of these. Returns the command if it was one of File Manager's.
 */
DWORD MenuTrack(HMENU hmenu, INT x, INT y, HWND hwnd);
