/*
 * PLACEDLG.H
 *   PMShell is to be there for all accounts, but it is in the user's own
 *   folder: tells them so, and asks where to put it.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* pszFolder is MAX_PATH long. FALSE if the user gave up. */
BOOL PlaceDlg_Ask(HWND hwndOwner, WCHAR *pszFolder);
