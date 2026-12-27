/*
 * SCREENS.H
 *   Which screens Windows shows its picture on, when there are two:
 *   what Windows+P asks. Windows 7 and later remember the choice for
 *   the screens that are connected; older ones have no such thing.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

enum { SCREENS_FIRST, SCREENS_SAME, SCREENS_WIDER, SCREENS_SECOND, SCREENS_CHOICES };

/* TRUE if this Windows can be asked. */
BOOL Screens_CanChoose(void);

/* What is chosen now, or -1 if Windows does not say. */
int  Screens_Get(void);

/* FALSE if Windows cannot, as with one screen only; nothing has changed then. */
BOOL Screens_Set(int nChoice);
