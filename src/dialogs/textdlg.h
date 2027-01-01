/*
 * TEXTDLG.H
 *   A dialog with a longer text to read, in a field that can be gone
 *   through line by line, and copied from: the list of keys, and what is
 *   new in a version. File Manager uses it, too.
 *
 *   The dialog is one from the resources, with the field IDC_TEXTFIELD.
 *   Any button from IDOK to IDNO closes it.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#define IDC_TEXTFIELD       2001
#define IDC_TEXTNAME        2002    /* the name of the field, before it */
#define IDC_TEXTABOVE       2003    /* a sentence or two above that */

#ifndef RC_INVOKED
#include <windows.h>

/* The lines of pszText end with "\n" or "\r\n". The others are NULL for what the dialog has itself. Returns the button. */
int TextDlg_Show(HINSTANCE hInst, HWND hwndOwner, int idDialog, const WCHAR *pszText,
    const WCHAR *pszTitle, const WCHAR *pszName, const WCHAR *pszAbove);

/* For a dialog of another kind, as it opens: such a field in it, with its text, gets the keyboard. */
void TextDlg_SetField(HWND hwndField, const WCHAR *pszText);
#endif
