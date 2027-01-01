/*
 * COLORDLG.H
 *   Choosing a colour: a short list of colours with names, the default,
 *   and the colours of Windows' own dialog.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * *pcr is the one there is now, CLR_DEFAULT for none of the user's own, and
 * gets the chosen one. crDefault is what the default looks like. FALSE if
 * the user gave up; *pcr is as it was then.
 */
BOOL ColorDlg_Ask(HWND hwndOwner, const WCHAR *pszTitle, COLORREF crDefault, COLORREF *pcr);

/* "Navy", "Default", or for one without a name what it is made of. */
void ColorDlg_GetName(COLORREF cr, WCHAR *pszOut, UINT cchOut);
