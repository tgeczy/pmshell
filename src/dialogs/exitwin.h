/*
 * EXITWIN.H
 *   The Exit Windows dialog: shut down, restart, sign out and the rest.
 *
 *   PMShell has its own because the one inside shell32 has no documented
 *   name, and called where it cannot show itself it was seen to sign the
 *   user out without asking. Here nothing happens until the user has
 *   chosen and pressed OK.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * What a way to leave Windows, one of EXITWIN_*, is called on a menu or a
 * button, with & before its letter. Windows XP said "Turn off" and
 * "Stand by" on its buttons, and so do ours. FALSE if this computer cannot do it now.
 */
BOOL ExitWin_GetName(int nHow, BOOL fButton, WCHAR *pszOut, UINT cchOut);

/*
 * For the dialog, in either look: when the user goes on to another program it
 * closes, as Explorer's does, and nothing is done.
 */
void ExitWin_CloseBehind(HWND hwndDlg, UINT uMsg, WPARAM wParam);

/* Shows the dialog and does what the user chose; Cancel does nothing. */
void ExitWin_Ask(HWND hwndOwner);

/* Leaves Windows in that way, one of EXITWIN_*, and tells the user if it cannot be done. */
void ExitWin_Leave(HWND hwndOwner, int nHow);
