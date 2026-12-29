/*
 * TOASTXML.H
 *   What is in a toast: its text, its buttons, and what it asks for. A
 *   program describes that to Windows in XML, as Microsoft documents it
 *   under "Toast content schema".
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* Windows takes no more of them, and nothing longer: a whole toast has 5 kilobytes at most. */
#define TOAST_BUTTONS       5
#define TOAST_CHOICES       5
#define TOAST_NAME          64
#define TOAST_ARGS          5200

/* The name of an event of Windows that has a sound, such as "Notification.Mail". */
#define NOTE_SOUND          40

/* Who is told of a click, and how. */
enum {
    TOAST_PROGRAM,      /* the program that sent it, which comes to the front */
    TOAST_BACKGROUND,   /* the same, without a window */
    TOAST_ADDRESS,      /* an address or file is opened */
    TOAST_SNOOZE,       /* this is for the shell: show it again later, */
    TOAST_DISMISS       /* or do away with it */
};

typedef struct TOASTACTION {
    int   nKind;
    WCHAR szText[80];
    WCHAR szInput[TOAST_NAME];      /* the box it belongs to, or "" */
    WCHAR szArgs[TOAST_ARGS];
} TOASTACTION;

typedef struct TOASTCHOICE {
    WCHAR szId[TOAST_NAME];
    WCHAR szText[80];
} TOASTCHOICE;

/* Something to type, or to choose from. */
typedef struct TOASTINPUT {
    WCHAR       szId[TOAST_NAME];   /* "" if there is none */
    WCHAR       szTitle[128];       /* what it is for */
    WCHAR       szValue[256];       /* what is in it, or the id of what is chosen */
    TOASTCHOICE aChoices[TOAST_CHOICES];
    UINT        cChoices;
} TOASTINPUT;

/* About 70 kilobytes: to be allocated, not on the stack. */
typedef struct TOAST {
    WCHAR       szText[512];        /* lines, as on the screen */
    TOASTACTION open;               /* a click on the toast itself */
    TOASTACTION aButtons[TOAST_BUTTONS];
    UINT        cButtons;
    TOASTINPUT  type;               /* the first of each; programs have one, if any */
    TOASTINPUT  choose;
    WCHAR       szSound[NOTE_SOUND];    /* the event of Windows whose sound it wants, or "" */
    BOOL        fSilent;
} TOAST;

/* The text for a name in braces: a program may send that later than the toast. FALSE if there is none. */
typedef BOOL (*PFNTOASTVALUE)(void *pv, const WCHAR *pszName, WCHAR *pszOut, UINT cchOut);

/* FALSE if it cannot be read. pfnValue may be NULL. */
BOOL ToastXml_Read(const void *pvXml, UINT cbXml, TOAST *pt, PFNTOASTVALUE pfnValue, void *pv);
