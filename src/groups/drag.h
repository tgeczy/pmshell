/*
 * DRAG.H
 *   An item is dragged from one group to another with the mouse, open or
 *   minimized: moved, or copied with Ctrl. Escape gives up.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* The mouse is captured by hwndGroup until the button is let go. */
void Drag_Begin(HWND hwndGroup, HWND hwndList, int iItem);

/* TRUE while something is dragged. */
BOOL Drag_IsOn(void);
void Drag_Cancel(void);

/* For the window that has the mouse: WM_MOUSEMOVE, WM_LBUTTONUP and WM_CAPTURECHANGED. TRUE if it was handled. */
BOOL Drag_OnMessage(HWND hwndGroup, UINT uMsg, LPARAM lParam);
