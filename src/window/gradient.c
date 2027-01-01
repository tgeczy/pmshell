/*
 * GRADIENT.C
 *   One colour that turns into another: see gradient.h.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "gradient.h"

static int Between(int nFrom, int nTo, int i, int c)
{
    return nFrom + MulDiv(nTo - nFrom, i, c);
}

void Gradient_Fill(HDC hdc, const RECT *prc, COLORREF crTop, COLORREF crBottom)
{
    RECT rc = *prc;
    int cy = prc->bottom - prc->top;
    int y;

    for (y = 0; y < cy; y++)
    {
        HBRUSH hbr = CreateSolidBrush(RGB(
            Between(GetRValue(crTop), GetRValue(crBottom), y, cy),
            Between(GetGValue(crTop), GetGValue(crBottom), y, cy),
            Between(GetBValue(crTop), GetBValue(crBottom), y, cy)));

        rc.top = prc->top + y;
        rc.bottom = rc.top + 1;
        FillRect(hdc, &rc, hbr);
        DeleteObject(hbr);
    }
}
