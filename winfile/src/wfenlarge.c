/********************************************************************

   wfenlarge.c

   Small pictures made larger: see wfenlarge.h. It needs nothing else of File Manager; the tests have it too.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "wfenlarge.h"

#define TIMES_MOST     6            /* what a size in between is averaged from */
#define CELL_MOST      256

/* ---- Pixels ---- */

DWORD
SystemColour(INT nIndex)
{
   COLORREF rgb = GetSysColor(nIndex);

   return (DWORD)GetRValue(rgb) << 16 | (DWORD)GetGValue(rgb) << 8 | GetBValue(rgb);
}

static VOID
Describe(BITMAPINFO *pbmi, INT cx, INT cy)
{
   ZeroMemory(pbmi, sizeof(*pbmi));
   pbmi->bmiHeader.biSize = sizeof(pbmi->bmiHeader);
   pbmi->bmiHeader.biWidth = cx;
   pbmi->bmiHeader.biHeight = -cy;
   pbmi->bmiHeader.biPlanes = 1;
   pbmi->bmiHeader.biBitCount = 32;
   pbmi->bmiHeader.biCompression = BI_RGB;
}

HBITMAP
BitmapOfPixels(const DWORD *pPixels, INT cx, INT cy)
{
   HDC hdc = GetDC(NULL);
   HBITMAP hbm;
   BITMAPINFO bmi;

   Describe(&bmi, cx, cy);
   hbm = CreateDIBitmap(hdc, &bmi.bmiHeader, CBM_INIT, pPixels, &bmi, DIB_RGB_COLORS);
   ReleaseDC(NULL, hdc);
   return hbm;
}

PDWORD
PixelsOfBitmap(HBITMAP hbm, INT cx, INT cy)
{
   PDWORD pPixels = (PDWORD)LocalAlloc(LMEM_FIXED, (SIZE_T)cx * cy * sizeof(DWORD));
   HDC hdc = GetDC(NULL);
   BITMAPINFO bmi;
   INT i;

   Describe(&bmi, cx, cy);
   if (pPixels && GetDIBits(hdc, hbm, 0, cy, pPixels, &bmi, DIB_RGB_COLORS) != cy) {
      LocalFree((HLOCAL)pPixels);
      pPixels = NULL;
   }
   ReleaseDC(NULL, hdc);

   for (i = 0; pPixels && i < cx * cy; i++)
      pPixels[i] &= 0xFFFFFF;
   return pPixels;
}

/* ---- Out of the program ---- */

BOOL
StripRead(HINSTANCE hInst, UINT_PTR id, PSTRIP pStrip)
{
   HRSRC hrsrc = FindResource(hInst, MAKEINTRESOURCE(id), RT_BITMAP);
   HGLOBAL hRes = hrsrc ? LoadResource(hInst, hrsrc) : NULL;
   const BITMAPINFOHEADER *pbi = hRes ? (const BITMAPINFOHEADER *)LockResource(hRes) : NULL;
   DWORD cb = hrsrc ? SizeofResource(hInst, hrsrc) : 0;
   const BYTE *pbBits;
   DWORD cbLine;
   INT x, y;

   if (!pbi || cb < sizeof(*pbi) + 16 * sizeof(DWORD) || pbi->biSize != sizeof(*pbi) || pbi->biBitCount != 4 ||
       pbi->biCompression != BI_RGB || (pbi->biClrUsed != 0 && pbi->biClrUsed != 16) ||
       pbi->biWidth < 1 || pbi->biWidth > 0x2000 || pbi->biHeight < 1 || pbi->biHeight > CELL_MOST)
      return FALSE;

   cbLine = ((DWORD)pbi->biWidth * 4 + 31) / 32 * 4;
   if (cb - sizeof(*pbi) - 16 * sizeof(DWORD) < cbLine * (DWORD)pbi->biHeight)
      return FALSE;

   pStrip->cx = pbi->biWidth;
   pStrip->cy = pbi->biHeight;
   pStrip->pPixels = (PDWORD)LocalAlloc(LMEM_FIXED, (SIZE_T)pStrip->cx * pStrip->cy * sizeof(DWORD));
   if (!pStrip->pPixels)
      return FALSE;

   CopyMemory(pStrip->adwColours, pbi + 1, sizeof(pStrip->adwColours));
   for (x = 0; x < 16; x++)
      pStrip->adwColours[x] &= 0xFFFFFF;

   pbBits = (const BYTE *)(pbi + 1) + 16 * sizeof(DWORD);
   for (y = 0; y < pStrip->cy; y++) {
      const BYTE *pbLine = pbBits + cbLine * (DWORD)(pStrip->cy - 1 - y);

      for (x = 0; x < pStrip->cx; x++) {
         DWORD dw = (x & 1) ? pbLine[x / 2] & 15 : pbLine[x / 2] >> 4;

         pStrip->pPixels[y * pStrip->cx + x] = ENLARGE_TONE(dw, dw);
      }
   }
   return TRUE;
}

