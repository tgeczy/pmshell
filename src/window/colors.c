/*
 * COLORS.C
 *   What goes with a colour that the user has chosen.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "colors.h"

/* Of white: what the eye makes of it, in the unit of GetLight. */
#define LIGHT_MOST      ((255U * 255U * 4U * 255U) >> 8)

/* Below this white reads better than black, by the rule for contrast on the web: 0.179 of white. */
#define LIGHT_MIDDLE    (LIGHT_MOST * 1791U)

#define SHADE_PART      7       /* a seventh of the way to black or white */

/* A screen gives much less light at half the number. This is that curve, near enough and without a broken number. */
static UINT GetLight(BYTE b)
{
    return ((UINT)b * b * (3U * 255U + b)) >> 8;
}

static BOOL IsDark(COLORREF cr)
{
    return GetLight(GetRValue(cr)) * 2126U + GetLight(GetGValue(cr)) * 7152U + GetLight(GetBValue(cr)) * 722U <
        LIGHT_MIDDLE;
}

COLORREF Colors_TextOn(COLORREF cr)
{
    return IsDark(cr) ? RGB(255, 255, 255) : RGB(0, 0, 0);
}

static BYTE GoTo(BYTE bFrom, BYTE bTo)
{
    return (BYTE)(bFrom + ((int)bTo - (int)bFrom) / SHADE_PART);
}

COLORREF Colors_Shade(COLORREF cr)
{
    BYTE bTo = IsDark(cr) ? 255 : 0;

    return RGB(GoTo(GetRValue(cr), bTo), GoTo(GetGValue(cr), bTo), GoTo(GetBValue(cr), bTo));
}

HBRUSH Colors_TakeBrush(HDC hdc, COLORREF cr)
{
    SetDCBrushColor(hdc, cr);
    return GetStockObject(DC_BRUSH);
}

BOOL Colors_IsHighContrast(void)
{
    HIGHCONTRASTW hc;

    hc.cbSize = sizeof(hc);
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON);
}
