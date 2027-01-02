/*
 * EXITPIC.H
 *   The pictures on the buttons of Exit Windows. They are drawn, not
 *   loaded, so they are sharp on every screen and take no room in the
 *   program.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#define EXITPIC_FLAG    (-1)

/*
 * Draws the picture of one EXITWIN_*, or the flag, as a square of that size. With crPlain
 * other than CLR_INVALID it is in that colour on the background alone, for
 * high contrast.
 */
void ExitPic_Draw(HDC hdc, int x, int y, int cx, int nHow, COLORREF crPlain);
