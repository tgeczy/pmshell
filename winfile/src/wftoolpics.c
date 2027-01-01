/********************************************************************

   wftoolpics.c

   The pictures of the toolbar: see wftoolpics.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfenlarge.h"
#include "wfpictures.h"
#include "wftoolpics.h"

#define CX_PICTURE     16
#define CY_PICTURE     15
#define CX_AROUND      8            /* what the button has more than its picture */
#define CY_AROUND      7

#define PICTURES_MOST  100          /* in one bitmap */

/* One bitmap with pictures side by side, as it was added to the toolbar. */
typedef struct _TOOLSTRIP {
   HINSTANCE  hInst;                /* NULL: idBitmap is a handle */
   UINT_PTR   idBitmap;
   INT        iFirst, cPictures;
   HBITMAP    hbmGiven;             /* the larger one, which the toolbar has instead of it */
   HIMAGELIST ahiml[2];             /* or the finer ones, which we draw; the second for what cannot be pressed */
} TOOLSTRIP, *PTOOLSTRIP;

static HWND      s_hwndBar;
static TOOLSTRIP s_aStrips[2 + MAX_EXTENSIONS];
static INT       s_cStrips;

/* The toolbar sees the screen as it is, and draws them itself. */
static BOOL
IsGivenLarger(VOID)
{
   return PictureSize(CX_PICTURE) != CX_PICTURE;
}

/* ---- Made larger ---- */

/* A toolbar takes the four greys of a bitmap for the colours of Windows. */
static DWORD
ColourNow(DWORD dwColour)
{
   switch (dwColour) {
   case 0x000000:
      return SystemColour(COLOR_BTNTEXT);
   case 0x808080:
      return SystemColour(COLOR_BTNSHADOW);
   case 0xC0C0C0:
      return SystemColour(COLOR_BTNFACE);
   case 0xFFFFFF:
      return SystemColour(COLOR_BTNHIGHLIGHT);
   }
   return dwColour;
}

/* The pixels of a bitmap that is not one of sixteen colours in a program, or that an extension has made itself. */
static BOOL
ReadAny(const TOOLSTRIP *pStrip, PSTRIP pPixels)
{
   HBITMAP hbmOwn = pStrip->hInst ? CreateMappedBitmap(pStrip->hInst, (INT_PTR)pStrip->idBitmap, 0, NULL, 0) : NULL;
   HBITMAP hbm = pStrip->hInst ? hbmOwn : (HBITMAP)pStrip->idBitmap;
   BOOL bRead = FALSE;
   BITMAP bm;

   if (hbm && GetObject(hbm, sizeof(bm), &bm) == sizeof(bm) &&
       bm.bmWidth > 0 && bm.bmWidth <= PICTURES_MOST * CX_PICTURE && bm.bmHeight > 0 && bm.bmHeight <= 4 * CY_PICTURE) {
      pPixels->cx = bm.bmWidth;
      pPixels->cy = bm.bmHeight;
      pPixels->pPixels = PixelsOfBitmap(hbm, bm.bmWidth, bm.bmHeight);
      bRead = pPixels->pPixels != NULL;
   }
   if (hbmOwn)
      DeleteObject(hbmOwn);
   return bRead;
}

/* From the face of a button to its light edge. */
static BOOL
IsPaper(DWORD dwColour)
{
   DWORD dwFace = SystemColour(COLOR_BTNFACE), dwLight = SystemColour(COLOR_BTNHIGHLIGHT);
   INT i;

   for (i = 0; i < 24; i += 8) {
      DWORD dw = dwColour >> i & 255, dwOne = dwFace >> i & 255, dwTwo = dwLight >> i & 255;

      if (dw < min(dwOne, dwTwo) || dw > max(dwOne, dwTwo))
         return FALSE;
   }
   return TRUE;
}

/* A toolbar draws what cannot be pressed in one grey, and leaves out what has the colour of the face or of the light
   edge. */
static DWORD
Faded(DWORD dwColour)
{
   return SystemColour(IsPaper(dwColour) ? COLOR_BTNFACE : COLOR_BTNSHADOW);
}

/* It looks for just these two; one between them would count as a line. */
static DWORD
Plain(DWORD dwColour)
{
   return dwColour != SystemColour(COLOR_BTNFACE) && IsPaper(dwColour) ? SystemColour(COLOR_BTNHIGHLIGHT) : dwColour;
}

