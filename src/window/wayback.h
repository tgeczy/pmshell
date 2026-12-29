/*
 * WAYBACK.H
 *   The window of another program from which a key brought the user to
 *   PMShell, so that the same key can take them back.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Before PMShell comes to the front by a key. From PMShell itself it changes nothing. */
void WayBack_Note(void);

/* The user has gone on to another program: there is nothing to go back to. */
void WayBack_Forget(void);

/* Goes back, once. FALSE if there is no such window, or it is no longer to be seen. */
BOOL WayBack_Go(void);
