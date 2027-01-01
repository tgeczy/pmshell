/*
 * FIXTURE.H
 *   What the tests stand on.
 *
 *   A Start Menu of their own, made in the folder of the run, so that no
 *   test reads or changes a real one:
 *
 *       user\                        common\
 *         Calculator.lnk               Common Pad.lnk
 *         Notepad.lnk                  Accessories\
 *         Paint.lnk                      Wordpad.lnk
 *         Accessories\                 Shared\
 *           Character Map.lnk            Shared Notes.lnk
 *           Notes Helper.lnk
 *           Snipping Tool.lnk
 *           desktop.ini  (hidden)
 *         Empty\
 *         Games\
 *           Minesweeper.lnk
 *           Solitaire.lnk
 *         Tools\
 *           Deep\
 *             Probe.lnk
 *
 *   which PMShell shows as six groups: Main (Calculator, Common Pad,
 *   Notepad, Paint), Accessories (Character Map, Notes Helper, Snipping
 *   Tool, Wordpad), Empty, Games, Shared and "Tools, Deep".
 *
 *   PMShell itself, running on a desktop nobody sees, and a keyboard:
 *   Key and Type put key presses through App_ProcessMessage, the same
 *   path a real key takes. Nothing is sent to the real keyboard.
 *
 *   And stand-ins for what reaches outside PMShell: starting a program,
 *   the shell's file operations, message boxes. They note what was asked
 *   and do the harmless part of it.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "pmshell.h"
#include "model.h"

/* ---- Setting up ---- */

/*
 * Makes the hidden desktop, the stand-ins and the folder the tests work
 * in. No folder is fixed in the code: pszWorkDir is where the caller
 * wants the tests to work, or NULL for the temp folder of the system.
 * The tests make one folder of their own inside it, named after this
 * run, and that folder is the only thing they ever write to or remove.
 */
BOOL Fixture_Begin(const WCHAR *pszWorkDir);

/* Starts PMShell on the hidden desktop. */
BOOL Fixture_StartApp(void);

/* Why one of the two above returned FALSE. */
const char *Fixture_WhyNot(void);

/* Closes PMShell and removes the folder of this run, unless it is to be kept. */
void Fixture_End(BOOL fKeepFolder);

/* The folder of this run. */
const WCHAR *Fixture_Folder(void);

/* Makes the Start Menu of the tests afresh on disk. */
void Fixture_BuildStartMenu(void);

/*
 * Before each test of the running program: a fresh Start Menu, read
 * again; Main open and current with the keyboard on its first item;
 * every other group minimized; the search box empty; nothing noted.
 */
void Fixture_Reset(void);

/* A path in the folder of this run, for example Fixture_Path(L"user\\Games"). */
const WCHAR *Fixture_Path(const WCHAR *pszRelative);

/* Makes an empty file; TRUE if a file is there afterwards. */
BOOL Fixture_MakeFile(const WCHAR *pszRelative);

/* TRUE if the file or folder exists. */
BOOL Fixture_Exists(const WCHAR *pszRelative);

/* ---- The keyboard ---- */

#define WITH_CTRL   1
#define WITH_SHIFT  2
#define WITH_ALT    4

/* Presses and releases one key, with the modifiers held. */
void Key(UINT vkKey, UINT fModifiers);

/* Types text into whatever has the keyboard. */
void Type(const WCHAR *pszText);

/* Lets PMShell work through every message that is waiting. */
void Pump(void);

/* ---- Looking ---- */

/*
 * Where the keyboard is, in words: "list of Main", "workspace" (the MDI
 * client, when the current group is minimized), "find box",
 * "groups button", "actions", or "elsewhere".
 */
const WCHAR *Focus(void);

/* The group with this name as the user reads it, or NULL. */
PMGROUP *Group(const WCHAR *pszName);

/* The window of the search results as a group, or NULL if it is not shown. */
PMGROUP *Results(void);

/* The name of the current group, or "" if there is none. */
const WCHAR *ActiveGroup(void);

/* The text of the selected item in the current group's list, or "". */
const WCHAR *SelectedItem(void);

/* The number of items in a group's list, or -1 if the list is not made yet. */
int ListCount(const PMGROUP *pg);

/* The text of item iItem in a group's list. */
const WCHAR *ListItem(const PMGROUP *pg, int iItem);

/* The text in the search box, and on the status line beside it. */
const WCHAR *FindBoxText(void);
const WCHAR *FindBoxStatus(void);

