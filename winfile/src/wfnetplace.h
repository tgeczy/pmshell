/********************************************************************

   wfnetplace.h

   The places on the network that the user has added. They are kept in
   winfile.ini, in the section [Network].

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetshare.h"

#define NETPLACES_MAX   64
#define NETTITLE_CCH    128

typedef struct {
   WCHAR szName[NETTITLE_CCH];      /* what the user calls it; the path if nothing was written */
   WCHAR szPath[NETPATH_CCH];       /* "\\server" or "\\server\share\folder" */
} NETPLACE;

/* What was typed as a path: "nas", "nas/music", "smb://nas/music" and "\\nas\music\" are all understood. */
BOOL NetPlaceRead(LPCWSTR pszTyped, LPWSTR pszPath, INT cchPath);

INT NetPlacesLoad(NETPLACE *pPlaces, INT cMax);
BOOL NetPlaceAdd(LPCWSTR pszName, LPCWSTR pszPath);
BOOL NetPlaceRemove(LPCWSTR pszPath);
