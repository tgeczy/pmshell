/*
 * COLORS.H
 *   What goes with a colour that the user has chosen: text that can be
 *   read on it, and a quiet pattern.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* CLR_DEFAULT stands for "none chosen" wherever a colour can be chosen. */

/* Black or white, whichever reads better on this; the contrast is 4.5 to 1 at least, whatever the colour. */
COLORREF Colors_TextOn(COLORREF cr);

/* The same colour a little darker, or a dark one a little lighter. */
COLORREF Colors_Shade(COLORREF cr);

/* A brush of this colour for this device context, until the next call for it. It is never deleted. */
HBRUSH Colors_TakeBrush(HDC hdc, COLORREF cr);

/* TRUE if the user needs the colours that Windows is set to: then no others are shown. */
BOOL Colors_IsHighContrast(void);
