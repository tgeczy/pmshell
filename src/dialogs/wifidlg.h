/*
 * WIFIDLG.H
 *   The list of wireless networks, where one is joined, left or forgotten.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Posted to the frame to open it, so that the list it was chosen from can close first. */
#define WM_OPENWIFI (WM_APP + 13)

/* If it is open already it comes to the front. */
void WifiDlg_Show(void);
