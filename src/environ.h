/*
 * ENVIRON.H
 *   The variables that programs are started with, PATH and the like. They
 *   are handed on from the shell, so it has to follow when an installation
 *   or the user changes them.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Reads what they are for this user now. The first call only takes note of it. */
void Environ_Update(void);

/* Carries over to this program what differs between two blocks of variables, and nothing else. */
void Environ_Apply(const WCHAR *pszzBefore, const WCHAR *pszzNow);
