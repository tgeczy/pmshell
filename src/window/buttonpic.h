/*
 * BUTTONPIC.H
 *   A small picture on a button, to the left of its text.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* cx is the size of the picture, cxLeft the room before it. FALSE on Windows 2000, whose buttons have a word only. */
BOOL ButtonPic_Set(HWND hwndButton, UINT idIcon, int cx, int cxLeft);

/* Before the button goes, if the program does not end with it. */
void ButtonPic_Free(HWND hwndButton);
