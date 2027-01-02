/*
 * EXITPIC.C
 *   The pictures on the buttons of Exit Windows: see exitpic.h.
 *
 *   Each is drawn four times as large in memory and made smaller, which
 *   takes the steps out of its edges.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "exitpic.h"
#include "gradient.h"
#include "sysint.h"

#define TIMES       4       /* as large in memory */
#define UNITS       64      /* a picture is so many units wide and high */
#define ROUNDING    20
#define PEN_UNITS   5
#define WHITE       RGB(255, 255, 255)

static const struct {
    int      nHow;
    COLORREF crTop;
    COLORREF crBottom;
} c_aTiles[] = {
    { EXITWIN_SHUTDOWN,      RGB(238, 104, 84),  RGB(178, 32, 20) },
    { EXITWIN_UPDATEOFF,     RGB(238, 104, 84),  RGB(178, 32, 20) },
    { EXITWIN_RESTART,       RGB(104, 190, 84),  RGB(24, 112, 28) },
    { EXITWIN_UPDATERESTART, RGB(104, 190, 84),  RGB(24, 112, 28) },
    { EXITWIN_SIGNOUT,       RGB(244, 176, 64),  RGB(188, 96, 8) },
    { EXITWIN_LOCK,          RGB(120, 150, 180), RGB(48, 72, 104) },
    { EXITWIN_SLEEP,         RGB(156, 124, 214), RGB(80, 48, 148) },
    { EXITWIN_HIBERNATE,     RGB(84, 186, 210),  RGB(12, 104, 136) },
};

static HDC s_hdc;       /* in memory, while a picture is drawn; only one thread has windows with them */
static int s_cx;        /* how wide that one is */

static int At(int nUnits)
{
    return MulDiv(nUnits, s_cx, UNITS);
}

static void Line(int x1, int y1, int x2, int y2)
{
    MoveToEx(s_hdc, At(x1), At(y1), NULL);
    LineTo(s_hdc, At(x2), At(y2));
}

/* Against the clock, from the direction of the first point to that of the second. */
static void Curve(int x, int y, int r, int x1, int y1, int x2, int y2)
{
    Arc(s_hdc, At(x - r), At(y - r), At(x + r), At(y + r), At(x1), At(y1), At(x2), At(y2));
}

static void Triangle(int x1, int y1, int x2, int y2, int x3, int y3)
{
    POINT apt[3];

    apt[0].x = At(x1);
    apt[0].y = At(y1);
    apt[1].x = At(x2);
    apt[1].y = At(y2);
    apt[2].x = At(x3);
    apt[2].y = At(y3);
    Polygon(s_hdc, apt, ARRAYSIZE(apt));
}

static void DrawMoon(HBRUSH hbr)
{
    HRGN hrgn = CreateEllipticRgn(At(15), At(15), At(49), At(49));
    HRGN hrgnBite = CreateEllipticRgn(At(27), At(9), At(57), At(39));

    CombineRgn(hrgn, hrgn, hrgnBite, RGN_DIFF);
    FillRgn(s_hdc, hrgn, hbr);
    DeleteObject(hrgnBite);
    DeleteObject(hrgn);
}

/* One field of the flag, between two lines across it: its edges above and below go up and down with the wind. */
static void DrawField(UINT iFirst, int yTop, COLORREF cr)
{
    static const signed char c_ayWave[] = { 0, 2, 4, 5, 5, 4, 2, 0, -2, -4, -5, -5, -4 };
    POINT apt[2 * ARRAYSIZE(c_ayWave)];
    HBRUSH hbr = CreateSolidBrush(cr);
    HGDIOBJ hbrBefore = SelectObject(s_hdc, hbr);
    const UINT c = ARRAYSIZE(c_ayWave) / 2 + 1;
    UINT i;

    for (i = 0; i < c; i++)
    {
        apt[i].x = apt[2 * c - 1 - i].x = At(14 + 4 * (int)(iFirst + i));
        apt[i].y = At(yTop + c_ayWave[iFirst + i]);
        apt[2 * c - 1 - i].y = At(yTop + 17 + c_ayWave[iFirst + i]);
    }
    Polygon(s_hdc, apt, (int)(2 * c));
    SelectObject(s_hdc, hbrBefore);
    DeleteObject(hbr);
}

/* A flag of our own, on a pole: two fields by two. In one colour only every other field is filled. */
static void DrawFlag(COLORREF crPlain, COLORREF crBack)
{
    BOOL fPlain = crPlain != CLR_INVALID;
    HGDIOBJ hpenBefore;

    Line(10, 9, 10, 60);
    hpenBefore = SelectObject(s_hdc, GetStockObject(NULL_PEN));
    DrawField(0, 10, fPlain ? crPlain : RGB(255, 200, 40));
    DrawField(6, 10, fPlain ? crBack : RGB(226, 72, 48));
    DrawField(0, 27, fPlain ? crBack : RGB(70, 150, 240));
    DrawField(6, 27, fPlain ? crPlain : RGB(92, 184, 72));
    SelectObject(s_hdc, hpenBefore);
}

