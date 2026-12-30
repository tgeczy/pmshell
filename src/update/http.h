/*
 * HTTP.H
 *   Gets a page or a file from a web server, with what Windows has for it.
 *   Used by PMShell and by File Manager, so it needs neither of them.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include <windows.h>

typedef struct HTTPGET {
    const WCHAR *pszUrl;        /* "http://" or "https://" */
    const WCHAR *pszAgent;      /* how we call ourselves */
    const WCHAR *pszUser;       /* NULL if there is none; the password goes with it */
    const WCHAR *pszPassword;
    DWORD        cbMax;
    WCHAR       *pszEnd;        /* NULL, or gets the address it came from in the end */
    DWORD        cchEnd;
    BYTE        *pb;            /* what came; to be freed with HeapFree, of the heap of the process */
    DWORD        cb;
} HTTPGET;

/*
 * Waits until it is there, so it is for a thread of its own. Returns 0, an
 * error of Windows, or the answer of the server if it was not 200.
 *
 * If the server sends us on to another address, that is followed, but
 * never from a secure one to one that is not. With a name and a password it
 * is not followed: the answer is 3xx then, and pszEnd has the address. So
 * they reach nobody but the server they were meant for.
 */
DWORD Http_Get(HTTPGET *pGet);
