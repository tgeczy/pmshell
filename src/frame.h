/*
 * FRAME.H
 *   The main window: the menu, the bar under it and the MDI client that
 *   holds the group windows.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* If PMShell is running already, brings it forward and returns TRUE. */
BOOL Frame_ActivatePrevious(void);

/* Makes the frame, hidden, with its bar and MDI client. */
BOOL Frame_Create(void);

/* Shows the frame where it was left. */
void Frame_Show(void);
