/*
 * editkeys.h
 *
 * Ctrl+A in every edit field of the program. Windows knows it in some
 * kinds of edit fields and on some versions only. File Manager uses it too.
 *
 * Copyright (c) 2026 Tamas Geczy
 * Licensed under the MIT License.
 */

#pragma once

#include <windows.h>

/* For all windows of this thread, those that come later included, until it ends. */
void EditKeys_Start(void);
