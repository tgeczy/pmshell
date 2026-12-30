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
#define NETTITLE_CCH    256

typedef struct {
   WCHAR szName[NETTITLE_CCH];      /* what the user calls it; the path if nothing was written */
   WCHAR szPath[NETPATH_CCH];       /* "\\server", "\\server\share\folder" or "https://host/folder" */
} NETPLACE;

/* What was typed as a path: "nas", "nas/music", "smb://nas/music" and "\\nas\music\" are all understood,
   and an address of the web. */
BOOL NetPlaceRead(LPCWSTR pszTyped, LPWSTR pszPath, INT cchPath);

/* A name for a path that NetPlaceRead has made: "example" for "https://www.example.com/synths", and "nas\music"
   for "\\nas\music". */
VOID NetPlaceName(LPCWSTR pszPath, LPWSTR pszName, INT cchName);

INT NetPlacesLoad(NETPLACE *pPlaces, INT cMax);
BOOL NetPlaceAdd(LPCWSTR pszName, LPCWSTR pszPath);
BOOL NetPlaceRemove(LPCWSTR pszPath);

/* Another name for a place, or another address too. It stays where it is in the list. */
BOOL NetPlaceChange(LPCWSTR pszOldPath, LPCWSTR pszName, LPCWSTR pszPath);
