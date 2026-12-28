/*
 * FOLDERTALK.H
 *   Opening folders for other programs, on Windows XP.
 *
 *   There Windows does not start a program for a folder. It asks the shell
 *   in a conversation (DDE), whose name and words are in the registry
 *   under "Folder". If nobody answers, Explorer is started all the same,
 *   but the user is told that the folder cannot be found, and a program
 *   that has ended by then gets no window at all. So PMShell answers.
 *
 *   A folder that File Manager opens does not come this way; see openreg.h.
 *   What does: Control Panel, the Recycle Bin and other places without a
 *   path, "Explore" and "Search", and all of it if Explorer opens folders.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Begins or stops listening. Only shellplace.c calls it. */
void FolderTalk_Listen(BOOL fListen);

/*
 * Does what one line asks: [ViewFolder("path", :handle:process, show)], or
 * the same with ExploreFolder or FindFolder. FALSE if it is something else.
 */
BOOL FolderTalk_Answer(const WCHAR *pszLine);

/*
 * The name that Explorer opens a place by, such as ::{...} for the Recycle
 * Bin, from the item list that another program has shared: ":handle:process".
 */
BOOL FolderTalk_NameShared(const WCHAR *pszShared, WCHAR *pszOut, UINT cchOut);
