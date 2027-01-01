/*
 * DESKS.H
 *   More than one desktop when PMShell is the shell: sets of windows, of
 *   which one is on the screen. The windows of the others are hidden, and
 *   nothing else runs for it. With one desktop there is nothing at all.
 *
 *   A window that is hidden for this carries a mark with the number of its
 *   desktop. The mark is on the window itself, so that if PMShell ends in
 *   a crash the next one finds them all and shows them again.
 *
 *   What is PMShell's own is on every desktop, and so is a window that
 *   cannot be hidden, because its program has more rights.
 *
 *   Not to be mixed up with the Desktop of desktop.h, which is a folder.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#define DESKS_MAX   20      /* the user may allow fewer, on F3 */

/* Which keys go with the arrows, D and F4; the order is that of the list on F3. */
enum {
    DESKKEYS_NONE,
    DESKKEYS_WINCTRL,
    DESKKEYS_WINCTRLALT,
    DESKKEYS_WINCTRLSHIFT,
    DESKKEYS_COUNT
};

/* How many there are, and which one is on the screen, from 1. */
UINT Desks_Count(void);
UINT Desks_Current(void);

/* One more, after the last, and there. */
void Desks_New(void);

/* The same, for a list that is in front itself; see Desks_GoFrom. */
void Desks_NewFrom(HWND hwndFront);

/* To the one before or after; it goes round. */
void Desks_Step(int nStep);

/* To this one. hwnd comes to the front there, or if it is NULL the window that was used last. */
void Desks_GoTo(UINT nDesk, HWND hwnd);

/* The same, for a list that is in front itself: hwndFront was before it, and is gone back to later. */
void Desks_GoFrom(HWND hwndFront, UINT nDesk, HWND hwnd);

/* Brings a window to the front, wherever it is. */
void Desks_SwitchTo(HWND hwnd);

/* This one goes; its windows move over to the one before it. */
void Desks_Close(void);

/* No more than this from now on: the windows of those after it move to it. */
void Desks_LimitTo(UINT cMost);

/* Every window is shown again, and there is one desktop. Also for what a PMShell has left that crashed. */
void Desks_ShowAll(void);

/* The desktop of a window that is hidden for this, or 0. */
UINT Desks_GetOf(HWND hwnd);

/* The windows of the other desktops that a list of open windows would show, one desktop after the other. */
UINT Desks_ListAway(HWND *phwnd, UINT cMax);

/* A window has come to the front, maybe by itself: if it is hidden on another desktop, we go there. */
void Desks_OnFront(HWND hwnd);

/* The keys are taken or given back; again after a setting has changed. With only one desktop allowed there are none. */
void Desks_TakeKeys(BOOL fTake);

/* The key that makes a new desktop, without what is held with it. */
UINT Desks_GetNewKey(void);

/*
 * What runs apps takes the keys of Windows' own desktops as it starts, and
 * does nothing with them. So with TRUE they are taken before that, even with
 * one desktop, and with FALSE given back when it has gone.
 */
void Desks_HoldKeys(BOOL fHost);

/* Asks again for those that something else had. */
void Desks_RetryKeys(void);

/* Asks what to do, with a menu: go to one of them, a new one, close this one. */
void Desks_AskMenu(void);

/* "Desktop &2, 3 windows": what the menu calls it. */
void Desks_GetLine(UINT nDesk, WCHAR *pszOut, UINT cchOut);

/* "Desktop 2 of 3". */
void Desks_GetText(WCHAR *pszOut, UINT cchOut);
