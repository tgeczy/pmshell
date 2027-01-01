/*
 * SETLIST.H
 *   The settings of Windows as a list that can be searched: for each one
 *   its name, more words it is to be found by, and how it is opened.
 *
 *   A list is filled by one thread and then handed on as a whole. What
 *   goes into it comes from files and from the shell: each text has a
 *   length it may not pass, and so has the whole list.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* The longest name; with a few words more it still fits where a path does. */
#define SETTING_NAME    200

/* Of more words than this nobody types the last. */
#define SETTING_WORDS   2000

typedef struct SETTING {
    const WCHAR *pszName;
    const WCHAR *pszFind;       /* all in small letters: the name, a line end, and the other words */
    const WCHAR *pszPath;       /* "ms-settings:display", or the name the shell has for a classic one */
    const void  *pidl;          /* a classic one: where it is in the shell, whole. NULL for a modern one */
} SETTING;

typedef struct SETLIST {
    SETTING **pps;              /* in order of name */
    UINT      c;
    UINT      cAlloc;
    SIZE_T    cb;               /* all of them together */
} SETLIST;

/* FALSE if it was not taken: one of this name is there already, something is too long, or the list is full. */
BOOL SetList_Add(SETLIST *psl, const WCHAR *pszName, const WCHAR *pszWords, const WCHAR *pszPath,
    const void *pidl, UINT cbPidl);

/* TRUE if one of this name is there. */
BOOL SetList_Has(const SETLIST *psl, const WCHAR *pszName);

/* NULL if there is none; a list that is NULL has none. */
const SETTING *SetList_FindByPath(const SETLIST *psl, const WCHAR *pszPath);

/* With all that is in it. */
void SetList_Free(SETLIST *psl);

/* How well a setting fits what was typed, which is in small letters. The best is 0. */
#define SETRANKS        4
#define SETRANK_NONE    (-1)
int SetList_Rank(const SETTING *ps, const WCHAR *pszTyped);
