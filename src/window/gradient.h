/*
 * GRADIENT.H
 *   Fills a rectangle with one colour that turns into another from top to
 *   bottom. By hand, as the function of Windows is in a DLL of its own.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

void Gradient_Fill(HDC hdc, const RECT *prc, COLORREF crTop, COLORREF crBottom);
