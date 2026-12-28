/*
 * MANIFEST.H
 *   What the manifest of a packaged app says. Windows keeps that file with
 *   the app, and whoever may start the app may read it.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* The class that is told of a click on a toast of pszApp, "Name_0123456789abc!Entry". FALSE if it has none. */
BOOL Manifest_GetToastClass(const WCHAR *pszApp, CLSID *pclsid);
