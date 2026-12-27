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

typedef struct NOTE {
    DWORD idNote;           /* ours; never used twice, never 0 */
    DWORD idIcon;           /* whose it is, see tray.h; 0 for a toast */
    DWORD dwFlags;          /* NIIF_*; the low bits say which picture */
    WCHAR szTitle[64];
    WCHAR szText[512];
    WCHAR szApp[130];       /* of a toast: the app, by Windows' name for it, or "" */
} NOTE;

/* Shows a balloon in place of the one before. No text takes the icon's own balloon away. */
void Notify_Show(DWORD idIcon, const WCHAR *pszTitle, const WCHAR *pszText, DWORD dwFlags);

/* The same for a toast; the text, the title and the app are taken from *pn. */
void Notify_ShowToast(const NOTE *pn);

/* What a click on the balloon does: its program is told, or the app of a toast is opened. */
void Notify_Click(DWORD idNote);

/* Takes the balloon away. */
void Notify_Stop(void);

/* The balloons there were, the newest first, counted from 0; NULL after the last one kept. */
const NOTE *Notify_Get(UINT iNote);