static HBITMAP
MakeLarger(const TOOLSTRIP *pStrip, BOOL bFaded)
{
   INT cxTo = PictureSize(CX_PICTURE) * PictureSteps();
   INT cyTo = PictureSize(CY_PICTURE) * PictureSteps();
   INT cx = cxTo * pStrip->cPictures;
   DWORD adwNow[16], adwMeaning[256];
   STRIP strip;
   BOOL bNumbers;
   HBITMAP hbm = NULL;
   PDWORD pPixels;
   INT i, cyFrom;

   ZeroMemory(&strip, sizeof(strip));
   bNumbers = pStrip->hInst && StripRead(pStrip->hInst, pStrip->idBitmap, &strip);
   if (!bNumbers && !ReadAny(pStrip, &strip))
      return NULL;

   if (bNumbers) {
      for (i = 0; i < 16; i++)
         adwNow[i] = ColourNow(strip.adwColours[i]);
      StripColours(adwNow, adwMeaning);
   }

   cyFrom = min(strip.cy, CY_PICTURE);
   pPixels = (PDWORD)LocalAlloc(LMEM_FIXED, (SIZE_T)cx * cyTo * sizeof(DWORD));
   if (pPixels) {
      for (i = 0; i < cx * cyTo; i++)
         pPixels[i] = SystemColour(COLOR_BTNFACE);
      for (i = 0; i < pStrip->cPictures && (i + 1) * CX_PICTURE <= strip.cx; i++) {
         if (bNumbers)
            StripTones(&strip, i * CX_PICTURE, 0, CX_PICTURE, cyFrom);
         EnlargeCell(strip.pPixels + i * CX_PICTURE, strip.cx, CX_PICTURE, cyFrom, bNumbers ? adwMeaning : NULL,
                     pPixels + i * cxTo, cx, cxTo, MulDiv(cyTo, cyFrom, CY_PICTURE));
      }
      for (i = 0; i < cx * cyTo && (bFaded || IsGivenLarger()); i++)
         pPixels[i] = bFaded ? Faded(pPixels[i]) : Plain(pPixels[i]);
      hbm = BitmapOfPixels(pPixels, cx, cyTo);
      LocalFree((HLOCAL)pPixels);
   }
   LocalFree((HLOCAL)strip.pPixels);
   return hbm;
}

static HIMAGELIST
MakeList(const TOOLSTRIP *pStrip, BOOL bFaded)
{
   HBITMAP hbm = MakeLarger(pStrip, bFaded);
   HIMAGELIST himl;

   if (!hbm)
      return NULL;

   himl = ImageList_Create(PictureSize(CX_PICTURE) * PictureSteps(), PictureSize(CY_PICTURE) * PictureSteps(),
                           ILC_COLOR24 | ILC_MASK, pStrip->cPictures, 1);
   if (himl && ImageList_AddMasked(himl, hbm, GetSysColor(COLOR_BTNFACE)) != 0) {
      ImageList_Destroy(himl);
      himl = NULL;
   }
   DeleteObject(hbm);
   return himl;
}

static VOID
DropLists(PTOOLSTRIP pStrip)
{
   INT i;

   for (i = 0; i < (INT)COUNTOF(pStrip->ahiml); i++) {
      if (pStrip->ahiml[i])
         ImageList_Destroy(pStrip->ahiml[i]);
      pStrip->ahiml[i] = NULL;
   }
}

/* ---- The toolbar sees the screen as it is: it is given larger ones ---- */

HWND
ToolPicsCreate(HWND hwndParent, DWORD dwStyle, UINT id, INT cPictures, UINT idBitmap, LPCTBBUTTON pButtons)
{
   INT cx = PictureSize(CX_PICTURE), cy = PictureSize(CY_PICTURE);

   s_cStrips = 0;
   if (!IsGivenLarger()) {
      s_hwndBar = CreateToolbarEx(hwndParent, dwStyle, id, cPictures, hAppInstance, idBitmap, pButtons, 0, 0, 0, 0, 0,
                                  sizeof(TBBUTTON));
      if (s_hwndBar) {
         s_aStrips[0].hInst = hAppInstance;
         s_aStrips[0].idBitmap = idBitmap;
         s_aStrips[0].cPictures = cPictures;
         s_cStrips = 1;
      }
      return s_hwndBar;
   }

   s_hwndBar = CreateWindowEx(0, TOOLBARCLASSNAME, NULL, dwStyle, 0, 0, 0, 0, hwndParent, (HMENU)(UINT_PTR)id,
                              hAppInstance, NULL);
   if (s_hwndBar) {
      SendMessage(s_hwndBar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0L);
      SendMessage(s_hwndBar, TB_SETBITMAPSIZE, 0, MAKELONG(cx, cy));
      SendMessage(s_hwndBar, TB_SETBUTTONSIZE, 0, MAKELONG(cx + PictureSize(CX_AROUND), cy + PictureSize(CY_AROUND)));
      ToolPicsAdd(s_hwndBar, hAppInstance, idBitmap, cPictures);
      SendMessage(s_hwndBar, TB_AUTOSIZE, 0, 0L);      /* the list of drives is put in the middle of its height */
   }
   return s_hwndBar;
}

