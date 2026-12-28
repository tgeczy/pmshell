/*
 * NOTIFY.H
 *   Balloons: the short messages a program shows from its icon in the
 *   notification area. The last ones are kept, so that one that came at a
 *   bad moment can be read again with Windows+N, see traydlg.h. Toasts,
 *   the newer kind of notification, are shown the same way, see toast.h.
 *
 *   A balloon is the system's own balloon tip, which screen readers read
 *   out by themselves, wherever the keyboard is.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* How long one is up while others wait, in milliseconds. The last has the time Windows is set to. */
#define NOTE_TURN   3000

typedef struct NOTE {
    DWORD idNote;           /* ours; never used twice, never 0 */
    DWORD idIcon;           /* whose it is, see tray.h; 0 for a toast */
    DWORD dwCame;           /* when, by GetTickCount */
    BOOL  fTakenBack;       /* by its program, or opened from the list: not to be shown any more */
    DWORD dwFlags;          /* NIIF_*; the low bits say which picture */
    WCHAR szTitle[64];
    WCHAR szText[512];
    WCHAR szApp[130];       /* of a toast: the app, by Windows' name for it, or "" */
    UINT  idCommand;        /* of one of ours: the command of the frame it stands for, or 0 */
    WCHAR szOpen[8];        /* of one of ours: the drive to open, or "" */
} NOTE;

/*
 * Shows a balloon; those that come together take turns. No text takes
 * back the icon's own, the one that is up and those that wait.
 */
void Notify_Show(DWORD idIcon, const WCHAR *pszTitle, const WCHAR *pszText, DWORD dwFlags);

/* The same for a toast; the text, the title and the app are taken from *pn. */
void Notify_ShowToast(const NOTE *pn);

/* What a click on the balloon does: its program is told, or the app of a toast is opened. */
void Notify_Click(DWORD idNote);

/* Takes the balloon away, and shows none of those that wait. */
void Notify_Stop(void);

/*
 * The balloons there were, the newest first, counted from 0; NULL after
 * the last one kept, or the last one the settings have not cleared.
 */
const NOTE *Notify_Get(UINT iNote);
