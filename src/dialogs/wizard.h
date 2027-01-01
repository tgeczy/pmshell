/*
 * WIZARD.H
 *   A wizard, as Windows has them: one question on a page, with Back and
 *   Next. Windows does the moving about; here is what all pages share, the
 *   picture on the left and the heading in bold.
 *
 *   A page that is only text is silent with a screen reader: after Next all
 *   it says is "Next button". So what such a page has to say goes into a
 *   field of text that takes the keyboard, IDC_WIZ_TEXT.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include <windows.h>

typedef struct WIZARD {
    UINT        idsTitle;
    UINT        idiPicture;
    const UINT *pidPages;       /* the dialogs, in order */
    UINT        cPages;
    DLGPROC     pfnPage;        /* for all of them; Wizard_IdOf says which one it is */
} WIZARD;

/* Shows it until it is finished or given up. */
void Wizard_Show(HWND hwndOwner, const WIZARD *pw);

/* For WM_INITDIALOG of each page: lParam is that of the message. */
void Wizard_InitPage(HWND hwndPage, LPARAM lParam);
UINT Wizard_IdOf(HWND hwndPage);

/* The answers to PSN_WIZNEXT and PSN_WIZBACK: this page, the one beside it, or stay. */
BOOL Wizard_GoTo(HWND hwndPage, UINT idPage);
BOOL Wizard_Go(HWND hwndPage);
BOOL Wizard_Stay(HWND hwndPage);

/* The text of a page of text. The keyboard is at its beginning, and nothing of it is marked. */
void Wizard_SetText(HWND hwndPage, const WCHAR *psz);