INT
ToolPicsAdd(HWND hwndBar, HINSTANCE hInst, UINT_PTR idBitmap, INT cPictures)
{
   TBADDBITMAP tbab;
   PTOOLSTRIP pStrip = NULL;

   tbab.hInst = hInst;
   tbab.nID = idBitmap;

   if (s_cStrips < (INT)COUNTOF(s_aStrips) && cPictures > 0 && cPictures <= PICTURES_MOST) {
      pStrip = &s_aStrips[s_cStrips++];
      ZeroMemory(pStrip, sizeof(*pStrip));
      pStrip->hInst = hInst;
      pStrip->idBitmap = idBitmap;
      pStrip->cPictures = cPictures;
      if (IsGivenLarger())
         pStrip->hbmGiven = MakeLarger(pStrip, FALSE);
      if (pStrip->hbmGiven) {
         tbab.hInst = NULL;
         tbab.nID = (UINT_PTR)pStrip->hbmGiven;
      }
   }

   cPictures = (INT)SendMessage(hwndBar, TB_ADDBITMAP, cPictures, (LPARAM)&tbab);
   if (pStrip)
      pStrip->iFirst = cPictures;
   return cPictures;
}

/* It knows how to give its own bitmaps the new colours, but not a handle. */
static VOID
GiveAgain(PTOOLSTRIP pStrip)
{
   HBITMAP hbm = MakeLarger(pStrip, FALSE);
   TBREPLACEBITMAP tbrb;

   if (!hbm)
      return;

   tbrb.hInstOld = NULL;
   tbrb.nIDOld = (UINT_PTR)pStrip->hbmGiven;
   tbrb.hInstNew = NULL;
   tbrb.nIDNew = (UINT_PTR)hbm;
   tbrb.nButtons = pStrip->cPictures;
   if (SendMessage(s_hwndBar, TB_REPLACEBITMAP, 0, (LPARAM)&tbrb)) {
      DeleteObject(pStrip->hbmGiven);
      pStrip->hbmGiven = hbm;
   }
   else
      DeleteObject(hbm);
}

VOID
ToolPicsRenew(VOID)
{
   INT i;

   for (i = 0; i < s_cStrips; i++) {
      DropLists(&s_aStrips[i]);
      if (s_aStrips[i].hbmGiven)
         GiveAgain(&s_aStrips[i]);
   }
   if (s_hwndBar)
      InvalidateRect(s_hwndBar, NULL, TRUE);
}

VOID
ToolPicsForgetExtensions(VOID)
{
   INT i, cKept = 0;

   /* A larger bitmap stays: the toolbar has it, and has no way to give one back. */
   for (i = 0; i < s_cStrips; i++) {
      if (s_aStrips[i].hInst == hAppInstance)
         s_aStrips[cKept++] = s_aStrips[i];
      else
         DropLists(&s_aStrips[i]);
   }
   s_cStrips = cKept;
}

/* ---- It does not see it: the button is the same, and we draw the finer picture on it ---- */

/* From the header of Windows XP's themes, which older tools do not have. */
#define PART_BUTTON       1
#define STATE_NORMAL      1
#define STATE_HOT         2
#define STATE_PRESSED     3
#define STATE_DISABLED    4
#define STATE_CHECKED     5
#define STATE_HOTCHECKED  6

typedef HANDLE  (WINAPI *PFNOPEN)(HWND, LPCWSTR);
typedef HRESULT (WINAPI *PFNCLOSE)(HANDLE);
typedef HRESULT (WINAPI *PFNBACK)(HANDLE, HDC, INT, INT, const RECT *, const RECT *);

static INT
StateOf(UINT uState)
{
   if (uState & CDIS_DISABLED)
      return STATE_DISABLED;
   if (uState & CDIS_SELECTED)
      return STATE_PRESSED;
   if (uState & CDIS_CHECKED)
      return (uState & CDIS_HOT) ? STATE_HOTCHECKED : STATE_CHECKED;
   return (uState & CDIS_HOT) ? STATE_HOT : STATE_NORMAL;
}

