/*
 * TRAY.H
 *   The notification area when PMShell is the shell: the place where
 *   programs put their icons, and from where they show balloons.
 *
 *   A program that calls Shell_NotifyIcon has its request sent to a
 *   window of the class Shell_TrayWnd, whoever made it. Here that is a
 *   hidden window of ours. The icons are kept as a list of names; the
 *   user reaches them with Windows+B, see traydlg.h.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

typedef struct TRAYICON {
    DWORD idIcon;           /* ours; never used twice */
    HWND  hwnd;             /* the program's window, which hears about the icon */
    UINT  uID;              /* the program's own number for it */
    BOOL  fGuid;
    GUID  guid;
    UINT  uCallback;        /* the message it wants */
    UINT  uVersion;         /* NOTIFYICON_VERSION and so on; 0 is Windows 95's way */
    BOOL  fHidden;
    HICON hIcon;            /* a copy: the program may destroy its own; or NULL */
    WCHAR szTip[128];
} TRAYICON;

/* What the user did to an icon, or to its balloon. */
enum {
    TRAY_CLICK,
    TRAY_DOUBLECLICK,
    TRAY_MENU,
    TRAY_BALLOONSHOWN,
    TRAY_BALLOONGONE,
    TRAY_BALLOONCLICK
};

/* Opens the notification area and has the programs that run already bring their icons. */
BOOL Tray_Start(void);

/* Closes it, so that Explorer can have its own. */
void Tray_Stop(void);

/* The icons that are to be seen, counted from 0; NULL after the last one. */
const TRAYICON *Tray_Get(UINT iIcon);

/* The name of an icon: its tip, or failing that the name of its program. */
void Tray_GetName(const TRAYICON *pti, WCHAR *pszOut, UINT cchOut);

/* Tells the program; nAction is TRAY_*. FALSE if the icon is no longer there. */
BOOL Tray_Tell(DWORD idIcon, int nAction);
