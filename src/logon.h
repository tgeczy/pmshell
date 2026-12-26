/*
 * LOGON.H
 *   What Windows starts when the user signs in: Explorer alone, or
 *   PMShell beside it.
 *
 *   PMShell is started by a shortcut in the user's own Startup group,
 *   as any other program is. It can be seen there and deleted there,
 *   and it needs neither the registry nor administrator rights.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

typedef enum LOGONCHOICE {
    LOGON_EXPLORER,     /* Windows as it comes */
    LOGON_PMSHELL       /* PMShell opens beside Explorer */
} LOGONCHOICE;

LOGONCHOICE Logon_GetChoice(void);

/* FALSE if it could not be done; then everything is as it was. */
BOOL Logon_SetChoice(LOGONCHOICE choice);
