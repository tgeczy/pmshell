/*
 * PMSHELL.H
 *   What every module of PMShell shares: the Windows headers, the three
 *   handles the whole program hangs from, and the resource identifiers.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#define WIN32_LEAN_AND_MEAN
#define COBJMACROS

#include <windows.h>
#include <windowsx.h>
#include <objbase.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>

#include "resource.h"

/*
 * What a module made of a message it was shown before the accelerators,
 * in its PreTranslate function.
 */
#define KEY_NORMAL      0   /* not mine: go on as usual */
#define KEY_CONSUMED    1   /* acted on: drop the message */
#define KEY_NOACCEL     2   /* for the control with the keyboard: no accelerators */

/* What WM_COPYDATA to the frame carries: a file that File Manager wants opened if an app opens it. */
#define COPYDATA_OPENAPP    0x504D4F41

/* The program instance, the frame window and its MDI client. */
extern HINSTANCE g_hInst;
extern HWND      g_hwndFrame;
extern HWND      g_hwndMDI;
