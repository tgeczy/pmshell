/*
 * TWINS.H
 *   What the groups hold already, asked before a new item is made: another
 *   item for the same program, or with the same shortcut key.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* The names the user knows them by. */
typedef struct TWIN {
    WCHAR szItem[MAX_PATH];
    WCHAR szGroup[MAX_PATH];
} TWIN;

/* All shortcuts are read once, to ask about many programs. NULL if there is no memory; free it with Twins_Free. */
typedef struct TWINS TWINS;
TWINS *Twins_Read(void);
void Twins_Free(TWINS *pTwins);

/* TRUE if an item starts this program with the same arguments. pTwins may be NULL. */
BOOL Twins_FindProgram(const TWINS *pTwins, const WCHAR *pszProgram, const WCHAR *pszArgs, TWIN *pOut);

/* TRUE if an item has this key, in the form of a shortcut: the key, and HOTKEYF_* in the high byte. */
BOOL Twins_FindKey(WORD wKey, TWIN *pOut);
