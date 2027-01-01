/*
 * ICONROW.H
 *   A row of icons with their names, each a line of a real list, and a
 *   button at each end if not all of them fit: the minimized windows along
 *   the bottom of the screen, and the minimized groups in PMShell.
 *
 *   Because they are lines of a list, Windows itself tells a screen reader
 *   what is where, and a finger that lands anywhere on a place finds it.
 *
 *   The window the row is in belongs to who uses it. It says what there is,
 *   hands its messages on, and is called when something is to happen.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Who uses it, and for what. */
typedef struct ICONROWOWNER {
    UINT idList;
    UINT idPrevious;
    UINT idNext;
    UINT idsLine;               /* a line as a screen reader has it: the name, its place, how many */
    int  nBackColor;            /* COLOR_* behind it; not used with pfnGetBrush */
    BOOL fDesktop;              /* the picture of the desktop is behind it as well */
    BOOL fKeys;                 /* the keyboard goes into the list; without, the row never takes it */

    void  (*pfnGetName)(int i, WCHAR *pszOut, UINT cchOut);
    HICON (*pfnGetIcon)(int i);
    void  (*pfnOpen)(int i);
    void  (*pfnChoose)(int i);      /* a click; only without fKeys. -1 if none is chosen */
    void  (*pfnTurned)(void);       /* a button has brought others, and the first of them is chosen; only with fKeys */
    BOOL  (*pfnOnList)(UINT uMsg, WPARAM wParam, LPARAM lParam);    /* of the list; TRUE: dealt with */
    HBRUSH (*pfnGetBrush)(HDC hdc); /* for what is behind it, if that is no colour of Windows; it is not deleted */
} ICONROWOWNER;

typedef struct ICONROW {
    const ICONROWOWNER *pOwner;
    HWND    hwnd;
    HWND    hwndList;
    HWND    hwndPrevious;
    HWND    hwndNext;
    HWND    hwndTip;
    int     iTip;               /* whose whole name it has */
    HFONT   hFont;
    SIZE    sizeIcon;
    SIZE    sizeItem;
    int     cxTurn;             /* one of the buttons at the ends */
    int     cItems;
    int     cShown;             /* so many fit */
    int     nWheel;             /* of a turn of the wheel that is not whole yet */
} ICONROW;

/* Makes the list and the buttons in this window. */
BOOL IconRow_Create(ICONROW *pRow, const ICONROWOWNER *pOwner, HWND hwnd);

/* The window is gone, and the row with it. */
void IconRow_Free(ICONROW *pRow);

/* What the sizes of Windows are now, on a screen of this scaling; 0 if Windows has said nothing. */
void IconRow_TakeMetrics(ICONROW *pRow, UINT nDpi);

/* So many there are now, all asked for anew. iChosen is -1 for none. */
void IconRow_Fill(ICONROW *pRow, int cItems, int iChosen);

/* Lays them out in this width. Returns how much of it they take; the height is sizeItem.cy. */
int IconRow_Place(ICONROW *pRow, int cxRoom);

int IconRow_GetChosen(const ICONROW *pRow);

/* -1 for none. The row turns so that it is seen. */
void IconRow_Choose(ICONROW *pRow, int i);

/* The one at this point of the screen, or -1. */
int IconRow_FromPoint(const ICONROW *pRow, POINT pt);

/* The window hands its messages to this. TRUE: dealt with, and *plResult is the answer. */
BOOL IconRow_OnMessage(ICONROW *pRow, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT *plResult);