/* The name a screen reader is given for a window, through MSAA. */
const WCHAR *AccessibleName(HWND hwnd);
const WCHAR *AccessibleDescription(HWND hwnd);

/* The row of minimized groups: its list, and the line of a group there, or -1. */
HWND GroupIcons(void);
int GroupIcon(const WCHAR *pszGroup);

/* The name of what is at this place in the window: what a finger on the screen, or a mouse, has read out. */
const WCHAR *AccessibleNameAt(HWND hwnd, int x, int y);

/* Does what a double tap does there with a screen reader; lChild counts from 1. */
BOOL AccessibleAct(HWND hwnd, LONG lChild);

/* The current group becomes an icon and stays current though others are open, as after a click on an icon. */
void StayOnIcon(void);

/* The number of children it is told a window has. */
int  AccessibleChildCount(HWND hwnd);

/* ---- Dialogs ---- */

/*
 * A dialog stops the program until it is closed, so a test says first
 * what is to be done in it: the function is called once the next dialog
 * is open, and must close it, with Dialog_Press(hwndDlg, IDOK) or
 * IDCANCEL.
 */
void OnNextDialog(void (*pfnInDialog)(HWND hwndDlg));

/* TRUE if the dialog announced with OnNextDialog came up and was handled. */
BOOL DialogCameUp(void);

void Dialog_Press(HWND hwndDlg, int idButton);

/* A key for a control of the dialog. What it brings up comes after the function in the dialog has returned. */
void Dialog_Key(HWND hwndDlg, int idControl, UINT vkKey, UINT fModifiers);
void Dialog_SetText(HWND hwndDlg, int idControl, const WCHAR *pszText);

/* Selects the list entry with exactly this text; FALSE if there is none. */
BOOL Dialog_SelectEntry(HWND hwndDlg, int idList, const WCHAR *pszEntry);

/* The text of the selected list entry, and the number of entries. */
const WCHAR *Dialog_SelectedEntry(HWND hwndDlg, int idList);
int  Dialog_EntryCount(HWND hwndDlg, int idList);

/* By the number of the entry, from 0. */
const WCHAR *Dialog_GetEntry(HWND hwndDlg, int idList, int iEntry);
int  Dialog_GetChosen(HWND hwndDlg, int idList);
void Dialog_Choose(HWND hwndDlg, int idList, int iEntry);

/* As an arrow key on the row of tabs does. */
void Dialog_ChooseTab(HWND hwndDlg, int idTabs, int iTab);
BOOL Dialog_HasEntry(HWND hwndDlg, int idList, const WCHAR *pszEntry);

/* ---- What PMShell asked of the outside ---- */

