/*
 * SETTINGS.H
 *   What PMShell remembers between runs. It is kept in a plain text
 *   file, PMSHELL.INI in the user's application data, never in the
 *   registry.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"
#include "workspaces.h"

/* Groups in the workspace and on the Window menu: as many as have a key there, and the most there may be. */
#define MENUGROUPS_DEFAULT  10
#define MENUGROUPS_MAX      999

#define UPDATEHOURS_DEFAULT 24

/* Where Explorer starts, in the order of the list on F3. */
#define EXPLORER_THISPC     0
#define EXPLORER_USERFOLDER 1
#define EXPLORER_FOLDER     2   /* szStartFolder */

/* Where File Manager starts on Windows+E, in the order of the list on F3. Ctrl+E is always the folder of last time. */
#define FILEMAN_DRIVES      0
#define FILEMAN_LAST        1
#define FILEMAN_USERFOLDER  2
#define FILEMAN_FOLDER      3   /* szStartFolder */

/* What the Windows key by itself does, in the order of the list on F3. */
#define WINKEY_NOTHING      0
#define WINKEY_PROGRAMS     1   /* the program group that was open last */
#define WINKEY_FIND         2   /* the Find box */

/* What Alt+Tab shows as the shell, in the order of the list on F3. */
enum {
    ALTTAB_WINDOWS,         /* the list of Windows; from Windows 11 24H2 on there is none, and it is ours */
    ALTTAB_OURS,
    ALTTAB_WITHOUT,         /* ours, and PMShell itself is not in it */
    ALTTAB_COUNT
};

/* How Exit Windows looks, in the order of the list on F3. */
enum { EXITLOOK_LIST, EXITLOOK_BUTTONS, EXITLOOK_COUNT };

/* What Find looks in, in the order of the list on F3. */
enum { FINDIN_ALL, FINDIN_PROGRAMS, FINDIN_COUNT };

enum { NETWORKOPENS_LIST, NETWORKOPENS_CONNECTIONS, NETWORKOPENS_MENU };

enum { VOLUMEOPENS_MIXER, VOLUMEOPENS_SOUND, VOLUMEOPENS_SETTINGS, VOLUMEOPENS_MENU, VOLUMEOPENS_COUNT };

/* How large the pictures of the items are, in the order of the list on F3. */
enum { ICONSIZE_SMALL, ICONSIZE_NORMAL, ICONSIZE_LARGE, ICONSIZE_HUGE, ICONSIZE_COUNT };

/* What is behind the groups, in the order of the list on F3; the patterns are in backdrop.c. */
enum {
    BACKDROP_PLAIN, BACKDROP_DOTS, BACKDROP_WEAVE, BACKDROP_DIAMONDS, BACKDROP_BRICKS, BACKDROP_SQUARES, BACKDROP_STRIPES,
    BACKDROP_WAVES, BACKDROP_CHECKS, BACKDROP_PICTURE, BACKDROP_COUNT
};

/* Which groups are open at the start, in the order of the list on F3. */
enum { STARTGROUPS_LAST, STARTGROUPS_SAVED, STARTGROUPS_MAIN, STARTGROUPS_COUNT };

