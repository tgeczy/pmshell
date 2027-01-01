/*
 * BACKDROP.H
 *   What is behind the group windows: a plain colour, a small pattern on
 *   it, or a picture of the user's own. F3 has the choice.
 *
 *   Nothing is kept for the first two but a brush of eight by eight dots.
 *   Under high contrast it is the colour that Windows is set to.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* What the default looks like: quiet, and apart from the gray and the white of windows in every version of Windows. */
#define BACKDROP_COLOR      RGB(96, 125, 145)

/* The MDI client is painted here from now on. */
void Backdrop_Attach(HWND hwndClient);

/* The settings, the colours of Windows or the scaling of the screen are others now. */
void Backdrop_Update(void);

/* The brush for what lies beside the client and goes with it, always plain. It is never deleted. */
HBRUSH Backdrop_TakePlain(HDC hdc);

/* TRUE if this file can be shown. */
BOOL Backdrop_CanShow(const WCHAR *pszPicture);
