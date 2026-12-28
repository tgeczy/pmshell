/*
 * VIEWER.H
 *   Shows a help file, a .chm, in the viewer of Windows.
 *
 *   PMShell and its File Manager both use this. Each has a book of its
 *   own, which lies beside the program.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include <windows.h>

/* The full name of a book that lies beside the program. FALSE if that cannot be said. */
BOOL Viewer_GetBook(const WCHAR *pszName, WCHAR *pszBook, UINT cchBook);

/*
 * The command that shows the book, at the page pszPage, or at its first one
 * if that is NULL. FALSE if there is no such book.
 */
BOOL Viewer_GetCommand(const WCHAR *pszBook, const WCHAR *pszPage, WCHAR *pszCommand, UINT cchCommand);

/* The window of the viewer that shows the book with this title now, or NULL. */
HWND Viewer_FindOpen(const WCHAR *pszTitle);
