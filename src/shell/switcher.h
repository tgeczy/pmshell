/*
 * SWITCHER.H
 *   Alt+Tab when PMShell is the shell: a list of the open windows.
 *
 *   The list itself has the keyboard while Alt is held, and a window
 *   comes to the front only when Alt is let go. That matters twice: a
 *   screen reader reads the list like any other, and a program that
 *   takes hold of the keyboard whenever it is in front, as some games
 *   do, can be passed over.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * Opens the list, or moves on in it: nStep is 1 or -1. With fStays the
 * list waits for Enter instead of for Alt to be let go.
 */
void Switcher_Step(int nStep, BOOL fStays);

/* Closes the list and leaves the user where they were. */
void Switcher_Cancel(void);

/* TRUE if the message was the list's own, and is done with. */
BOOL Switcher_PreTranslate(const MSG *pmsg);
