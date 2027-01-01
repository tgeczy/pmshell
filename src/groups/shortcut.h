/*
 * SHORTCUT.H
 *   Shortcut files, the .lnk files that program items are, and .url
 *   files, which are shortcuts to a page.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * Writes a shortcut file that runs the command line, over an older one
 * if there is one. The program will start in its own folder.
 */
BOOL Shortcut_Create(const WCHAR *pszLinkFile, const WCHAR *pszCommand);

/* The same with all that a shortcut can say. What is NULL, "" or 0 is as above. */
/* Clear it first: what is not filled in has to be NULL or 0. */
typedef struct NEWSHORTCUT {
    const WCHAR *pszCommand;
    const WCHAR *pszProgram;    /* or NULL; if it is there, it is taken as it is, with pszArgs, and nothing is looked for */
    const WCHAR *pszArgs;
    const WCHAR *pszFolder;     /* where the program starts */
    WORD         wKey;          /* as Shortcut_ReadKey has it */
    BOOL         fMinimized;
    const WCHAR *pszIconFile;
    int          iIcon;
} NEWSHORTCUT;
BOOL Shortcut_CreateFrom(const WCHAR *pszLinkFile, const NEWSHORTCUT *pns);

/*
 * All of it, as the file has it: nothing is looked for, and no disk is
 * asked. szProgram is "" if it leads to something that is no file, such as
 * an app of the Store. FALSE if it cannot be read.
 */
typedef struct SHORTCUTDATA {
    WCHAR szProgram[MAX_PATH];
    WCHAR szArgs[1024];
    WCHAR szFolder[MAX_PATH];
    WCHAR szIconFile[MAX_PATH];
    int   iIcon;
    WORD  wKey;
    BOOL  fMinimized;
} SHORTCUTDATA;
BOOL Shortcut_Read(const WCHAR *pszLinkFile, SHORTCUTDATA *pData);

/* The program of a command line as a shortcut would have it, with its folder if Windows finds it. Returns the arguments. */
const WCHAR *Shortcut_FindProgram(const WCHAR *pszCommand, WCHAR *pszProgram, UINT cchProgram);

/* What the shortcut starts, and with which arguments. FALSE if it is none, or starts no file. */
BOOL Shortcut_GetProgram(const WCHAR *pszLinkFile, WCHAR *pszProgram, int cchProgram, WCHAR *pszArgs, int cchArgs);

/* Its own key, and in the high byte what is held with it, HOTKEYF_*; 0 if it has none. */
WORD Shortcut_ReadKey(const WCHAR *pszLinkFile);

/* TRUE if both shortcuts start the same program, whatever they tell it. FALSE also if one of them cannot be read. */
BOOL Shortcut_IsSameProgram(const WCHAR *pszLinkFile, const WCHAR *pszOther);

/* The folder that the shortcut leads to. FALSE if it leads to something else, or the folder is not there. */
BOOL Shortcut_GetFolder(const WCHAR *pszLinkFile, WCHAR *pszOut, int cchOut);

/* TRUE if the shortcut itself asks for its program to run as administrator. */
BOOL Shortcut_IsForAdmin(const WCHAR *pszLinkFile);

/*
 * The shortcut's own key, as its properties show it: what RegisterHotKey
 * takes. FALSE if it has none, or one that would take a plain letter from
 * every program. It only reads the file, so any thread may ask.
 */
BOOL Shortcut_GetKey(const WCHAR *pszLinkFile, UINT *pfModifiers, UINT *pvkKey);
