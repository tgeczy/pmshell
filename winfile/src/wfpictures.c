/********************************************************************

   wfpictures.c

   The pictures of files, folders and drives: see wfpictures.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfdocb.h"
#include "wfenlarge.h"
#include "wfpictures.h"
#include "wftoolpics.h"

#define STEPS_MOST    6

static INT s_cSteps = 1;

/* ---- How large ---- */

INT
PictureSize(INT n)
{
   static INT s_nDpi;

   if (!s_nDpi) {
      HDC hdc = GetDC(NULL);

      s_nDpi = max(96, GetDeviceCaps(hdc, LOGPIXELSX));
      ReleaseDC(NULL, hdc);
   }
   return MulDiv(n, s_nDpi, 96);
}

INT
PictureSteps(VOID)
{
   return s_cSteps;
}

typedef HANDLE (WINAPI *PFNCONTEXTOF)(HWND);
typedef BOOL   (WINAPI *PFNSAMECONTEXT)(HANDLE, HANDLE);
typedef HANDLE (WINAPI *PFNSETCONTEXT)(HANDLE);

/* Names of Windows 10 1809; the headers of older tools do not have them. */
#define CONTEXT_EACH_SCREEN    ((HANDLE)(LONG_PTR)-4)
#define CONTEXT_GDISCALED      ((HANDLE)(LONG_PTR)-5)

static INT
WidthOfScreen(HMONITOR hMonitor)
{
   MONITORINFO mi;

   mi.cbSize = sizeof(mi);
   return GetMonitorInfo(hMonitor, &mi) ? mi.rcMonitor.right - mi.rcMonitor.left : 0;
}

/* Only a window that Windows scales in the fine way is drawn with more pixels; that is asked of the window, as the user
   may have chosen otherwise for the program. How many there are is told by the width of the screen: as it really
   is, and as the program sees it. */
static INT
StepsOn(HWND hwnd)
{
   HMODULE hUser = GetModuleHandle(TEXT("user32.dll"));
   PFNCONTEXTOF pfnContextOf = (PFNCONTEXTOF)(void *)GetProcAddress(hUser, "GetWindowDpiAwarenessContext");
   PFNSAMECONTEXT pfnSame = (PFNSAMECONTEXT)(void *)GetProcAddress(hUser, "AreDpiAwarenessContextsEqual");
   PFNSETCONTEXT pfnSet = (PFNSETCONTEXT)(void *)GetProcAddress(hUser, "SetThreadDpiAwarenessContext");
   HMONITOR hMonitor;
   HANDLE hBefore;
   INT cxTold, cxReal, nPercent;

   if (!pfnContextOf || !pfnSame || !pfnSet || !pfnSame(pfnContextOf(hwnd), CONTEXT_GDISCALED))
      return 1;

   hMonitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
   cxTold = WidthOfScreen(hMonitor);
   hBefore = pfnSet(CONTEXT_EACH_SCREEN);
   if (!hBefore)
      return 1;
   cxReal = WidthOfScreen(hMonitor);
   pfnSet(hBefore);
   if (cxTold < 1 || cxReal <= cxTold)
      return 1;

   /* It draws in whole steps, 2 for 125 and for 150 per cent, and brings that down to the size of the screen. The width
      the program sees is rounded, so that 200 per cent may look like a hair more. */
   nPercent = MulDiv(cxReal, 100, cxTold);
   return min(STEPS_MOST, (nPercent + 97) / 100);
}

