/*
 * NETWORK.H
 *   Whether the computer has a network, and what it is called.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

enum { NETWORK_NONE, NETWORK_LOCAL, NETWORK_INTERNET };

/* pszName is "" where Windows gives no name. */
int Network_Get(WCHAR *pszName, UINT cchName);
