/*
 * NOTIFY.H
 *   Balloons: the short messages a program shows from its icon in the
 *   notification area. The last ones are kept, so that one that came at a
 *   bad moment can be read again with Windows+N, see traydlg.h.
 *
 *   A balloon is the system's own balloon tip, which screen readers read
 *   out by themselves, wherever the keyboard is.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

typedef struct NOTE {
    DWORD idIcon;           /* whose it is, see tray.h */
    DWORD dwFlags;          /* NIIF_*; the low bits say which picture */
    WCHAR szTitle[64];
    WCHAR szText[256];
} NOTE;

/* Shows a balloon in place of the one before. No text takes the icon's own balloon away. */
void Notify_Show(DWORD idIcon, const WCHAR *pszTitle, const WCHAR *pszText, DWORD dwFlags);

/* Takes the balloon away. */
void Notify_Stop(void);

/* The balloons there were, the newest first, counted from 0; NULL after the last one kept. */
const NOTE *Notify_Get(UINT iNote);
