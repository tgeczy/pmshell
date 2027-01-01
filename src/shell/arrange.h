/*
 * ARRANGE.H
 *   Cascades or tiles the windows of programs, as the Task List of Windows
 *   3.1 did and the menu of the taskbar does.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

enum { ARRANGE_CASCADE, ARRANGE_TILE, ARRANGE_SIDEBYSIDE };

/*
 * The first window is the one in front. Those that are minimized stay so,
 * and a program that does not answer is left alone. Returns how many were
 * arranged.
 */
UINT Arrange_Windows(const HWND *ahwnd, UINT cWindows, int nHow);
