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

#include "toastxml.h"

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
    UINT  idToast;          /* Windows' number for it, see toastdb.h; 0 if it is not known */
    UINT  cButtons;         /* it has */
    UINT  idCommand;        /* of one of ours: the command of the frame it stands for, or 0 */
    WCHAR szOpen[8];        /* of one of ours: the drive to open, or "" */
    WCHAR szSound[NOTE_SOUND];  /* the event of Windows whose sound a toast wants, or "" for the usual one */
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

/*
 * A button of it is pressed; the toast has what was typed and chosen. TRUE
 * if a program comes to the front. If not, the notification is seen to, and
 * gone from the list.
 */
struct TOAST;
struct TOASTACTION;
BOOL Notify_Press(DWORD idNote, const struct TOAST *pt, const struct TOASTACTION *pa);

/* Only opens the app; pszApp is Windows' name for it. */
void Notify_OpenApp(const WCHAR *pszApp);

/* What its sender says it is: NIIF_INFO, NIIF_WARNING or NIIF_ERROR; or NIIF_NONE. */
DWORD Notify_GetKind(const NOTE *pn);

/*
 * Its title as it is shown: "Warning: Disk", so that nobody has to see the
 * picture for it. Without a kind it is the title that was sent, or "".
 */
#define NOTE_TITLE  96
void Notify_GetTitle(const NOTE *pn, WCHAR *pszOut, UINT cchOut);

/* Takes the balloon away, and shows none of those that wait. */
void Notify_Stop(void);

/*
 * The balloons there were, the newest first, counted from 0; NULL after
 * the last one kept, or the last one the settings have not cleared.
 */
const NOTE *Notify_Get(UINT iNote);
