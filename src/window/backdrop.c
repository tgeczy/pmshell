/*
 * BACKDROP.C
 *   What is behind the group windows.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "backdrop.h"
#include "colors.h"
#include "dpi.h"
#include "picturefile.h"
#include "settings.h"
#include "util.h"

#define PATTERN_SIDE    8
#define ENLARGED_MOST   4
#define TILE_MOST       256     /* a picture no larger than this is laid out like tiles */

/* Eight lines of eight dots each, which fit on to themselves on all sides; in the order of BACKDROP_*. */
static const BYTE c_aabPatterns[][PATTERN_SIDE] = {
    { 0x00, 0x40, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00 },     /* dots */
    { 0xEA, 0x0A, 0xEA, 0x00, 0xAE, 0xA0, 0xAE, 0x00 },     /* weave */
    { 0x10, 0x28, 0x44, 0x82, 0x01, 0x82, 0x44, 0x28 },     /* diamonds */
    { 0xFF, 0x80, 0x80, 0x80, 0xFF, 0x08, 0x08, 0x08 },     /* bricks */
    { 0xFF, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80 },     /* squares */
    { 0x03, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0, 0x81 },     /* stripes */
    { 0x00, 0x30, 0x48, 0x84, 0x03, 0x00, 0x00, 0x00 },     /* waves */
    { 0xF0, 0xF0, 0xF0, 0xF0, 0x0F, 0x0F, 0x0F, 0x0F },     /* checks */
};

static HWND    s_hwnd;
static WNDPROC s_pfnClient;
static HBRUSH  s_hbr;           /* a pattern, or a picture that is laid out like tiles */
static HBITMAP s_hbmPicture;    /* one that fills the room */
static SIZE    s_sizePicture;
static WCHAR   s_szMade[MAX_PATH];     /* the file of the picture, and when it was written */
static FILETIME s_ftMade;
static BOOL    s_fMade;         /* the two above are what the settings say; NULL means a plain colour */

/* ---- Making it ---- */

static HBRUSH MakePattern(const BYTE *pbLines)
{
    /* A dot is as large to the eye on any screen. */
    int n = max(1, min((Dpi_Metric(SM_CXICON) + 16) / 32, ENLARGED_MOST));
    BYTE ab[PATTERN_SIDE * ENLARGED_MOST * ((PATTERN_SIDE * ENLARGED_MOST + 15) / 16 * 2)];
    int cbLine = (PATTERN_SIDE * n + 15) / 16 * 2;
    HBITMAP hbm;
    HBRUSH hbr = NULL;
    int x, y;

    ZeroMemory(ab, sizeof(ab));
    for (y = 0; y < PATTERN_SIDE * n; y++)
    {
        for (x = 0; x < PATTERN_SIDE * n; x++)
        {
            if (pbLines[y / n] & (0x80 >> (x / n)))
                ab[y * cbLine + x / 8] |= (BYTE)(0x80 >> (x % 8));
        }
    }

    hbm = CreateBitmap(PATTERN_SIDE * n, PATTERN_SIDE * n, 1, 1, ab);
    if (hbm != NULL)
    {
        hbr = CreatePatternBrush(hbm);
        DeleteObject(hbm);
    }
    return hbr;
}

static void Drop(void)
{
    if (s_hbr != NULL)
        DeleteObject(s_hbr);
    s_hbr = NULL;
    if (s_hbmPicture != NULL)
        DeleteObject(s_hbmPicture);
    s_hbmPicture = NULL;
    s_fMade = FALSE;
}

static void GetTimeOf(const WCHAR *pszFile, FILETIME *pft)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;

    ZeroMemory(pft, sizeof(*pft));
    if (GetFileAttributesExW(pszFile, GetFileExInfoStandard, &fad))
        *pft = fad.ftLastWriteTime;
}

static void Make(void)
{
    if (s_fMade)
        return;
    s_fMade = TRUE;

    if (g_settings.nBackdrop == BACKDROP_PICTURE)
    {
        Str_Copy(s_szMade, ARRAYSIZE(s_szMade), g_settings.szBackPicture);
        GetTimeOf(s_szMade, &s_ftMade);
        s_hbmPicture = PictureFile_Load(g_settings.szBackPicture, &s_sizePicture);
        if (s_hbmPicture != NULL && s_sizePicture.cx <= TILE_MOST && s_sizePicture.cy <= TILE_MOST)
        {
            s_hbr = CreatePatternBrush(s_hbmPicture);
            DeleteObject(s_hbmPicture);
            s_hbmPicture = NULL;
        }
    }
    else if (g_settings.nBackdrop > BACKDROP_PLAIN &&
        g_settings.nBackdrop - BACKDROP_PLAIN <= (int)ARRAYSIZE(c_aabPatterns))
        s_hbr = MakePattern(c_aabPatterns[g_settings.nBackdrop - BACKDROP_PLAIN - 1]);
}

