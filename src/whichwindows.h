/*
 * WHICHWINDOWS.H
 *   Which Windows this is, as it is and not as it tells a program.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* The true version, with the number of the build. */
void WhichWindows_GetVersion(OSVERSIONINFOEXW *posvi);

/* "Windows 11 Pro", with a service pack if there is one. */
void WhichWindows_GetName(WCHAR *pszOut, UINT cchOut);

/* What the computer is, whatever kind of program asks: PROCESSOR_ARCHITECTURE_*. */
WORD WhichWindows_GetProcessor(void);
