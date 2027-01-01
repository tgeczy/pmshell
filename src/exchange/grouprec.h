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
    BYTE  *pbPicture;       /* NULL, or OLDICON_CB bytes of oldicon.h; only for writing */
    WCHAR *pszCopy;         /* NULL, or a shortcut or web address that is copied as it is, with all that is not said here */
    int    iIcon;
    WORD   wKey;            /* as Shortcut_ReadKey has it, or 0 */
    WORD   wKeyWished;      /* the one it had, also if it does not get it */
    BOOL   fMinimized;
    int    x, y;            /* where its icon was */
    UINT   uRow;            /* for GroupRec_SortByPlace */
    BOOL   fKeyTaken;       /* another item has the one it had, and wKey is 0 now */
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

/*
 * The program of a command line, without its quotes. Returns what comes
 * behind it, with the space. It goes by the text alone: a path with spaces
 * and no quotes ends where ".exe" or the like does.
 */
const WCHAR *GroupRec_SplitCommand(const WCHAR *pszCommand, WCHAR *pszProgram, UINT cchProgram);

/* The other way round, with quotes if there is a space in the program. pszRest is what the function above returns. */
BOOL       GroupRec_SetCommand(GROUPITEM *pi, const WCHAR *pszProgram, const WCHAR *pszRest);

/* The same program, told the same; one of them may have it in quotes. FALSE also if there is no memory. */
BOOL       GroupRec_IsSameCommand(const WCHAR *pszCommand, const WCHAR *pszOther);

/* The one that was added last goes again. */
void       GroupRec_DropLast(GROUPREC *pg);

/* As one reads them: the rows from the top, and each from the left. Those in the same place stay as they are. */
void       GroupRec_SortByPlace(GROUPREC *pg);
