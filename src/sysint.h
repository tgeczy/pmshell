/*
 * SYSINT.H
 *   Where PMShell reaches outside itself: message boxes, starting a
 *   program, file operations done by the shell, and the dialogs it
 *   borrows from the system. Every such call goes through one table of
 *   functions, so that the tests can put their own in its place and
 *   press Enter on an item without starting it, or delete one without a
 *   box that waits for an answer nobody gives.
 *
 * Copyright (c) 2024 Vortesys, Brady McDermott
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "rights.h"

/* The file operations PMShell asks of the shell. Delete is to the Recycle Bin, destroy is for good. */
enum { FILEOP_MOVE, FILEOP_COPY, FILEOP_DELETE, FILEOP_DESTROY, FILEOP_RENAME };

/*
 * The ways to leave Windows. A dialog ends with one of these, so none of
 * them is 0, which is what a dialog that could not be shown returns.
 */
enum {
    EXITWIN_NOTHING = 1,
    EXITWIN_SHUTDOWN,
    EXITWIN_RESTART,
    EXITWIN_SIGNOUT,
    EXITWIN_LOCK,
    EXITWIN_SLEEP,
    EXITWIN_HIBERNATE,
    EXITWIN_UPDATEOFF,      /* installs the updates that wait, and shuts down */
    EXITWIN_UPDATERESTART
};

struct APPID;
struct PMGROUP;
struct VOLUME;

struct WIFINET;

/* Wireless networks; wifi.h says what each does. */
typedef struct WIFICALLS {
    BOOL (*IsThere)(void);
    BOOL (*Begin)(HWND hwndTold);
    void (*End)(void);
    void (*Look)(void);
    struct WIFINET *(*List)(UINT *pcNets, BOOL *pfDenied);
    BOOL (*Join)(const struct WIFINET *pn, const WCHAR *pszPassword);
    void (*DropNew)(void);
    BOOL (*Leave)(void);
    BOOL (*Forget)(const struct WIFINET *pn);
} WIFICALLS;

struct TOAST;
struct TOASTACTION;
struct SETLIST;

/* How a program is started; these go together. */
#define LAUNCH_NORMAL       0
#define LAUNCH_ADMIN        1
#define LAUNCH_MINIMIZED    2

