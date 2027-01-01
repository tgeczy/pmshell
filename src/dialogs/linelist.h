/*
 * LINELIST.H
 *   A list of lines in a dialog, each with an id. It is a list view, of
 *   which a screen reader says "3 of 8", which it does not for a list box.
 *   It can be filled again while it is open: only what has changed is
 *   touched, and the user stays on their line.
 *
 *   A screen reader gets at most 255 characters of a line from Windows, or
 *   some 500 of each column if it asks for the columns. What is longer
 *   belongs in a column of its own.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#define LINE_COLUMNS    3

typedef struct LINEFILL {
    HWND  hwndList;
    int   iNext;
    int   iChosen;          /* when it began */
    DWORD_PTR idChosen;
    BOOL  fQuiet;           /* the user has not asked: the line they are on is not read to them again */
    BOOL  fMoved;           /* lines have come or gone */
} LINEFILL;

/* The columns share the width, in percent; 0 is one that is not there. */
void LineList_Init(HWND hwndList, const int acxPercent[LINE_COLUMNS]);

/* All the lines, in their order. A column may be NULL. No id comes twice. */
void LineList_Begin(LINEFILL *pf, HWND hwndList, BOOL fQuiet);
void LineList_Add(LINEFILL *pf, DWORD_PTR id, const WCHAR *pszFirst, const WCHAR *pszSecond, const WCHAR *pszThird);

/* Where the user is to be at the end, if not where they were: on this line, or without it at this place. */
void LineList_Want(LINEFILL *pf, DWORD_PTR id, int iElse);

/* Small pictures beside the lines, kept by who has the list. A screen reader is not told of them. */
#define LINE_PICTURES   512

typedef struct LINEPICTURES {
    HIMAGELIST himl;
    UINT       cPictures;
    DWORD_PTR  aid[LINE_PICTURES];
    HICON      ahIcon[LINE_PICTURES];   /* only to see whether it is another one now */
} LINEPICTURES;

/* Makes room for them, once for a list; and forgets them all, before it is filled with something else. */
void LineList_InitPictures(HWND hwndList, LINEPICTURES *pPictures);
void LineList_ForgetPictures(LINEPICTURES *pPictures);

/* For the line that was added last, of that id. The icon may be destroyed afterwards. NULL leaves the place empty. */
void LineList_SetPicture(LINEFILL *pf, LINEPICTURES *pPictures, DWORD_PTR id, HICON hIcon);

/* The line with this id stays as it is, if there is one. */
void LineList_Keep(LINEFILL *pf, DWORD_PTR id);

/* TRUE if the user is on another line now, because theirs is gone or there was none. */
BOOL LineList_End(LINEFILL *pf);

/*
 * The keyboard goes to the list, unless it is there or on OK or Cancel. For
 * when the user's line is gone, before what belonged to it is hidden or
 * disabled: Windows takes the keyboard away from such a control.
 */
void LineList_TakeKeyboard(HWND hwndList);

/* The line the user is on, or 0. */
DWORD_PTR LineList_GetChosen(HWND hwndList);

/* For WM_NOTIFY: the user has gone to another line, or has clicked one twice. */
BOOL LineList_IsNewChoice(const NMHDR *pnm);
BOOL LineList_IsDoubleClick(const NMHDR *pnm);
