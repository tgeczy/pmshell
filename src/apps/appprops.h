/*
 * APPPROPS.H
 *   What Windows knows of a program by the name it has for it, such as
 *   "Name_0123456789abc!Entry" for an app of the Microsoft Store.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* System.AppUserModel.HostEnvironment. */
#define APP_ENVIRONMENT_DESKTOP 2       /* a desktop program in a package; it needs no host */

/* 0 if Windows does not say. */
UINT AppProps_GetEnvironment(const WCHAR *pszApp);

/* The name the user knows; "" if there is none. */
void AppProps_GetName(const WCHAR *pszApp, WCHAR *pszOut, UINT cchOut);

/* The class that is told of a click on one of its toasts. FALSE if it has none. */
BOOL AppProps_GetToastClass(const WCHAR *pszApp, CLSID *pclsid);
