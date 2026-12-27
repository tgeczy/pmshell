/*
 * SHORTCUT.H
 *   Shortcut files, the .lnk files that program items are, and .url
 *   files, which are shortcuts to a page.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * Writes a shortcut file that runs the command line, over an older one
 * if there is one. The program will start in its own folder.
 */
BOOL Shortcut_Create(const WCHAR *pszLinkFile, const WCHAR *pszCommand);

/* TRUE if the shortcut itself asks for its program to run as administrator. */
BOOL Shortcut_IsForAdmin(const WCHAR *pszLinkFile);

/*
 * The shortcut's own key, as its properties show it: what RegisterHotKey
 * takes. FALSE if it has none, or one that would take a plain letter from
 * every program. It only reads the file, so any thread may ask.
 */
BOOL Shortcut_GetKey(const WCHAR *pszLinkFile, UINT *pfModifiers, UINT *pvkKey);
