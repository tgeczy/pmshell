/*
 * TRAYDLG.H
 *   The two lists of the notification area: the icons programs have put
 *   there, and the notifications they have shown.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* No owner if it may be asked for in any program: with PMShell minimized it would be hidden too. */
void TrayDlg_ShowIcons(HWND hwndOwner);
void TrayDlg_ShowNotes(HWND hwndOwner);
