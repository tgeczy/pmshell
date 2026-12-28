/*
 * ADMINTASK.H
 *   A task of the Task Scheduler that starts PMShell with the rights of an
 *   administrator. It is the one way Windows has to do so at every sign-in
 *   without asking each time. Making it takes those rights, starting it
 *   does not. It has no time of its own: only PMShell starts it.
 *
 *   For Windows Vista and later, with User Account Control on.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* FALSE if there is none, or it is for a PMShell in another folder. */
BOOL AdminTask_Run(const WCHAR *pszArgs);

/* Makes it, unless it is there and right. */
BOOL AdminTask_Make(void);
void AdminTask_Remove(void);
