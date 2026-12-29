/*
 * NAMES2000.H
 *   The names for screen readers, on Windows 2000.
 *
 *   Since Windows XP the system keeps the names that a program gives its
 *   windows, and puts them into the answers that a screen reader gets.
 *   Windows 2000 has no such service. This is one for the windows of the
 *   program itself, with the same interface, so that whoever gives names
 *   need not know. win2000.c hands it out if Windows has none.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include <windows.h>

/* The service, as an IAccPropServices. One for the program, for as long as it runs. */
HRESULT Names2000_Get(void **ppv);