static void DrawSign(int nHow, HBRUSH hbr)
{
    switch (nHow)
    {
    case EXITWIN_SHUTDOWN:
    case EXITWIN_UPDATEOFF:
        Curve(32, 34, 16, 21, 20, 43, 20);
        Line(32, 14, 32, 32);
        break;

    case EXITWIN_RESTART:
    case EXITWIN_UPDATERESTART:
        Curve(32, 34, 15, 32, 10, 60, 34);
        Triangle(34, 12, 34, 26, 43, 19);
        break;

    case EXITWIN_SIGNOUT:
        Line(33, 15, 17, 15);
        Line(17, 15, 17, 49);
        Line(17, 49, 33, 49);
        Line(28, 32, 48, 32);
        Line(40, 23, 49, 32);
        Line(40, 41, 49, 32);
        break;

    case EXITWIN_LOCK:
        Curve(32, 25, 9, 60, 25, 4, 25);
        Line(23, 25, 23, 32);
        Line(41, 25, 41, 32);
        RoundRect(s_hdc, At(19), At(32), At(45), At(50), At(4), At(4));
        break;

    case EXITWIN_SLEEP:
        DrawMoon(hbr);
        break;

    case EXITWIN_HIBERNATE:
        Line(32, 13, 32, 51);
        Line(16, 23, 48, 41);
        Line(16, 41, 48, 23);
        Line(27, 15, 32, 20);
        Line(37, 15, 32, 20);
        Line(27, 49, 32, 44);
        Line(37, 49, 32, 44);
        break;
    }
}

/* A small sign in the corner: an arrow down, as on things that are fetched. */
static void DrawUpdateMark(COLORREF crSign, COLORREF crBack)
{
    HBRUSH hbr = CreateSolidBrush(crSign);
    HPEN hpen = CreatePen(PS_SOLID, At(3), crBack);
    HGDIOBJ hbrBefore = SelectObject(s_hdc, hbr);
    HGDIOBJ hpenBefore = SelectObject(s_hdc, hpen);

    Ellipse(s_hdc, At(36), At(36), At(63), At(63));
    Line(49, 42, 49, 55);
    Line(43, 50, 49, 56);
    Line(55, 50, 49, 56);

    SelectObject(s_hdc, hpenBefore);
    SelectObject(s_hdc, hbrBefore);
    DeleteObject(hpen);
    DeleteObject(hbr);
}

static void DrawTile(COLORREF crTop, COLORREF crBottom)
{
    HRGN hrgn = CreateRoundRectRgn(0, 0, s_cx + 1, s_cx + 1, At(ROUNDING), At(ROUNDING));
    HPEN hpen = CreatePen(PS_INSIDEFRAME, At(2), WHITE);
    HGDIOBJ hpenBefore, hbrBefore;
    RECT rc;

    SetRect(&rc, 0, 0, s_cx, s_cx);
    SelectClipRgn(s_hdc, hrgn);
    Gradient_Fill(s_hdc, &rc, crTop, crBottom);
    SelectClipRgn(s_hdc, NULL);
    DeleteObject(hrgn);

    /* A thin light edge, so that the tile stands out from what is behind it. */
    hpenBefore = SelectObject(s_hdc, hpen);
    hbrBefore = SelectObject(s_hdc, GetStockObject(NULL_BRUSH));
    RoundRect(s_hdc, 0, 0, s_cx, s_cx, At(ROUNDING), At(ROUNDING));
    SelectObject(s_hdc, hbrBefore);
    SelectObject(s_hdc, hpenBefore);
    DeleteObject(hpen);
}

static void DrawLarge(int nHow, COLORREF crPlain)
{
    COLORREF crSign = crPlain != CLR_INVALID ? crPlain : WHITE;
    COLORREF crBack = GetPixel(s_hdc, 0, 0);
    COLORREF crMark = crPlain != CLR_INVALID ? crBack : RGB(24, 60, 140);
    LOGBRUSH lb;
    HGDIOBJ hpenBefore, hbrBefore;
    HPEN hpen;
    HBRUSH hbr;
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aTiles) && crPlain == CLR_INVALID; i++)
        if (c_aTiles[i].nHow == nHow)
            DrawTile(c_aTiles[i].crTop, c_aTiles[i].crBottom);

    lb.lbStyle = BS_SOLID;
    lb.lbColor = crSign;
    lb.lbHatch = 0;
    hpen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND, (DWORD)At(PEN_UNITS), &lb, 0, NULL);
    hbr = CreateSolidBrush(crSign);
    hpenBefore = SelectObject(s_hdc, hpen);
    hbrBefore = SelectObject(s_hdc, hbr);

    if (nHow == EXITPIC_FLAG)
        DrawFlag(crPlain, crBack);
    else
        DrawSign(nHow, hbr);
    if (nHow == EXITWIN_UPDATEOFF || nHow == EXITWIN_UPDATERESTART)
        DrawUpdateMark(crSign, crMark);

    SelectObject(s_hdc, hbrBefore);
    SelectObject(s_hdc, hpenBefore);
    DeleteObject(hbr);
    DeleteObject(hpen);
}

void ExitPic_Draw(HDC hdc, int x, int y, int cx, int nHow, COLORREF crPlain)
{
    HBITMAP hbm;
    HGDIOBJ hbmBefore;
    POINT ptBrush;

    s_cx = cx * TIMES;
    s_hdc = CreateCompatibleDC(hdc);
    hbm = CreateCompatibleBitmap(hdc, s_cx, s_cx);
    if (s_hdc != NULL && hbm != NULL)
    {
        /* On a copy of what is there, for the corners. */
        hbmBefore = SelectObject(s_hdc, hbm);
        SetStretchBltMode(s_hdc, COLORONCOLOR);
        StretchBlt(s_hdc, 0, 0, s_cx, s_cx, hdc, x, y, cx, cx, SRCCOPY);

        DrawLarge(nHow, crPlain);

        SetStretchBltMode(hdc, HALFTONE);
        SetBrushOrgEx(hdc, 0, 0, &ptBrush);
        StretchBlt(hdc, x, y, cx, cx, s_hdc, 0, 0, s_cx, s_cx, SRCCOPY);
        SetBrushOrgEx(hdc, ptBrush.x, ptBrush.y, NULL);
        SelectObject(s_hdc, hbmBefore);
    }

    if (hbm != NULL)
        DeleteObject(hbm);
    if (s_hdc != NULL)
        DeleteDC(s_hdc);
}