typedef struct PMSETTINGS {
    BOOL fMinOnRun;         /* minimize PMShell when it starts a program */
    BOOL fSaveOnExit;       /* remember the windows when PMShell closes */
    int  nStartGroups;      /* STARTGROUPS_* */
    int  nWinKey;           /* the Windows key by itself: WINKEY_* */
    int  nNetworkOpens;     /* the network on Windows+B and Windows+X: NETWORKOPENS_* */
    int  nVolumeOpens;      /* the volume on Windows+B: VOLUMEOPENS_* */
    int  nAltTab;           /* ALTTAB_* */
    int  nExitLook;         /* EXITLOOK_* */
    int  nFindIn;           /* FINDIN_* */
    int  nDeskKeys;         /* DESKKEYS_*, see desks.h */
    int  nDesksMost;        /* so many desktops at one time, from 1 to DESKS_MAX */
    BOOL fNoteSound;        /* notifications have a sound, the one Windows is set to */
    BOOL fWorkspaces;       /* there can be more than one, see workspaces.h */
    BOOL fApps;             /* there is a group for the apps of the Microsoft Store */
    BOOL fBackgroundApps;   /* what gives them their windows stays when the last one is closed, see appwatch.h */
    BOOL fOwnWindows;       /* groups stay open side by side; if not, one takes the place of the other */
    BOOL fFoldersInExplorer; /* as the shell: folders open in Explorer, not in File Manager */
    int  nExplorerStart;    /* and where it starts on Windows+E: EXPLORER_* */
    int  nFileManagerStart; /* where File Manager starts on Windows+E: FILEMAN_* */
    WCHAR szStartFolder[MAX_PATH]; /* for whichever of the two starts in a folder of the user's choice */
    int  nNoteMinutes;      /* notifications are cleared after this long; 0 keeps them */
    int  nUpdateHours;      /* how often to look for a new version; 0 never does */
    int  nGroupOrder;       /* GROUPS_*, see grouporder.h */
    int  nMenuGroups;       /* how many the workspace and the Window menu show */
    int  nIconSize;         /* ICONSIZE_* */
    int  nBackdrop;         /* BACKDROP_* */
    COLORREF crBackdrop;    /* its colour, CLR_DEFAULT for PMShell's own */
    WCHAR szBackPicture[MAX_PATH]; /* for BACKDROP_PICTURE */
    BOOL fAdmin;            /* always run as administrator, see adminstart.h */
    BOOL fHavePlacement;    /* wpFrame holds a remembered place */
    WINDOWPLACEMENT wpFrame;
} PMSETTINGS;

extern PMSETTINGS g_settings;

/*
 * Keeps the settings in a file of the caller's choosing instead of the
 * user's own. The tests use this. Call it before Settings_Load.
 */
void Settings_SetFile(const WCHAR *pszFile);

void Settings_Load(void);

/* These two return FALSE if the file could not be written. */
BOOL Settings_SaveOptions(void);
BOOL Settings_SaveFramePlacement(HWND hwndFrame);

/*
 * PMShell has turned a setting of Explorer's on, and has not put it back
 * yet; see shellplace.h. In the file, for the case that it is ended by
 * force: the next PMShell would take it for the user's own.
 */
BOOL Settings_GetSeparateIsOurs(void);
void Settings_SetSeparateIsOurs(BOOL fOurs);

/* When a new version was last looked for, in hours; see update.c. */
int  Settings_GetLastLook(void);
void Settings_SetLastLook(int nHour);

/* The folder that PMShell has put in PATH, or ""; see pathvar.h. */
void Settings_GetPathFolder(WCHAR *pszFolder, UINT cchFolder);
void Settings_SetPathFolder(const WCHAR *pszFolder);

/* The digest of the zip this version was installed from, or "" if it did not come by an update. */
void Settings_GetInstalled(const WCHAR *pszVersion, WCHAR *pszDigest, UINT cchDigest);
void Settings_SetInstalled(const WCHAR *pszVersion, const WCHAR *pszDigest);

/*
 * This version has stood its test after the update. The files from before
 * are gone by then, but not where only an administrator could remove them.
 */
BOOL Settings_GetStands(const WCHAR *pszVersion);
void Settings_SetStands(const WCHAR *pszVersion);

const WCHAR *Settings_GetFile(void);

/* Tells the user so, with the name of the file. What was chosen holds until PMShell closes. */
void Settings_TellNotSaved(HWND hwndOwner);

/* The item on Windows+1 (1) to Windows+0 (10), or "" ; NULL takes it away. */
void Settings_GetNumberKey(UINT nKey, WCHAR *pszPath, UINT cchPath);
void Settings_SetNumberKey(UINT nKey, const WCHAR *pszPath);

/* How a group window was left: one of GS_*. */
int  Settings_GetGroupState(const WCHAR *pszRel);

