/********************************************************************

   wfpictures.h

   The pictures of files, folders and drives, sharp on a screen that is scaled.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* There are two ways a screen with larger letters comes to File Manager.

   The program sees it: Windows 2000 and XP, and Windows Vista and 7 as long as the letters are made larger the way
   of Windows XP. Then a length that was made for 96 dots to the inch is taken through PictureSize, and so are the
   pictures.

   The program does not see it, and everything is 96 dots for it: Windows 10 and 11 (gdiScaling in the manifest).
   Windows then draws letters and lines two, three or more times as fine, and a picture too if it is given one that
   has more pixels than the place it goes to. PictureSteps says how many times. */

/* A length for 96 dots to the inch, as it is on this screen. With 96 dots it is the same length. */
INT PictureSize(INT n);

/* How many pixels Windows has for each one the program sees, on the screen where the window is. Mostly 1. */
INT PictureSteps(VOID);

/* The main window was moved, or the screen has changed: pictures for the one it is on now. */
VOID PicturesFollow(HWND hwndMain);

/* At the end of LoadBitmaps: what hdcMem holds is made larger, if it has to be. */
VOID PicturesEnlarge(VOID);

/* BitBlt from hdcMem. The lengths are those the program sees: dxFolder, dyDriveBitmap and so on. */
VOID PictureDraw(HDC hdc, INT x, INT y, INT cx, INT cy, INT xFrom, INT yFrom, DWORD dwRop);

/* The small picture of a kind of file, as fine as it will be drawn; or NULL. DestroyIcon is for the caller. */
HICON PictureOfFile(LPCWSTR pszFile, INT iIcon);