VOID
PicturesFollow(HWND hwndMain)
{
   INT cSteps = IsIconic(hwndMain) ? s_cSteps : StepsOn(hwndMain);

   if (cSteps == s_cSteps)
      return;

   s_cSteps = cSteps;
   DeleteBitmaps();
   LoadBitmaps();
   DocForgetIcons(ppDocBucket);
   DocForgetIcons(ppProgBucket);
   ToolPicsRenew();
   RedrawWindow(hwndMain, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

/* ---- The strip ---- */

/* What is in the strip, in rows; the last one holds the small drives, as far from each other as the large ones. */
static const struct {
   INT y, cx, cy, cxApart, c;
} s_aRows[] = {
   { 0,                                FILES_WIDTH,     FILES_HEIGHT,     FILES_WIDTH,  18 },
   { FILES_HEIGHT,                     FILES_WIDTH,     FILES_HEIGHT,     FILES_WIDTH,  18 },
   { 2 * FILES_HEIGHT,                 DRIVES_WIDTH,    DRIVES_HEIGHT,    DRIVES_WIDTH, 6 },
   { 2 * FILES_HEIGHT + DRIVES_HEIGHT, MINIDRIVE_WIDTH, MINIDRIVE_HEIGHT, DRIVES_WIDTH, 6 }
};

#define ROW_DRIVES    2         /* the first row of drives */

/* The colours that stand for others, as in LoadBitmaps. What is drawn on a drive is black there, and cannot be seen
   when buttons are black, as they can be in high contrast: here it has the colour of the letters on buttons. */
static DWORD
ColourNow(DWORD dwColour, BOOL bDrive)
{
   switch (dwColour) {
   case 0x000000:
      return bDrive ? SystemColour(COLOR_BTNTEXT) : dwColour;
   case 0x00FF00:    /* around a picture */
      return SystemColour(COLOR_WINDOW);
   case 0xFF00FF:    /* and around one that is selected */
      return SystemColour(COLOR_HIGHLIGHT);
   case 0xC0C0C0:
      return SystemColour(COLOR_BTNFACE);
   case 0x808080:
      return SystemColour(COLOR_BTNSHADOW);
   }
   return dwColour;
}

static HBITMAP
MakeStrip(PSTRIP pStrip, INT cx, INT cy)
{
   DWORD adwNow[16], adwMeaning[256];
   PDWORD pPixels = (PDWORD)LocalAlloc(LPTR, (SIZE_T)cx * cy * sizeof(DWORD));
   HBITMAP hbm = NULL;
   INT i, iRow, yTo = 0;

   if (!pPixels)
      return NULL;

   for (iRow = 0; iRow < (INT)COUNTOF(s_aRows); iRow++) {
      INT cxTo = PictureSize(s_aRows[iRow].cx) * s_cSteps;
      INT cyTo = PictureSize(s_aRows[iRow].cy) * s_cSteps;
      INT cxApartTo = PictureSize(s_aRows[iRow].cxApart) * s_cSteps;

      for (i = 0; i < 16; i++)
         adwNow[i] = ColourNow(pStrip->adwColours[i], iRow >= ROW_DRIVES);
      StripColours(adwNow, adwMeaning);

      for (i = 0; i < s_aRows[iRow].c; i++) {
         INT x = i * s_aRows[iRow].cxApart, y = s_aRows[iRow].y;

         if (x + s_aRows[iRow].cx > pStrip->cx || y + s_aRows[iRow].cy > pStrip->cy ||
             i * cxApartTo + cxTo > cx || yTo + cyTo > cy)
            break;
         StripTones(pStrip, x, y, s_aRows[iRow].cx, s_aRows[iRow].cy);
         EnlargeCell(pStrip->pPixels + y * pStrip->cx + x, pStrip->cx, s_aRows[iRow].cx, s_aRows[iRow].cy, adwMeaning,
                     pPixels + yTo * cx + i * cxApartTo, cx, cxTo, cyTo);
      }
      yTo += cyTo;
   }

   hbm = BitmapOfPixels(pPixels, cx, cy);
   LocalFree((HLOCAL)pPixels);
   return hbm;
}

VOID
PicturesEnlarge(VOID)
{
   INT cx = PictureSize(FILES_WIDTH) * s_cSteps * s_aRows[0].c;
   INT cy = (2 * PictureSize(FILES_HEIGHT) + PictureSize(DRIVES_HEIGHT) + PictureSize(MINIDRIVE_HEIGHT)) * s_cSteps;
   HBITMAP hbm = NULL;
   STRIP strip;

   if (!hdcMem || !hbmBitmaps || (PictureSize(FILES_WIDTH) == FILES_WIDTH && s_cSteps == 1))
      return;

   if (StripRead(hAppInstance, bOldPictures ? BITMAPSOLD : BITMAPS, &strip)) {
      hbm = MakeStrip(&strip, cx, cy);
      LocalFree((HLOCAL)strip.pPixels);
   }
   if (hbm) {
      SelectObject(hdcMem, hbm);
      DeleteObject(hbmBitmaps);
      hbmBitmaps = hbm;
   }
   else
      s_cSteps = 1;      /* no memory: as it was, and stretched by Windows */
}

VOID
PictureDraw(HDC hdc, INT x, INT y, INT cx, INT cy, INT xFrom, INT yFrom, DWORD dwRop)
{
   if (s_cSteps == 1)
      BitBlt(hdc, x, y, cx, cy, hdcMem, xFrom, yFrom, dwRop);
   else {
      INT nBefore = SetStretchBltMode(hdc, COLORONCOLOR);

      StretchBlt(hdc, x, y, cx, cy, hdcMem, xFrom * s_cSteps, yFrom * s_cSteps, cx * s_cSteps, cy * s_cSteps, dwRop);
      SetStretchBltMode(hdc, nBefore);
   }
}

/* ---- Files ---- */

HICON
PictureOfFile(LPCWSTR pszFile, INT iIcon)
{
   INT cx = PictureSize(FILES_WIDTH) * s_cSteps;
   HICON hIcon = NULL;

   if (cx != FILES_WIDTH && PrivateExtractIconsW(pszFile, iIcon, cx, cx, &hIcon, NULL, 1, 0) == 1 && hIcon)
      return hIcon;
   return ExtractIconEx(pszFile, iIcon, NULL, &hIcon, 1) == 1 ? hIcon : NULL;
}
