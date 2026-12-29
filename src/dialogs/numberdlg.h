/*
 * NUMBERDLG.H
 *   "Number Key..." on the File menu: the ten numbers and their programs.
 *   Enter gives the one the user is on to the chosen program, Delete makes
 *   it free.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* It begins on the number the program has, or else on the first that is free. */
void NumberDlg_Show(HWND hwndOwner, const WCHAR *pszPath, const WCHAR *pszName);
