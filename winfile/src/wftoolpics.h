/********************************************************************

   wftoolpics.h

   The pictures of the toolbar, sharp on a screen that is scaled.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>
#include <commctrl.h>

/* CreateToolbarEx for a toolbar without buttons yet, whose pictures are the first cPictures of a bitmap of ours. */
HWND ToolPicsCreate(HWND hwndParent, DWORD dwStyle, UINT id, INT cPictures, UINT idBitmap, LPCTBBUTTON pButtons);

/* TB_ADDBITMAP, and the same answer. Without an hInst the bitmap is a handle. */
INT ToolPicsAdd(HWND hwndBar, HINSTANCE hInst, UINT_PTR idBitmap, INT cPictures);

/* NM_CUSTOMDRAW of the toolbar: what it is to be answered. */
UINT ToolPicsDraw(LPNMTBCUSTOMDRAW pDraw);

/* The colours of Windows, or what PictureSteps says, have changed. */
VOID ToolPicsRenew(VOID);

/* The extensions go, and their bitmaps with them. */
VOID ToolPicsForgetExtensions(VOID);
