/********************************************************************

   wfnetindex.h

   Reads the page on which a web server lists the files of a folder, the
   "Index of" page. Only what is on the page: nothing here asks the network.

   Every server writes these pages in its own way, but on all of them a
   file or folder is a link that leads one step further down. All others,
   such as "Parent Directory" or those that sort, are left out by that.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetplace.h"

#define NETABOUT_CCH    80

typedef struct {
   BOOL bFolder;
   WCHAR szName[NETTITLE_CCH];
   WCHAR szUrl[NETPATH_CCH];
   WCHAR szAbout[NETABOUT_CCH];     /* size and date, in the words of the page; can be empty */
} NETENTRY;

/* The entries of the page that came from pszUrl, folders first and then by name, to be LocalFree'd. The number is in pc.
   NULL and 0 if there are none. pbList says whether it is a list of files at all, as an empty folder is one too. */
NETENTRY *NetIndexRead(LPCSTR pszPage, LPCWSTR pszUrl, INT *pc, BOOL *pbList);

/* Folders first, and then by name. */
VOID NetIndexSort(NETENTRY *pEntries, INT c);

/* The last step of an address, as people write it: "My songs" of "https://host/music/My%20songs/". */
VOID NetIndexName(LPCWSTR pszUrl, LPWSTR pszName, INT cch);
