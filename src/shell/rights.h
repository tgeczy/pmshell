/*
 * RIGHTS.H
 *   What PMShell may do on this computer, and how something is done that
 *   takes the rights of an administrator.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

typedef enum RIGHTS {
    RIGHTS_NONE,        /* the account is not an administrator's */
    RIGHTS_ONREQUEST,   /* it is, but Windows holds them back until the user agrees */
    RIGHTS_FULL         /* they are there: Windows XP, no User Account Control, or started as administrator */
} RIGHTS;

RIGHTS Rights_Get(void);

/* TRUE if Windows would hold them back, and does not for this PMShell. */
BOOL Rights_AreRaised(void);

/* Switches on one that an administrator has, but that is off to begin with, such as SE_SHUTDOWN_NAME. */
BOOL Rights_Enable(const WCHAR *pszPrivilege);

/* The user's SID as text. */
BOOL Rights_GetUserSid(WCHAR *pszOut, UINT cchOut);

/*
 * Starts PMShell once more as administrator with these arguments and waits
 * until it ends. Windows asks the user first. Returns what it ended with, or
 * RIGHTS_REFUSED. Any thread may call it.
 */
#define RIGHTS_REFUSED  ((DWORD)-1)
DWORD Rights_RunAsAdmin(const WCHAR *pszArgs);
