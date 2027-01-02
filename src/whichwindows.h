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

/* As Windows writes them: "26H2", or "6.1" where it has no such name, and the build with the number of its update,
   "26300.10248", if it has one. */
void WhichWindows_GetNumbers(WCHAR *pszVersion, UINT cchVersion, WCHAR *pszBuild, UINT cchBuild);

/* "Windows 11 Pro", with a service pack if there is one. */
void WhichWindows_GetName(WCHAR *pszOut, UINT cchOut);

/* What the computer is, whatever kind of program asks: PROCESSOR_ARCHITECTURE_*. */
WORD WhichWindows_GetProcessor(void);
