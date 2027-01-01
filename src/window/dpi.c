/*
 * DPI.C
 *   The sizes of Windows for the screen the main window is on.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "dpi.h"

static int s_nDpi;      /* 0 until Windows has said so: then it is the first screen's */

static int GetFirstDpi(void)
{
    static int s_nFirst;
    HDC hdc;

    if (s_nFirst == 0)
    {
        hdc = GetDC(NULL);
        s_nFirst = GetDeviceCaps(hdc, LOGPIXELSX);
        ReleaseDC(NULL, hdc);
    }
    return max(1, s_nFirst);
}

BOOL Dpi_IsOne(UINT nDpi)
{
    return nDpi >= 48 && nDpi <= 960;
}

void Dpi_Set(UINT nDpi)
{
    s_nDpi = (int)nDpi;
}

UINT Dpi_Get(void)
{
    return (UINT)s_nDpi;
}

int Dpi_ScaleTo(int n, UINT nDpi)
{
    return nDpi > 0 ? MulDiv(n, (int)nDpi, GetFirstDpi()) : n;
}

int Dpi_Scale(int n)
{
    return Dpi_ScaleTo(n, (UINT)s_nDpi);
}

int Dpi_Metric(int nIndex)
{
    return Dpi_Scale(GetSystemMetrics(nIndex));
}