/* How often the user has opened a group. */
UINT Settings_GetVisits(const WCHAR *pszRel);
void Settings_SetVisits(const WCHAR *pszRel, UINT cVisits);

/* The place of a group in the user's own order, or 0; and those of all groups at once, from 1. */
UINT Settings_GetPlace(const WCHAR *pszRel);
void Settings_SavePlaces(PMGROUP *const *ppGroups, UINT cGroups);

/* The order of the items in a group, ITEMS_* of itemorder.h. */
int  Settings_GetItemOrder(const WCHAR *pszRel);
void Settings_SetItemOrder(const WCHAR *pszRel, int nOrder);

/* The user's own order: "1=Calculator.lnk" and so on, each ending in a zero. Free it with Mem_Free; NULL if there is no memory. */
WCHAR *Settings_ReadItemPlaces(const WCHAR *pszRel);
void Settings_SaveItemPlaces(const WCHAR *pszRel, const PMITEM *pItems, UINT cItems);

/* How often the user has opened an item. It goes by the name of its file, in whatever group that is. */
UINT Settings_GetOpened(const WCHAR *pszPath);
void Settings_SetOpened(const WCHAR *pszPath, UINT c);

/*
 * The workspaces, see workspaces.h. What is asked about the state, the
 * place and the window of a group is about the one that is used.
 */
/* The picture the user has chosen for a group, as groupicon.c has it; "" or NULL is PMShell's own choice. */
/* The folder with pmshell.ini; pszOut has MAX_PATH. FALSE if there is none, and nothing can be kept. */
BOOL Settings_GetFolder(WCHAR *pszOut);

void Settings_GetGroupIcon(const WCHAR *pszRel, WCHAR *pszOut, UINT cchOut);
BOOL Settings_SetGroupIcon(const WCHAR *pszRel, const WCHAR *pszIcon);

/* The colour the user has chosen for a group; CLR_DEFAULT for none. */
COLORREF Settings_GetGroupColor(const WCHAR *pszRel);
void Settings_SetGroupColor(const WCHAR *pszRel, COLORREF cr);

/* Which workspace is in which place, as a line of numbers; "" if they stand as they were made. */
void Settings_GetWorkspaceOrder(WCHAR *pszOut, UINT cchOut);
void Settings_SetWorkspaceOrder(const WCHAR *pszOrder);

UINT Settings_GetWorkspace(void);
void Settings_SetWorkspace(UINT n);
void Settings_UseWorkspace(UINT n);
void Settings_GetWorkspaceName(UINT n, WCHAR *pszOut, UINT cchOut);

/* NULL takes it away, with all it has. */
void Settings_SetWorkspaceName(UINT n, const WCHAR *pszName);

/* A group is in a workspace when its state is written down there. */
BOOL Settings_IsInWorkspace(const WCHAR *pszRel);
void Settings_LeaveWorkspace(const WCHAR *pszRel);

/* The group the user was in last. FALSE if that is not known. */
BOOL Settings_GetActiveGroup(WCHAR *pszRel, UINT cchRel);
void Settings_SetActiveGroup(const WCHAR *pszRel);

/*
 * What Save Settings Now keeps of the workspace that is used: which groups are open, and the current one.
 * It stands apart, because going to another workspace writes the states as well. Return is for the start.
 */
void Settings_KeepGroupStates(void);
void Settings_ReturnGroupStates(void);

/* The visits, the places and the order go with the group; or with the group they go. */
void Settings_RenameGroup(const WCHAR *pszRel, const WCHAR *pszNewRel);
void Settings_ForgetGroup(const WCHAR *pszRel);

/* Forgets every group's state, to write them afresh. */
void Settings_ClearGroupStates(void);
void Settings_SetGroupState(const WCHAR *pszRel, int nState);

/* Where the windows of the groups are, of those that have been open. */
void Settings_SaveWindows(PMGROUP *const *ppGroups, UINT cGroups);
BOOL Settings_GetWindow(const WCHAR *pszRel, RECT *prc);