/* FALSE without a theme, or if the user wants none for the toolbar. */
static BOOL
DrawThemed(HWND hwndBar, HDC hdc, const RECT *prc, UINT uState)
{
   PFNOPEN pfnOpen;
   PFNCLOSE pfnClose;
   PFNBACK pfnBack;
   HANDLE hTheme;
   BOOL bDrawn;

   if (!hUxTheme)
      return FALSE;
   pfnOpen = (PFNOPEN)(void *)GetProcAddress((HMODULE)hUxTheme, "OpenThemeData");
   pfnClose = (PFNCLOSE)(void *)GetProcAddress((HMODULE)hUxTheme, "CloseThemeData");
   pfnBack = (PFNBACK)(void *)GetProcAddress((HMODULE)hUxTheme, "DrawThemeBackground");
   hTheme = pfnOpen && pfnClose && pfnBack ? pfnOpen(hwndBar, L"Toolbar") : NULL;
   if (!hTheme)
      return FALSE;

   bDrawn = SUCCEEDED(pfnBack(hTheme, hdc, PART_BUTTON, StateOf(uState), prc, NULL));
   pfnClose(hTheme);
   return bDrawn;
}

static VOID
DrawButton(HWND hwndBar, HDC hdc, const RECT *prc, UINT uState)
{
   COLORREF rgbFace = GetSysColor(COLOR_BTNFACE), rgbLight = GetSysColor(COLOR_BTNHIGHLIGHT);
   RECT rc = *prc;
   HBRUSH hbr;

   if (DrawThemed(hwndBar, hdc, prc, uState))
      return;

   DrawEdge(hdc, &rc, (uState & (CDIS_SELECTED | CDIS_CHECKED)) ? EDGE_SUNKEN : EDGE_RAISED,
            BF_RECT | BF_MIDDLE | BF_ADJUST);

   /* One that stays down is lighter than one that is being pressed. */
   if ((uState & (CDIS_SELECTED | CDIS_CHECKED)) != CDIS_CHECKED)
      return;
   hbr = CreateSolidBrush(RGB((GetRValue(rgbFace) + GetRValue(rgbLight)) / 2,
                              (GetGValue(rgbFace) + GetGValue(rgbLight)) / 2,
                              (GetBValue(rgbFace) + GetBValue(rgbLight)) / 2));
   if (hbr) {
      FillRect(hdc, &rc, hbr);
      DeleteObject(hbr);
   }
}

static HICON
IconOf(INT iPicture, BOOL bFaded)
{
   INT i;

   for (i = 0; i < s_cStrips; i++) {
      PTOOLSTRIP pStrip = &s_aStrips[i];

      if (iPicture < pStrip->iFirst || iPicture >= pStrip->iFirst + pStrip->cPictures)
         continue;
      if (!pStrip->ahiml[bFaded])
         pStrip->ahiml[bFaded] = MakeList(pStrip, bFaded);
      return pStrip->ahiml[bFaded] ?
         ImageList_GetIcon(pStrip->ahiml[bFaded], iPicture - pStrip->iFirst, ILD_TRANSPARENT) : NULL;
   }
   return NULL;
}

static BOOL
DrawOne(HWND hwndBar, HDC hdc, UINT_PTR id, const RECT *prc, UINT uState)
{
   INT i = (INT)SendMessage(hwndBar, TB_COMMANDTOINDEX, id, 0L);
   TBBUTTON tbb;
   HICON hIcon;

   if (i < 0 || !SendMessage(hwndBar, TB_GETBUTTON, i, (LPARAM)&tbb) || (tbb.fsStyle & TBSTYLE_SEP))
      return FALSE;

   hIcon = IconOf(tbb.iBitmap, (uState & CDIS_DISABLED) != 0);
   if (!hIcon)
      return FALSE;

   /* A toolbar moves the picture of a button that is down. */
   i = (uState & (CDIS_SELECTED | CDIS_CHECKED)) ? 1 : 0;
   DrawButton(hwndBar, hdc, prc, uState);
   DrawIconEx(hdc, (prc->left + prc->right - CX_PICTURE) / 2 + i, (prc->top + prc->bottom - CY_PICTURE) / 2 + i, hIcon,
              CX_PICTURE, CY_PICTURE, 0, NULL, DI_NORMAL);
   DestroyIcon(hIcon);
   return TRUE;
}

UINT
ToolPicsDraw(LPNMTBCUSTOMDRAW pDraw)
{
   if (PictureSteps() == 1)
      return TRUE;      /* as to everything else that it tells */

   if (pDraw->nmcd.dwDrawStage == CDDS_PREPAINT)
      return CDRF_NOTIFYITEMDRAW;
   if (pDraw->nmcd.dwDrawStage == CDDS_ITEMPREPAINT &&
       DrawOne(pDraw->nmcd.hdr.hwndFrom, pDraw->nmcd.hdc, pDraw->nmcd.dwItemSpec, &pDraw->nmcd.rc,
               pDraw->nmcd.uItemState))
      return CDRF_SKIPDEFAULT;
   return CDRF_DODEFAULT;
}
