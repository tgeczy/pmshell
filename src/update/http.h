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

/* Takes a file as it comes, piece by piece. cbAll is all of it, or 0 if the server does not say. Anything but 0 as the
 * answer ends it, with that as the error. */
typedef DWORD (WINAPI *HTTPSINK)(void *pv, const BYTE *pb, DWORD cb, ULONGLONG cbAll);

/* Gives a file piece by piece: 0 with *pcb at 0 is its end, and anything but 0 ends it, with that as the error. With pb
 * NULL it begins again at the start; that always comes first. */
typedef DWORD (WINAPI *HTTPSOURCE)(void *pv, BYTE *pb, DWORD cbMax, DWORD *pcb);

typedef struct HTTPGET {
    const WCHAR *pszUrl;        /* "http://" or "https://" */
    const WCHAR *pszAgent;      /* how we call ourselves */
    const WCHAR *pszMethod;     /* NULL for "GET"; with another one, being sent on is not followed either */
    const WCHAR *pszHeaders;    /* NULL, or lines of our own, each with its end */
    const char  *pszBody;       /* NULL, or what is sent along */
    const WCHAR *pszUser;       /* NULL if there is none; the password goes with it */
    const WCHAR *pszPassword;
    HTTPSOURCE   pfnSource;     /* NULL, or a file that is sent along, of cbSource bytes, and pszBody is not */
    void        *pvSource;
    ULONGLONG    cbSource;
    DWORD        dwStatus;      /* gets the answer of the server, 0 if there was none: errors of Windows may have the same numbers */
    DWORD        dwScheme;      /* gets how we have proved who we are. Given back with the next question to this server,
                                   that one proves it at once if it can, and a file does not go over twice. */
    DWORD        cbMax;         /* for pb */
    volatile LONG *pcbDone;     /* NULL, or gets how much has come to pb so far */
    HTTPSINK     pfnSink;       /* NULL, or gets it all, and nothing goes to pb */
    void        *pvSink;
    WCHAR       *pszEnd;        /* NULL, or gets the address it came from in the end */
    DWORD        cchEnd;
    BYTE        *pb;            /* what came; to be freed with HeapFree, of the heap of the process */
    DWORD        cb;
} HTTPGET;

/*
 * Waits until it is there, so it is for a thread of its own. Returns 0, an
 * error of Windows, or the answer of the server if it was not 200 or 207.
 *
 * If the server sends us on to another address, that is followed, but
 * never from a secure one to one that is not. With a name and a password it
 * is not followed: the answer is 3xx then, and pszEnd has the address. So
 * they reach nobody but the server they were meant for.
 */
DWORD Http_Get(HTTPGET *pGet);