/* ---- Painting it ---- */

static COLORREF GetColor(void)
{
    if (Colors_IsHighContrast())
        return GetSysColor(COLOR_APPWORKSPACE);
    return g_settings.crBackdrop != CLR_DEFAULT ? g_settings.crBackdrop : BACKDROP_COLOR;
}

HBRUSH Backdrop_TakePlain(HDC hdc)
{
    return Colors_TakeBrush(hdc, GetColor());
}

/* All of the room, in its own proportions; what is too much is cut off on both sides. */
static BOOL PaintPicture(HDC hdc, const RECT *prc)
{
    HDC hdcPicture = CreateCompatibleDC(hdc);
    int cx = s_sizePicture.cx;
    int cy = s_sizePicture.cy;
    HGDIOBJ hOld;
    BOOL fDone;

    if (hdcPicture == NULL)
        return FALSE;

    if (MulDiv(cx, prc->bottom, prc->right) <= cy)
        cy = max(1, MulDiv(cx, prc->bottom, prc->right));
    else
        cx = max(1, min(cx, MulDiv(cy, prc->right, prc->bottom)));

    hOld = SelectObject(hdcPicture, s_hbmPicture);
    SetStretchBltMode(hdc, HALFTONE);
    SetBrushOrgEx(hdc, 0, 0, NULL);
    fDone = StretchBlt(hdc, 0, 0, prc->right, prc->bottom, hdcPicture, (s_sizePicture.cx - cx) / 2,
        (s_sizePicture.cy - cy) / 2, cx, cy, SRCCOPY);
    SelectObject(hdcPicture, hOld);
    DeleteDC(hdcPicture);
    return fDone;
}

static void Paint(HWND hwnd, HDC hdc)
{
    BOOL fPlain = Colors_IsHighContrast();
    COLORREF cr = GetColor();
    int nSaved = SaveDC(hdc);
    RECT rc;

    GetClientRect(hwnd, &rc);
    if (!fPlain)
        Make();

    if (IsRectEmpty(&rc))
        fPlain = TRUE;
    if (fPlain || (s_hbr == NULL && (s_hbmPicture == NULL || !PaintPicture(hdc, &rc))))
        FillRect(hdc, &rc, Colors_TakeBrush(hdc, cr));
    else if (s_hbr != NULL)
    {
        /* Of a pattern the dots that are set take the colour behind text, the others that of text. */
        SetTextColor(hdc, cr);
        SetBkColor(hdc, Colors_Shade(cr));
        SetBrushOrgEx(hdc, 0, 0, NULL);
        FillRect(hdc, &rc, s_hbr);
    }
    RestoreDC(hdc, nSaved);
}

static LRESULT CALLBACK ClientProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    WNDPROC pfnClient = s_pfnClient;
    LRESULT lResult;

    switch (uMsg)
    {
    case WM_ERASEBKGND:
        Paint(hwnd, (HDC)wParam);
        return TRUE;

    case WM_SIZE:
    case WM_HSCROLL:
    case WM_VSCROLL:
        /* What Windows moves along with the groups would not fit on to what it leaves to be painted. */
        lResult = CallWindowProcW(pfnClient, hwnd, uMsg, wParam, lParam);
        if (s_hbr != NULL || s_hbmPicture != NULL)
            InvalidateRect(hwnd, NULL, TRUE);
        return lResult;

    case WM_NCDESTROY:
        Drop();
        s_hwnd = NULL;
        break;
    }
    return CallWindowProcW(pfnClient, hwnd, uMsg, wParam, lParam);
}

/* ---- For the rest of the program ---- */

void Backdrop_Attach(HWND hwndClient)
{
    s_hwnd = hwndClient;
    s_pfnClient = (WNDPROC)SetWindowLongPtrW(hwndClient, GWLP_WNDPROC, (LONG_PTR)ClientProc);
}

/* To load a large picture takes its time: the same one stays. */
static BOOL IsPictureStill(void)
{
    FILETIME ft;

    if (!s_fMade || g_settings.nBackdrop != BACKDROP_PICTURE || (s_hbr == NULL && s_hbmPicture == NULL) ||
        lstrcmpiW(s_szMade, g_settings.szBackPicture) != 0)
        return FALSE;
    GetTimeOf(s_szMade, &ft);
    return CompareFileTime(&ft, &s_ftMade) == 0;
}

void Backdrop_Update(void)
{
    if (!IsPictureStill())
        Drop();
    if (s_hwnd != NULL)
        InvalidateRect(s_hwnd, NULL, TRUE);
}

BOOL Backdrop_CanShow(const WCHAR *pszPicture)
{
    SIZE size;
    HBITMAP hbm = PictureFile_Load(pszPicture, &size);

    if (hbm != NULL)
        DeleteObject(hbm);
    return hbm != NULL;
}
