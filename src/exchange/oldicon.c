/*
 * OLDICON.C
 *   Pictures of programs in 16 colors.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "oldicon.h"

#define SIDE        32
#define CB_COLORS   (SIDE * SIDE / 2)
#define CB_MASK     (SIDE * SIDE / 8)

typedef struct ICONHEAD {
    BITMAPINFOHEADER bih;
    RGBQUAD          aColors[16];
} ICONHEAD;

/* The colors of every screen with 16 of them. */
static const DWORD c_aColors[16] = {
    0x000000, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0xC0C0C0,
    0x808080, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF
};

typedef struct CANVAS {
    HDC     hdc;
    HBITMAP hbm, hbmOld;
    void   *pvBits;
} CANVAS;

static BOOL Canvas_Open(CANVAS *pc, ICONHEAD *ph, WORD cBits)
{
    ZeroMemory(pc, sizeof(*pc));
    pc->hdc = CreateCompatibleDC(NULL);
    ph->bih.biBitCount = cBits;
    if (pc->hdc != NULL)
        pc->hbm = CreateDIBSection(pc->hdc, (const BITMAPINFO *)ph, DIB_RGB_COLORS, &pc->pvBits, NULL, 0);
    if (pc->hbm != NULL)
        pc->hbmOld = SelectObject(pc->hdc, pc->hbm);
    return pc->hbm != NULL;
}

static void Canvas_Close(CANVAS *pc)
{
    if (pc->hbm != NULL)
    {
        SelectObject(pc->hdc, pc->hbmOld);
        DeleteObject(pc->hbm);
    }
    if (pc->hdc != NULL)
        DeleteDC(pc->hdc);
}

/*
 * Draws one half of it into bits with so many for a dot; Windows picks the
 * nearest colors. First with all colors: what is half transparent is not
 * drawn rightly on less.
 */
static BOOL DrawHalf(HICON hIcon, ICONHEAD *ph, WORD cBits, UINT fHow, BYTE *pbOut, UINT cb)
{
    CANVAS full, half;
    RECT rc = { 0, 0, SIDE, SIDE };
    BOOL fDone = Canvas_Open(&full, ph, 32);

    fDone = Canvas_Open(&half, ph, cBits) && fDone;
    if (fDone)
    {
        FillRect(full.hdc, &rc, GetStockObject(WHITE_BRUSH));
        fDone = DrawIconEx(full.hdc, 0, 0, hIcon, SIDE, SIDE, 0, NULL, fHow) &&
            BitBlt(half.hdc, 0, 0, SIDE, SIDE, full.hdc, 0, 0, SRCCOPY);
        GdiFlush();
        CopyMemory(pbOut, half.pvBits, cb);
    }
    Canvas_Close(&half);
    Canvas_Close(&full);
    return fDone;
}

BOOL OldIcon_Make(const WCHAR *pszFile, int iIcon, BYTE *pbIcon)
{
    BYTE *pbColors = pbIcon + sizeof(ICONHEAD), *pbMask = pbColors + CB_COLORS;
    ICONHEAD head;
    HICON hIcon = NULL;
    UINT uId, i;
    BOOL fDone;

    if (PrivateExtractIconsW(pszFile, iIcon, SIDE, SIDE, &hIcon, &uId, 1, 0) != 1 || hIcon == NULL)
        return FALSE;

    ZeroMemory(&head, sizeof(head));
    head.bih.biSize = sizeof(head.bih);
    head.bih.biWidth = SIDE;
    head.bih.biHeight = SIDE;
    head.bih.biPlanes = 1;

    /* The mask has two colors: 0 is the picture, and 1 is what shows through. */
    head.aColors[1].rgbRed = head.aColors[1].rgbGreen = head.aColors[1].rgbBlue = 0xFF;
    fDone = DrawHalf(hIcon, &head, 1, DI_MASK, pbMask, CB_MASK);
    for (i = 0; i < 16; i++)
        CopyMemory(&head.aColors[i], &c_aColors[i], sizeof(DWORD));
    fDone = fDone && DrawHalf(hIcon, &head, 4, DI_NORMAL, pbColors, CB_COLORS);
    DestroyIcon(hIcon);

    /* Where it shows through the color has to be black, or it is turned into another one. */
    for (i = 0; fDone && i < SIDE * SIDE; i++)
        if (pbMask[i / 8] & (0x80 >> i % 8))
            pbColors[i / 2] &= i % 2 == 0 ? 0x0F : 0xF0;

    /* In an icon file the height is that of both halves. */
    head.bih.biBitCount = 4;
    head.bih.biHeight = 2 * SIDE;
    head.bih.biSizeImage = CB_COLORS + CB_MASK;
    CopyMemory(pbIcon, &head, sizeof(head));
    return fDone;
}
