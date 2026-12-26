/*
 * SHORTCUT.H
 *   Shortcut files, the .lnk files that program items are.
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
