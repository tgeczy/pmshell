/*
 * FLATBUTTON.H
 *   A button that looks like one of a toolbar: a picture and a word, and a
 *   frame only while the mouse or the keyboard is on it. For Windows and for
 *   a screen reader it is a button like any other.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* NULL if there is no room for it in memory. Its parent hands WM_DRAWITEM to FlatButton_Draw. */
HWND FlatButton_Create(HWND hwndParent, UINT id, const WCHAR *pszWord, UINT idIcon);

/* The size of its picture in pixels. */
void FlatButton_SetPictureSize(HWND hwndButton, int cx);

/* Draws it. As wide as it is high, or less, it shows no word. */
void FlatButton_Draw(const DRAWITEMSTRUCT *pdis);