typedef struct OUTSIDE {
    int   cMessages;                /* message boxes shown */
    WCHAR szMessage[1024];          /* the text of the last one */
    int   nAnswer;                  /* what the next box answers; IDOK to begin with */

    int   cLaunches;                /* programs started */
    WCHAR szLaunched[MAX_PATH];     /* the last one */
    BOOL  fAsAdministrator;
    BOOL  fMinimized;
    const WCHAR *pszCopied;         /* the files that have been copied, each ending in a zero, or NULL */
    const WCHAR *pszIconPicked;     /* the icon the user picks, or NULL if they give up */
    const WCHAR *pszGroupsPicked;   /* the file of old groups the user chooses; NULL for none */
    const WCHAR *pszOldGroups;      /* a key of the test in HKEY_CURRENT_USER, in place of the groups of Windows NT */
    int     cOldGroupsDeleted;      /* groups that would be gone from the registry now */
    WCHAR   szOldGroup[MAX_PATH];   /* the last of them */
    int   iIconPicked;
    COLORREF crPicked;              /* the colour the user picks in Windows' dialog, or CLR_DEFAULT if they give up */
    const WCHAR *pszPicturePicked;  /* and the picture, or NULL */
    int   cArranged;                /* windows cascaded or tiled, the first of them, and ARRANGE_* */
    HWND  hwndArranged;
    int   nArranged;
    BOOL  fTryFails;                /* one that is only tried does not start */

    void  (*pfnOnMessage)(void);    /* while the next message box is open; then it is answered */
    int   cFileOperations;          /* moves, copies, deletes and new names */
    BOOL  fFileOperationFails;      /* Windows does not allow it */
    int   nOperation;               /* the last one: FILEOP_* */
    WCHAR szFile[MAX_PATH];
    WCHAR szToFolder[MAX_PATH];

    DWORD dwWebError;               /* what the web answers: this, or for the zip these bytes and else the list */
    const char *pszWebList;
    const BYTE *pbWebZip;
    DWORD cbWebZip;
    int   cWebAsked;
    HANDLE hWebGate;                /* only half of the zip comes before this is set */
    WCHAR szWebAsked[256];
    BOOL  fNewFails;                /* the new version ends before its window comes */
    int   cNewStarted;
    BOOL  fChosenMeanwhile;         /* and the registry says so while it starts */
    BOOL  fNewChosen;               /* it is told that PMShell is the shell of the next sign-in */

    int   nRightsLess;              /* RIGHTS_FULL less this: 1 if Windows would ask first, 2 for a plain account */
    BOOL  fAdminRefused;            /* the user says no to that */
    int   cAsAdmin;                 /* things done by one with the rights */
    WCHAR szAsAdmin[MAX_PATH + 32]; /* the last one */
    void (*pfnAsAdmin)(void);       /* what it does */
    WCHAR szShellForAll[MAX_PATH + 16];
    int   cRestarts;                /* times PMShell would have started again */
    int   cAdminStarts;             /* times the setting to start so was carried out */

    int   cProperties;              /* property sheets shown */
    WCHAR szProperties[MAX_PATH];

    int   cRunDialogs;

    BOOL  fIsShell;                 /* PMShell stands in for Explorer */
    int   cExits;                   /* times Windows would have been left */
    int   nExit;                    /* the last way: EXITWIN_* */
    BOOL  fExitFails;               /* the next one is refused */
    BOOL  fUpdatesWait;             /* Windows has updates that the next shut down installs */
    BOOL  fNoLock;                  /* somebody has switched locking off */
    BOOL  fNoSleep;                 /* a computer that can neither sleep nor hibernate */

    WCHAR szShell[MAX_PATH + 16];   /* the user's own shell, "" for Explorer */
    BOOL  fShellStays;              /* the one there is may not be taken away */
    BOOL  fShellRefused;            /* no shell of one's own may be set */
    const WCHAR *apszRun[4];        /* the Run keys; an empty one is switched off */
    WCHAR szSwitchedOff[MAX_PATH];  /* an item of a Startup folder that is */
    int   cStarted;                 /* command lines started */
    WCHAR szStarted[2 * MAX_PATH];  /* the last one */
    BOOL  fStartFails;              /* it could not be started */
    int   cClaims;                  /* times the startup programs were marked as started */
    int   cStartedAtClaim;          /* command lines started before the last mark */
    BOOL  fNotFirstTime;            /* the startup programs have been started before */

    UINT  fModifiersTaken[256];      /* the keys held in every program, by HOTKEY_*; 0 is not held */
    int   idKeyHeld;                /* another program has this one, by HOTKEY_* */
    BOOL  fAltDown;
    BOOL  fWinKeyWatched;           /* the Windows key by itself is watched for */
    const WCHAR *pszWinKeyHolder;   /* the program that has it, or NULL */
    BOOL  fToastsWatched;           /* the newer notifications are asked for */
    const char *pszToast;           /* what Windows has for one, in XML, or NULL */
    int   cTold;                    /* times a program was told of a click on one */
    WCHAR szTold[128];              /* the last time: what it was, */
    WCHAR szTyped[64];              /* what was typed, */
    WCHAR szChosen[64];             /* and what was chosen */
    BOOL  fCannotTell;              /* the program has no class for that */
    BOOL  fHasWifi;                 /* a computer with a wireless card */
    struct WIFINET *pNets;          /* the networks in reach, */
    UINT  cNets;                    /* and how many */
    BOOL  fWifiDenied;              /* Windows does not show them */
    int   cJoins;                   /* times one was to be joined, */
    WCHAR szJoined[64];             /* the last one, */
    WCHAR szPassword[70];           /* with this password, or "" */
    int   cDropped;                 /* times a new one was forgotten because it refused */
    int   cLeft;
    WCHAR szForgotten[64];
    int   cMenuItems;               /* in the last menu PMShell asked with */
    int   iMenuChoice;              /* the line to choose there, from 1; 0 is Escape */
    BOOL  fHasAppHost;              /* a Windows that can run apps without Explorer */
    BOOL  fHasApps;                 /* a Windows that knows of apps */
    WCHAR szApp[MAX_PATH];          /* the last app opened, or what an app opens */
    const WCHAR *pszForApp;         /* the end of the names that an app opens, or NULL */
    const WCHAR *pszWaitingApp;     /* one that another program has opened, or NULL */
    BOOL  fWaitsLong;               /* and it is still waiting */
    int   cAppsHelped;              /* those of them that got a window */
    BOOL  fAppHostIdle;             /* Microsoft's host of the apps runs, and nothing is on its way */
    int   cHostEnds;                /* times it was ended */
    int   cStartedAtHostEnd;        /* command lines started before the last end */
    BOOL  fHasSwitcher;             /* a Windows with an Alt+Tab list of its own */
    int   cSwitches;                /* windows brought to the front */
    BOOL  fBehind;                  /* another program is in front of PMShell */
    HWND  hwndFront;                /* the window in front */
    HWND  hwndSwitchedTo;           /* the last one */
    HWND  hwndMinimized;            /* the last one PMShell has minimized */
    WCHAR szFolderOpener[MAX_PATH]; /* what opens folders, "" for Explorer */
    BOOL  fArchives;                /* .zip and the like have our command */
    WCHAR szSharedName[MAX_PATH];   /* what the shared place of another program is called */
    BOOL  fPlaces;                  /* the desktop has the places of Windows */
    int   cStartSounds;
    int   cStartSoundsAtReady;      /* when PMShell said that it is there */
    BOOL  fHasPlace;                /* PMShell holds the shell's place */
    BOOL (*pfnShowInFolder)(const WCHAR *pszPath); /* what PMShell does for "Show in folder" while it keeps the list */
    int   cEventSounds;             /* sounds that belong to an event of Windows, */
    WCHAR szEventSound[64];         /* and the last event */
    HWND  hwndSlow;                 /* its program does not get to hide or show it */
    HWND  hwndCannotHide;           /* a window of a program with more rights */
    int   cExplorersRead;           /* windows of Explorer's that were looked into for a selected file */
    int   cStartedAtPlace;          /* and what had been started when it took or gave it */
    WCHAR szRunName[MAX_PATH];      /* what "pmshell" starts, "" for nothing */

    BOOL  fMediaKeysHeard;          /* Windows tells PMShell of the volume and media keys */
    BOOL  fNoSound;                 /* there is no sound device */
    UINT  uVolume;
    BOOL  fMuted;
    int   cVolumeKeys;

    BOOL  fNoScreens;               /* a Windows that cannot be asked which screens to use */
    int   nScreens;                 /* SCREENS_*, or -1 for one that does not say */
    BOOL  fScreensFail;             /* there is no second screen */
    int   cScreensSet;

    UINT  afShortcutKeys[16];       /* the keys of shortcuts, by their number: MAKELONG(key, modifiers) */
    const WCHAR *pszProgram;        /* what opens any kind of file; NULL is nothing */

    int   nNetwork;                 /* NETWORK_* */
    const WCHAR *pszNetwork;
    SYSTEM_POWER_STATUS power;
    HWND  hwndClosed;               /* the last window asked to close */
    BOOL  fClosesNot;               /* it has a question first */
    int   cHidden;                  /* times minimized windows were told to be hidden */
    const WCHAR *apszOnce[4];       /* what the RunOnce keys hold, up to a NULL */
    BOOL  fOnceDone;
    int   cEnvironment;             /* times the variables were read again */
    int   cWatchedFolders;
    DWORD dwRemovable;              /* the drives that can be unplugged */
    const WCHAR *pszLanguage;       /* the next one of the keyboard */
    int   cPanels;                  /* times a panel to put text in with was asked for */
    int   nPanel;                   /* the last one, by INPUTPANEL_* */
    BOOL  fHasTouch;                /* the screen can be touched */
    BOOL  fHasDictation;            /* a Windows that can take dictation without Explorer */
    int   cDictations;
    int   nClipboard;               /* what Windows keeps of what is copied: CLIPBOARD_* */
    BOOL  fHostInFront;             /* the empty desktop of the apps' host has the keyboard */
    HWND  hwndSettings;             /* Settings is open */
    BOOL  fHostBusy;                /* and an app may still come there */
    BOOL  fShiftDown;
    int   cMediaTold;
    int   nMediaTold;               /* the last one, by MEDIA_* */
    WCHAR szBrowsedFrom[MAX_PATH];  /* where the dialog for a folder began */
    const WCHAR *pszBrowsedTo;      /* and what is chosen there; NULL for Cancel */

    int   cSettings;                /* settings of Windows that Find gets, */
    HANDLE hSettingsGate;           /* and they do not come before this is set */

    int   cStrayDialogs;            /* dialogs no test had announced; they were cancelled */
} OUTSIDE;

extern OUTSIDE g_outside;
