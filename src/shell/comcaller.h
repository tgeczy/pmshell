/*
 * COMCALLER.H
 *   Which program is calling, when another one uses an object of ours.
 *   Windows says so to a message filter, before the call itself.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Begins and ends; on the thread that has the objects. */
void ComCaller_Watch(BOOL fWatch);

/* TRUE if the call that is being answered is Explorer's. */
BOOL ComCaller_IsExplorer(void);
