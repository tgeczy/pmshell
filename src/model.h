/*
 * MODEL.H
 *   The groups and their items, as plain data. Nothing here knows about
 *   windows or about where the groups come from.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* How a group window is shown. */
#define GS_MINIMIZED    0
#define GS_NORMAL       1
#define GS_MAXIMIZED    2

/* What an item is. All but the first stand only among the results of a search, see results.h. */
#define ITEM_PROGRAM    0
#define ITEM_SETTING    1   /* of Windows; only to be opened, see setfind.h */
#define ITEM_LINE       2   /* says what kind comes below it */

struct PMGROUP;

/* One program item: a shortcut file. */
typedef struct PMITEM {
    WCHAR  *pszName;        /* the name the user reads */
    WCHAR  *pszPath;        /* full path of the shortcut file */
    BOOL    fPlace;         /* no file, or not one of the desktop: only to be opened; see places.h */
    int     nKind;          /* ITEM_* */
    struct PMGROUP *pgHome; /* in a list of search results: the group the item lives in */
    UINT    nSort;          /* while they are put in order, see itemorder.c */
} PMITEM;

/* One program group: a folder of the Start Menu. */
typedef struct PMGROUP {
    WCHAR  *pszName;        /* the name the user reads */
    WCHAR  *pszRel;         /* folder path below Programs; "" is Programs itself */
    PMITEM *pItems;
    UINT    cItems;
    UINT    cItemsAlloc;
    int     nState;         /* GS_* the window starts in */
    UINT    nPlace;         /* in the user's own order, from 1; 0 if it has none yet */
    UINT    cVisits;        /* times the user has opened it, see grouporder.h */
    HWND    hwnd;           /* the group window, once it exists */
    HWND    hwndList;       /* its list of items */
    HICON   hIcon;          /* its picture, while it has a window; see groupicon.h */
    HICON   hIconLarge;     /* the same in the size of a program, once it is shown so */
    BOOL    fPopulated;     /* the list holds the items */
    BOOL    fSaysEmpty;     /* the list is described as empty */
    COLORREF crOwn;         /* the colour behind the items, CLR_DEFAULT for that of Windows; see groupcolor.h */
    HIMAGELIST himlOwn;     /* the pictures of the items, if no list of Windows' own has them; see itemicons.h */
    int     cxIcons;        /* and the size they have in the list now */
    BOOL    fHasPlace;      /* rcPlace holds where the window is when it is open */
    RECT    rcPlace;
    int     iChosen;        /* the item to be on when the list is filled */
    BOOL    fPassing;       /* open only while the user passes through, see Workspace_Step */
    BOOL    fResults;       /* this is the list of search results, not a folder */
    BOOL    fDesktop;       /* this is the Desktop, not a folder of the Start Menu; see desktop.h */
    BOOL    fApps;          /* this is the Windows Apps group, not a folder; see apps.h */
} PMGROUP;

/* All groups. The pointers stay valid until Model_Free. */
typedef struct PMMODEL {
    PMGROUP **ppGroups;
    UINT      cGroups;
    UINT      cGroupsAlloc;
} PMMODEL;

/* The groups the program shows, and those the workspace leaves out, see workspaces.h. */
extern PMMODEL g_model;
extern PMMODEL g_away;

/* Both together, those that are shown first. */
UINT     Model_CountAll(void);
PMGROUP *Model_GetAny(UINT i);
PMGROUP *Model_FindAny(const WCHAR *pszRel);

/* The groups of g_model that do not pass go to g_away, which is empty before. */
void     Model_PutAway(BOOL (*pfnStays)(const PMGROUP *pg));

PMGROUP *Model_AddGroup(PMMODEL *pm, const WCHAR *pszRel, const WCHAR *pszName);
PMGROUP *Model_FindGroup(const PMMODEL *pm, const WCHAR *pszRel);
BOOL     Model_SetGroupFolder(PMGROUP *pg, const WCHAR *pszNewRel);
int      Model_IndexOfGroup(const PMMODEL *pm, const PMGROUP *pg);
void     Model_SortGroups(PMMODEL *pm);
void     Model_Free(PMMODEL *pm);

BOOL     Model_AddItem(PMGROUP *pg, const WCHAR *pszName, const WCHAR *pszPath);
int      Model_FindItemByPath(const PMGROUP *pg, const WCHAR *pszPath);
void     Model_ClearItems(PMGROUP *pg);

/* The same names and paths in the same order? */
BOOL     Model_HasSameItems(const PMGROUP *pgA, const PMGROUP *pgB);
void     Model_SwapItems(PMGROUP *pgA, PMGROUP *pgB);

/* Puts the items from iFirst to the end in order of name. */
void     Model_SortItems(PMGROUP *pg, UINT iFirst);
