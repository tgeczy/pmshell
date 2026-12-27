/*
 * RUNDLG.H
 *   The Run dialog of Windows.
 *
 *   Before it opens what was typed it tells the window it belongs to, and
 *   that may open it instead. PMShell does so for what an app of the
 *   Microsoft Store opens, see appfiles.h.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Shows it and returns when it is closed. hwndOwner may be NULL. Reached through g_sysint only. */
void RunDlg_Show(HWND hwndOwner);

/*
 * For WM_NOTIFY of a window that owns the dialog. TRUE if PMShell has
 * opened what was typed; *plResult is then what the window answers.
 */
BOOL RunDlg_OnNotify(LPARAM lParam, LRESULT *plResult);
