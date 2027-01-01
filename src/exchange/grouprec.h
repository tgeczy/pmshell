/*
 * GROUPREC.H
 *   A program group as it is in no particular format: a title, and items
 *   in their order. What reads a group file makes one of these, and what
 *   writes one begins with it. Nothing here touches the disk, and nothing
 *   in it has been looked for: a program may not be there.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

typedef struct GROUPITEM {
    WCHAR *pszLabel;
    WCHAR *pszCommand;      /* the program with its path, if there was one, and what it is told */
    WCHAR *pszFolder;       /* where it starts, or "" */
    WCHAR *pszIconFile;     /* or "" */
    int    iIcon;
    WORD   wKey;            /* as Shortcut_ReadKey has it, or 0 */
    BOOL   fMinimized;
    int    x, y;            /* where its icon was */
    UINT   uRow;            /* for GroupRec_SortByPlace */
} GROUPITEM;

typedef struct GROUPREC {
    WCHAR     *pszTitle;
    GROUPITEM *pItems;
    UINT       cItems;
    UINT       cRoom;
    UINT       cBad;        /* items that are there and cannot be read */
} GROUPREC;

/* Empty, or NULL if there is no memory. */
GROUPREC  *GroupRec_New(void);
void       GroupRec_Free(GROUPREC *pg);

/* One more at the end, with all its texts "". NULL if there is no memory. It is good until the next one is added. */
GROUPITEM *GroupRec_Add(GROUPREC *pg);

/* Puts a copy of the text there, in place of what was. */
BOOL       GroupRec_Set(WCHAR **ppsz, const WCHAR *psz);

/* As one reads them: the rows from the top, and each from the left. Those in the same place stay as they are. */
void       GroupRec_SortByPlace(GROUPREC *pg);
