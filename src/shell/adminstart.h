/*
 * ADMINSTART.H
 *   "Always run PMShell as administrator", from F3. Windows starts the shell
 *   without those rights, so the first PMShell starts another one that has
 *   them, and makes way for it. Windows asks once, when the box is checked,
 *   and never at sign-in: there is no screen reader yet to read a question.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * TRUE if another PMShell has started as administrator, and this one is to
 * end. FALSE if that is not wanted, not needed or not possible: then this
 * one goes on, for there has to be a shell.
 */
BOOL AdminStart_Switch(BOOL fShell);

/* In the one that has been started so: it is there. */
void AdminStart_TellThere(void);

/* Says so in a balloon if it is wanted, and this one has the rights not. */
void AdminStart_Tell(void);

/* The setting has changed, or PMShell has started: the task that starts it so without a question is made, or goes. */
void AdminStart_Update(void);
