/********************************************************************

   wfenlarge.h

   A strip of small pictures, each of them made larger.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* A colour of Windows, as 0x00RRGGBB. */
DWORD SystemColour(INT nIndex);

/* Lines of pixels from the top, without a gap between them: as a bitmap for the screen, and out of one (LocalFree). */
HBITMAP BitmapOfPixels(const DWORD *pPixels, INT cx, INT cy);
PDWORD PixelsOfBitmap(HBITMAP hbm, INT cx, INT cy);

/* A strip out of the program: every pixel is the number of its colour, made with ENLARGE_TONE. */
#define ENLARGE_TONE(a, b)    ((DWORD)((a) | (b) << 4))     /* halfway between two of the sixteen colours */

typedef struct _STRIP {
   INT    cx, cy;
   DWORD  adwColours[16];     /* 0x00RRGGBB, as they are in the file */
   PDWORD pPixels;            /* line by line from the top; LocalFree */
} STRIP, *PSTRIP;

/* TRUE for a bitmap of sixteen colours that is whole. */
BOOL StripRead(HINSTANCE hInst, UINT_PTR id, PSTRIP pStrip);

/* Where chequered pixels stand for a colour between two, they become that colour: seen large they are only a pattern.
   Before EnlargeCell, one picture at a time. */
VOID StripTones(PSTRIP pStrip, INT x, INT y, INT cx, INT cy);

/* What each number means, from the sixteen colours that are wanted now. */
VOID StripColours(const DWORD adwColours[16], DWORD adwMeaning[256]);

/* One picture of cx by cy, made cxTo by cyTo. Slanting lines stay lines and right angles stay right angles; only a size
   that is no whole number of times the small one gets soft edges. Without pMeaning the pixels are colours already. */
BOOL EnlargeCell(const DWORD *pFrom, INT cxLine, INT cx, INT cy, const DWORD *pMeaning,
                 PDWORD pTo, INT cxLineTo, INT cxTo, INT cyTo);