typedef struct SYSINT {
    /* A message box; returns the button, IDOK and so on. */
    int  (*ShowMessage)(HWND hwndOwner, const WCHAR *pszText, const WCHAR *pszTitle, UINT uFlags);

    /* Starts a shortcut or program. On failure the shell has told the user why. */
    BOOL (*Launch)(HWND hwndOwner, const WCHAR *pszPath, UINT fHow);

    /* The same, but on failure it says nothing. The user saying no to Windows is not a failure. */
    BOOL (*TryLaunch)(HWND hwndOwner, const WCHAR *pszPath, BOOL fAsAdministrator);

    /*
     * Moves or copies one file into a folder, deletes a file or folder to
     * the Recycle Bin, or gives one another name. pszTo is the folder, or
     * the whole new path for another name; a delete does not use it.
     */
    BOOL (*FileOperation)(HWND hwndOwner, int nOperation, const WCHAR *pszFile, const WCHAR *pszTo);

    /* The shell's property sheet of a file. */
    void (*ShowProperties)(HWND hwndOwner, const WCHAR *pszPath);

    /* The system's own Run dialog. */
    void (*ShowRunDialog)(HWND hwndOwner);

    /* TRUE if PMShell stands in for Explorer in this session, now. */
    BOOL (*IsShell)(void);

    /* TRUE if this computer can leave Windows in this way: one of EXITWIN_*. */
    BOOL (*CanLeaveWindows)(int nHow);

    /*
     * Leaves Windows, at once. Programs may still ask the user to save.
     * No test may ever reach the real one.
     */
    BOOL (*LeaveWindows)(int nHow);

    /* The registry's part in signing in; logonreg.h says what each does. */
    BOOL (*GetShell)(WCHAR *pszOut, UINT cchOut);
    BOOL (*SetShell)(const WCHAR *pszCommand);
    BOOL (*GetRunCommand)(UINT iCommand, WCHAR *pszOut, UINT cchOut);
    BOOL (*IsStartupItemOn)(BOOL fCommon, const WCHAR *pszFileName);

    /* What is to run once: TRUE if there is anything; and runs it, each after the one before, which takes its time. */
    BOOL (*HasRunOnce)(void);
    void (*RunOnce)(void);

    /* Starts a command line as it stands, without a word if it fails. */
    BOOL (*StartCommand)(const WCHAR *pszCommand);

    /* Tells Windows that the shell is up. */
    void (*ShellIsReady)(void);

    /* TRUE the first time it is asked after a sign-in, whichever PMShell asks. */
    BOOL (*IsFirstTimeInSession)(void);

    /* Notes that this session's startup programs are taken care of; see logonreg.h. */
    void (*ClaimStartup)(void);

    /* Takes a key for the frame in every program, or gives it back. */
    BOOL (*TakeHotKey)(int idHotKey, UINT fModifiers, UINT vkKey, BOOL fTake);

    /* TRUE while the key is held down, whichever program has the keyboard. */
    BOOL (*IsKeyDown)(UINT vkKey);

    /* The Windows key by itself; winkey.h says what each does. */
    BOOL (*WatchWinKey)(BOOL fWatch);
    BOOL (*GetWinKeyHolder)(WCHAR *pszOut, UINT cchOut);

    /* Has the newer notifications sent to the frame; see toast.h. */
    BOOL (*WatchToasts)(BOOL fWatch);

    /* What is in one, and tells its program that it was clicked; see toastact.h. */
    BOOL (*GetToast)(const WCHAR *pszApp, UINT uId, struct TOAST *pt);
    BOOL (*TellToast)(const WCHAR *pszApp, const struct TOASTACTION *pa, const struct TOAST *pt);

    WIFICALLS wifi;

    /* A menu at the control with the keyboard; returns what was chosen, or 0. */
    UINT (*AskMenu)(HMENU hMenu, HWND hwndOwner);

    /* TRUE if this Windows can give apps their windows without Explorer; see apphost.h. */
    BOOL (*HasAppHost)(void);

    /* TRUE if this Windows knows of apps, whoever opens them; and puts them in a group. See apps.h. */
    BOOL (*HasApps)(void);
    void (*ListApps)(struct PMGROUP *pg);

    /* Opens an app, or Settings with APP_SETTINGS. It takes its time, so this does not wait. */
    void (*OpenApp)(const WCHAR *pszApp);

    /* The same for one that another program has opened. Nobody asked PMShell, so it never says that it failed. */
    void (*HelpApp)(const WCHAR *pszApp);

    /* TRUE for a file or an address that such an app opens; see appfiles.h. */
    BOOL (*NeedsAppHost)(const WCHAR *pszWhat);

    /* TRUE if one waits that another program has opened; see appwait.h. */
    BOOL (*FindWaitingApp)(WCHAR *pszApp, UINT cchApp, BOOL *pfLong);

    /* Whether that program runs with nothing on its way, and its end; see apphost.h. */
    BOOL (*IsAppHostIdle)(void);
    void (*EndAppHost)(BOOL fNow);

    /* TRUE if this Windows shows a list of its own on Alt+Tab, also without Explorer. */
    BOOL (*HasSwitcher)(void);

    /* Shows or hides another program's window, and does not wait for it. It is not brought to the front. */
    BOOL (*ShowOther)(HWND hwnd, BOOL fShow);

    /* Minimizes another program's window, and does not wait for it. */
    void (*Minimize)(HWND hwnd);

    /* Brings another program's window to the front, also a minimized one. */
    void (*SwitchTo)(HWND hwnd);

    /* Which program a window is of; see appwindows.h. */
    void (*GetAppOfWindow)(HWND hwnd, struct APPID *pai);

    /* TRUE if the user is in this program, and not in another one that is in front of it. */
    BOOL (*IsInFront)(void);

    /* The window in front, whosever it is. */
    HWND (*GetFront)(void);

    /* Asks a window to close, as a click on its close button does. */
    void (*CloseWindow)(HWND hwnd);

    /*
     * Minimized windows are not to stand at the bottom of the screen as small bars; hwndBar is of the shell that lists
     * them. Without this Windows sends that shell no messages: no volume keys, no new windows, none that blink.
     */
    void (*HideMinimized)(HWND hwndBar);

    /* What programs are started with, PATH and the like, is to follow a change of it. The first call only takes note. */
    void (*UpdateEnvironment)(void);

    /* Tells the frame with WM_DISKCHANGED when something in these folders changes; see diskwatch.h. */
    BOOL (*WatchDisk)(const WCHAR *const *ppszFolders, UINT cFolders, UINT cDeep);

    /* How Windows finds our programs; openreg.h says what each does. */
    BOOL (*SetFolderOpener)(const WCHAR *pszProgram);
    void (*SetArchives)(BOOL fOpen);
    BOOL (*SetRunName)(const WCHAR *pszProgram);

    /* Keeps Explorer from becoming the shell beside PMShell; see shellplace.h. */
    void (*TakeShellPlace)(BOOL fTake);

    /* The list of folder windows on Windows 7 and older, see folderlist.h. */
    void (*KeepFolderList)(BOOL fKeep, BOOL (*pfnShow)(const WCHAR *pszPath));

    /* Tells the frame of the file that is selected in this window of Explorer's, and closes it, see explorerwin.h. */
    void (*ReadExplorer)(HWND hwnd);

    /* The name of a place that another program shares; see foldertalk.h. */
    BOOL (*NameSharedFolder)(const WCHAR *pszShared, WCHAR *pszOut, UINT cchOut);

    /* The sound of Windows starting, if it is the shell's turn; see startsound.h. */
    void (*PlayStartSound)(void);

    /* The sound of an event of Windows, see aliassound.h. */
    void (*PlayEvent)(const WCHAR *pszEvent);

    /* What is on the desktop without being a file there; see places.h. */
    BOOL (*GetPlace)(UINT iPlace, WCHAR *pszName, UINT cchName, WCHAR *pszPath, UINT cchPath);

    /* The keys for volume and media; see mediakeys.h, volume.h and media.h. */
    BOOL (*HearMediaKeys)(BOOL fHear);
    BOOL (*PressVolumeKey)(int nKey, struct VOLUME *pv);
    void (*TellMedia)(int nWhat);

    /* Which screens Windows uses; screens.h says what each does. */
    BOOL (*CanChooseScreens)(void);
    int  (*GetScreens)(void);
    BOOL (*SetScreens)(int nChoice);

    /* The program for a kind of file or address; see launchkeys.h. */
    BOOL (*FindProgram)(const WCHAR *pszKind, WCHAR *pszOut, UINT cchOut);

    /* What the icons of Windows itself say; NETWORK_* of network.h. */
    int  (*GetNetwork)(WCHAR *pszName, UINT cchName);
    BOOL (*GetPower)(SYSTEM_POWER_STATUS *psps);

    /* The drives that can be unplugged; see drives.h. */
    DWORD (*GetRemovableDrives)(void);

    /* The next keyboard language; see language.h. */
    BOOL (*NextLanguage)(WCHAR *pszName, UINT cchName);

    /* The panels to put text in with, and dictation; see inputpanel.h and dictation.h. */
    void (*OpenInputPanel)(int nPanel);
    BOOL (*HasTouch)(void);
    BOOL (*Dictate)(void);
    int  (*GetClipboard)(void);

    /* TRUE if the empty desktop of the apps' host has the keyboard; see apphost.h. */
    BOOL (*IsAppHostInFront)(void);
    BOOL (*IsAppComing)(void);

    /* The window of Settings, if it is open; see tasks.h. */
    HWND (*FindSettings)(void);

    /* The system's dialog for choosing a folder. It begins at the one in pszFolder, and puts the new one there. */
    BOOL (*BrowseForFolder)(HWND hwndOwner, const WCHAR *pszWords, WCHAR *pszFolder);

    /* A file from the web, see web.h; and the start of a new version, see handover.h. */
    DWORD (*GetFromWeb)(const WCHAR *pszUrl, DWORD cbMax, BYTE **ppb, DWORD *pcb, volatile LONG *pcbDone);
    BOOL (*StartNewVersion)(const WCHAR *pszCommand, BOOL fChosen);

    /* What takes the rights of an administrator; see rights.h, allusers.h and adminstart.h. */
    RIGHTS (*GetRights)(void);
    DWORD (*RunAsAdmin)(const WCHAR *pszArgs);
    BOOL (*GetShellForAll)(WCHAR *pszCommand, UINT cchCommand);
    BOOL (*SetShellForAll)(const WCHAR *pszCommand);
    void (*UpdateAdminStart)(void);

    /* This PMShell ends and another takes its place. */
    void (*Restart)(void);

    /* The window in which Windows lets the user pick an icon out of a file; pszFile has MAX_PATH characters. */
    BOOL (*PickIcon)(HWND hwndOwner, WCHAR *pszFile, int *piIcon);

    /*
     * Lets the user choose old program groups. pszFiles gets one path, or a
     * folder and the names in it, each ending in a zero and another one at
     * the end of all. FALSE if none was chosen.
     */
    BOOL (*PickGroupFiles)(HWND hwndOwner, WCHAR *pszFiles, DWORD cch);

    /* The groups of an old Program Manager in the registry; see groupreg.h. */
    HKEY (*OpenOldGroups)(BOOL fShared);
    BOOL (*DeleteOldGroup)(const WCHAR *pszGroup, const BYTE *pb, UINT cb);

    /* The files that have been copied; see pasteitems.h. */
    WCHAR *(*GetCopiedFiles)(HWND hwnd);

    /* Cascades or tiles the windows of programs; see arrange.h. */
    UINT (*ArrangeWindows)(const HWND *ahwnd, UINT cWindows, int nHow);

    /* Windows' own dialogs for a colour, which begins at *pcr, and for a picture; pszFile has MAX_PATH characters. */
    BOOL (*PickColor)(HWND hwndOwner, COLORREF *pcr);
    BOOL (*PickPicture)(HWND hwndOwner, WCHAR *pszFile);
    /* Adds the settings of Windows to the list, on a thread; see setfind.h. */
    void (*ReadSettings)(struct SETLIST *psl, BOOL fModern);

    /* Opens a setting of the Control Panel: its name for the shell, and its place there. */
    BOOL (*OpenSetting)(HWND hwndOwner, const WCHAR *pszPath, const void *pidl);
} SYSINT;

/* The table in use. It starts out as the real thing. */
extern SYSINT g_sysint;
