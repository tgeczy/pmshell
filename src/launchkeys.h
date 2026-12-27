/*
 * LAUNCHKEYS.H
 *   The keys of some keyboards that start a program: the browser, mail,
 *   the music player, "My Computer" and the calculator.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* uCommand is APPCOMMAND_*. FALSE if it is none of these. */
BOOL LaunchKeys_On(UINT uCommand);

/* The program that opens this kind of thing for the user: a protocol such as "http", or an ending such as ".mp3". */
BOOL LaunchKeys_FindProgram(const WCHAR *pszKind, WCHAR *pszOut, UINT cchOut);