/* ---- Chequered pixels ---- */

#define NO_PIXEL    0xFFFFFFFF

static const POINT s_aNext[]  = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
static const POINT s_aSlant[] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };

static DWORD
PixelAt(const DWORD *pCell, INT cx, INT cy, INT x, INT y)
{
   return x < 0 || y < 0 || x >= cx || y >= cy ? NO_PIXEL : pCell[y * cx + x];
}

/* How many of the four around it have this colour. */
static INT
CountAt(const DWORD *pCell, INT cx, INT cy, INT x, INT y, const POINT aAround[4], DWORD dwColour)
{
   INT i, c = 0;

   for (i = 0; i < 4; i++)
      c += PixelAt(pCell, cx, cy, x + aAround[i].x, y + aAround[i].y) == dwColour;
   return c;
}

static DWORD
ColourOf(const STRIP *pStrip, DWORD dwPixel)
{
   return dwPixel == NO_PIXEL ? 0 : pStrip->adwColours[dwPixel & 15];
}

/* These are chequered with each other. Dark colours next to light ones are mostly lines. */
static BOOL
IsLight(DWORD dwColour)
{
   return dwColour == 0xFFFFFF || dwColour == 0xC0C0C0 || dwColour == 0xFFFF00 || dwColour == 0x00FFFF;
}

/* In the middle of a field there is nothing but the other colour beside it, and its own at the corners. */
static BOOL
IsMiddle(const DWORD *pCell, INT cx, INT cy, INT x, INT y, DWORD dwOther)
{
   return CountAt(pCell, cx, cy, x, y, s_aNext, dwOther) == 4 &&
          CountAt(pCell, cx, cy, x, y, s_aSlant, PixelAt(pCell, cx, cy, x, y)) >= 3;
}

/* A row or column of dashes, as on the flap of a folder. */
static BOOL
IsDashed(const DWORD *pCell, INT cx, INT cy, INT x, INT y, INT dx, INT dy, DWORD dwOther)
{
   DWORD dw = PixelAt(pCell, cx, cy, x, y);

   return (PixelAt(pCell, cx, cy, x - dx, y - dy) == dwOther &&
           PixelAt(pCell, cx, cy, x - 2 * dx, y - 2 * dy) == dw) ||
          (PixelAt(pCell, cx, cy, x + dx, y + dy) == dwOther &&
           PixelAt(pCell, cx, cy, x + 2 * dx, y + 2 * dy) == dw);
}

