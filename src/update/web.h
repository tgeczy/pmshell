/*
 * WEB.H
 *   Gets a file from the web over a secure connection, with what Windows
 *   has for it. Windows XP has the library, but not the kind of connection
 *   that GitHub asks for.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * Waits until it is there, so it is for a thread of its own. Returns 0
 * and the bytes, to be freed with Mem_Free, or what went wrong: an error
 * of Windows, or the answer of the server if it was not 200. pcbDone is
 * NULL, or gets how much has come so far.
 */
DWORD Web_Get(const WCHAR *pszUrl, DWORD cbMax, BYTE **ppb, DWORD *pcb, volatile LONG *pcbDone);

/* TRUE if it is the kind of failure that comes of an old Windows. */
BOOL  Web_IsTooOld(DWORD dwError);
