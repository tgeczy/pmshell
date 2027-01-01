/*
 * DESKMENU.H
 *   The menu that Windows and other programs have for the empty spot of the
 *   desktop. File Manager shows it, in a run of its own: what other programs
 *   put into it never comes into the shell. See winfile/src/wfdeskmenu.h.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include <windows.h>

void DeskMenu_Show(HWND hwndOwner, POINT pt);