/* The other colour, if this pixel is one of a chequered field; or NO_PIXEL. */
static DWORD
OtherOf(const STRIP *pStrip, const DWORD *pCell, INT cx, INT cy, INT x, INT y)
{
   DWORD dw = PixelAt(pCell, cx, cy, x, y);
   DWORD dwColour = ColourOf(pStrip, dw);
   INT i;

   if (CountAt(pCell, cx, cy, x, y, s_aNext, dw) > 0)
      return NO_PIXEL;

   for (i = 0; i < 4; i++) {
      INT xNext = x + s_aNext[i].x, yNext = y + s_aNext[i].y;
      DWORD dwOther = PixelAt(pCell, cx, cy, xNext, yNext);
      DWORD dwNext = ColourOf(pStrip, dwOther);

      if (dwOther == NO_PIXEL)
         continue;

      /* A cross of two lines looks the same for one pixel, but not for the one beside it. Black and white in turn, as
         in the pictures of Windows NT, stay as they are: one grey would swallow the black rim around them. */
      if (dwColour != 0 && dwNext != 0 && IsMiddle(pCell, cx, cy, x, y, dwOther) &&
          IsMiddle(pCell, cx, cy, xNext, yNext, dw))
         return dwOther;
      if (!IsLight(dwColour) || !IsLight(dwNext))
         continue;
      if (CountAt(pCell, cx, cy, x, y, s_aNext, dwOther) >= 2 && CountAt(pCell, cx, cy, x, y, s_aSlant, dw) >= 2)
         return dwOther;
      if ((dwColour == 0xFFFF00 || dwNext == 0xFFFF00) &&
          (IsDashed(pCell, cx, cy, x, y, 1, 0, dwOther) || IsDashed(pCell, cx, cy, x, y, 0, 1, dwOther)))
         return dwOther;
   }
   return NO_PIXEL;
}

/* The same for a pixel with too few around it to tell: it goes with the one beside it. */
static DWORD
OtherBeside(const DWORD *pCell, const DWORD *pOther, INT cx, INT cy, INT x, INT y)
{
   DWORD dw = PixelAt(pCell, cx, cy, x, y);
   INT i;

   for (i = 0; i < 4; i++) {
      INT xNext = x + s_aNext[i].x, yNext = y + s_aNext[i].y;

      if (PixelAt(pOther, cx, cy, xNext, yNext) == dw)
         return PixelAt(pCell, cx, cy, xNext, yNext);
   }
   return NO_PIXEL;
}

VOID
StripTones(PSTRIP pStrip, INT x, INT y, INT cx, INT cy)
{
   PDWORD pCell, pOther;
   INT i, cPixels = cx * cy;
   BOOL bMore = TRUE;

   if (x < 0 || y < 0 || cx < 1 || cy < 1 || x + cx > pStrip->cx || y + cy > pStrip->cy)
      return;

   pCell = (PDWORD)LocalAlloc(LMEM_FIXED, 2 * (SIZE_T)cPixels * sizeof(DWORD));
   if (!pCell)
      return;
   pOther = pCell + cPixels;

   for (i = 0; i < cy; i++)
      CopyMemory(pCell + i * cx, pStrip->pPixels + (y + i) * pStrip->cx + x, cx * sizeof(DWORD));
   for (i = 0; i < cPixels; i++)
      pOther[i] = OtherOf(pStrip, pCell, cx, cy, i % cx, i / cx);

   /* From there as far as the colours take turns. */
   while (bMore) {
      bMore = FALSE;
      for (i = 0; i < cPixels; i++) {
         if (pOther[i] == NO_PIXEL && CountAt(pCell, cx, cy, i % cx, i / cx, s_aNext, pCell[i]) == 0) {
            pOther[i] = OtherBeside(pCell, pOther, cx, cy, i % cx, i / cx);
            bMore |= pOther[i] != NO_PIXEL;
         }
      }
   }

   /* And its rim, where the field meets a plain one of its two colours. */
   for (i = 0; i < cPixels; i++) {
      DWORD dw = pCell[i];
      DWORD dwOther = pOther[i] != NO_PIXEL ? pOther[i] : OtherBeside(pCell, pOther, cx, cy, i % cx, i / cx);

      if (dwOther != NO_PIXEL && (pOther[i] != NO_PIXEL || (IsLight(ColourOf(pStrip, dw)) &&
                                                            IsLight(ColourOf(pStrip, dwOther)))))
         pStrip->pPixels[(y + i / cx) * pStrip->cx + x + i % cx] =
            ENLARGE_TONE(min(dw & 15, dwOther & 15), max(dw & 15, dwOther & 15));
   }
   LocalFree((HLOCAL)pCell);
}

