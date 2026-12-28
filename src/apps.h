/*
 * APPS.H
 *   The "Windows Apps" group: the apps of the Microsoft Store, and those
 *   that come with Windows in the same form. They have no shortcut in the
 *   Start Menu, so nothing else here would show them. It is a group like
 *   the others to walk through and to search, but no folder stands behind
 *   it, so its items can only be opened.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/*
 * TRUE if apps can be opened here at all: beside Explorer from Windows 8
 * on, in its place only where Windows has the host of apphost.h.
 */
BOOL Apps_CanOpen(void);

/* Adds the group to a model that has just been read, if the user wants it and there are apps. */
void Apps_AddGroup(PMMODEL *pm);

/* What stands for its folder, which it does not have; for Model_FindGroup. */
#define APPS_REL    L"?Apps"

/* TRUE for the path of an item that is an app and not a file. */
BOOL Apps_IsApp(const WCHAR *pszPath);

/*
 * Opens an app of the Windows Apps group, and whatever an app opens where
 * apps need a host. FALSE for all else, which is to be opened as ever.
 * This does not wait; if it fails, the frame is told.
 */
BOOL Apps_OpenIfApp(const WCHAR *pszWhat);

/* The app's place in the image list of the system. */
int  Apps_GetIconIndex(const WCHAR *pszPath);

/* The real ones behind g_sysint: whether this Windows knows of apps, and what they are. */
BOOL Apps_AreThere(void);
void Apps_List(PMGROUP *pg);