static DWORD
Between(DWORD dwOne, DWORD dwTwo)
{
   return (dwOne & dwTwo) + (((dwOne ^ dwTwo) & 0xFEFEFE) >> 1);
}

VOID
StripColours(const DWORD adwColours[16], DWORD adwMeaning[256])
{
   DWORD a, b;

   for (b = 0; b < 16; b++) {
      for (a = 0; a < 16; a++)
         adwMeaning[ENLARGE_TONE(a, b)] = Between(adwColours[a] & 0xFFFFFF, adwColours[b] & 0xFFFFFF);
   }
}

/* ---- Larger ---- */

/* A pixel and those around it:  A B C
                                 D E F
                                 G H I    Outside the picture it goes on as at its edge. */
typedef struct _AROUND {
   DWORD a, b, c, d, e, f, g, h, i;
} AROUND;

static VOID
LookAround(const DWORD *p, INT cx, INT cy, INT x, INT y, AROUND *pa)
{
   const DWORD *pLine = p + y * cx;
   const DWORD *pAbove = y > 0 ? pLine - cx : pLine;
   const DWORD *pBelow = y < cy - 1 ? pLine + cx : pLine;
   INT xLeft = x > 0 ? x - 1 : x;
   INT xRight = x < cx - 1 ? x + 1 : x;

   pa->a = pAbove[xLeft];  pa->b = pAbove[x];  pa->c = pAbove[xRight];
   pa->d = pLine[xLeft];   pa->e = pLine[x];   pa->f = pLine[xRight];
   pa->g = pBelow[xLeft];  pa->h = pBelow[x];  pa->i = pBelow[xRight];
}

/* A corner of the pixel takes the colour of the two that meet there, if they are one line that slants past it. If that
   colour goes on at both ends, it is no slant but a right angle. */
#define SLANTS(one, two, end, otherend)  ((one) == (two) && !((end) == (one) && (otherend) == (one)))

static VOID
Times(const DWORD *p, INT cx, INT cy, INT n, PDWORD pTo)
{
   INT x, y, i;

   for (y = 0; y < cy; y++) {
      for (x = 0; x < cx; x++) {
         PDWORD pOut = pTo + (y * n * cx + x) * n;
         DWORD adw[9];
         AROUND k;

         LookAround(p, cx, cy, x, y, &k);
         for (i = 0; i < 9; i++)
            adw[i] = k.e;

         if (k.b != k.h && k.d != k.f) {
            BOOL bLeftTop = SLANTS(k.d, k.b, k.c, k.g);
            BOOL bRightTop = SLANTS(k.b, k.f, k.a, k.i);
            BOOL bLeftBottom = SLANTS(k.d, k.h, k.a, k.i);
            BOOL bRightBottom = SLANTS(k.h, k.f, k.c, k.g);

            if (bLeftTop)
               adw[0] = k.d;
            if (bRightTop)
               adw[n - 1] = k.f;
            if (bLeftBottom)
               adw[n * (n - 1)] = k.d;
            if (bRightBottom)
               adw[n * n - 1] = k.f;
            if (n == 3) {
               if ((bLeftTop && k.e != k.c) || (bRightTop && k.e != k.a))
                  adw[1] = k.b;
               if ((bLeftTop && k.e != k.g) || (bLeftBottom && k.e != k.a))
                  adw[3] = k.d;
               if ((bRightTop && k.e != k.i) || (bRightBottom && k.e != k.c))
                  adw[5] = k.f;
               if ((bLeftBottom && k.e != k.i) || (bRightBottom && k.e != k.g))
                  adw[7] = k.h;
            }
         }
         for (i = 0; i < n * n; i++)
            pOut[i / n * cx * n + i % n] = adw[i];
      }
   }
}

/* Every pixel is the mean of what it covers. */
static VOID
Average(const DWORD *p, INT cx, INT cy, PDWORD pTo, INT cxLineTo, INT cxTo, INT cyTo)
{
   INT x, y, xTo, yTo;

   for (yTo = 0; yTo < cyTo; yTo++) {
      INT top = yTo * cy, bottom = top + cy;

      for (xTo = 0; xTo < cxTo; xTo++) {
         INT left = xTo * cx, right = left + cx;
         DWORD r = cx * cy / 2, g = r, b = r;

         for (y = top / cyTo; y * cyTo < bottom; y++) {
            INT dy = min(bottom, (y + 1) * cyTo) - max(top, y * cyTo);

            for (x = left / cxTo; x * cxTo < right; x++) {
               DWORD dw = p[y * cx + x];
               DWORD dwPart = (DWORD)(dy * (min(right, (x + 1) * cxTo) - max(left, x * cxTo)));

               r += (dw >> 16 & 255) * dwPart;
               g += (dw >> 8 & 255) * dwPart;
               b += (dw & 255) * dwPart;
            }
         }
         pTo[yTo * cxLineTo + xTo] = r / (cx * cy) << 16 | g / (cx * cy) << 8 | b / (cx * cy);
      }
   }
}

/* How many times larger it is drawn before it is averaged; for a whole number of times there is nothing to average. */
static INT
TimesFor(INT cx, INT cy, INT cxTo, INT cyTo)
{
   static const INT s_an[] = { 1, 2, 3, 4, 6 };
   INT i;

   for (i = 0; i < (INT)ARRAYSIZE(s_an); i++) {
      if (cx * s_an[i] == cxTo && cy * s_an[i] == cyTo)
         return s_an[i];
   }
   return TIMES_MOST;
}

BOOL
EnlargeCell(const DWORD *pFrom, INT cxLine, INT cx, INT cy, const DWORD *pMeaning,
            PDWORD pTo, INT cxLineTo, INT cxTo, INT cyTo)
{
   INT n, nDone, i, cPixels;
   PDWORD pNow, pNext, pSwap;
   HLOCAL hWork;

   if (cx < 1 || cy < 1 || cx > CELL_MOST || cy > CELL_MOST || cxTo < 1 || cyTo < 1 ||
       cxTo > CELL_MOST * TIMES_MOST || cyTo > CELL_MOST * TIMES_MOST)
      return FALSE;

   n = TimesFor(cx, cy, cxTo, cyTo);
   cPixels = cx * n * cy * n;
   hWork = LocalAlloc(LMEM_FIXED, 2 * (SIZE_T)cPixels * sizeof(DWORD));
   if (!hWork)
      return FALSE;
   pNow = (PDWORD)hWork;
   pNext = pNow + cPixels;

   for (i = 0; i < cy; i++)
      CopyMemory(pNow + i * cx, pFrom + i * cxLine, cx * sizeof(DWORD));

   for (nDone = 1; nDone < n; nDone *= i) {
      i = n / nDone % 2 == 0 ? 2 : 3;
      Times(pNow, cx * nDone, cy * nDone, i, pNext);
      pSwap = pNow;
      pNow = pNext;
      pNext = pSwap;
   }

   for (i = 0; pMeaning && i < cPixels; i++)
      pNow[i] = pMeaning[pNow[i] & 255];

   Average(pNow, cx * n, cy * n, pTo, cxLineTo, cxTo, cyTo);
   LocalFree(hWork);
   return TRUE;
}
