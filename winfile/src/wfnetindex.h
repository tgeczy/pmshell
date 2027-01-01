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
   LONGLONG cb;                     /* -1 if the server has not said it exactly */
} NETENTRY;

/* The entries of the page that came from pszUrl, folders first and then by name, to be LocalFree'd. The number is in pc.
   NULL and 0 if there are none. pbList says whether it is a list of files at all, as an empty folder is one too. */
NETENTRY *NetIndexRead(LPCSTR pszPage, LPCWSTR pszUrl, INT *pc, BOOL *pbList);

/* For others that make such lists. */

/* What an address cannot have in it is written as %20 and so on. */
VOID NetIndexLink(LPCSTR psz, LPCSTR pszEnd, LPWSTR pszOut, INT cch);

/* The address of a name in a folder, which ends with a slash. FALSE if it does not fit. pszOut has NETPATH_CCH. */
BOOL NetIndexAddress(LPCWSTR pszFolder, LPCSTR pszName, LPWSTR pszOut);

/* The same for what is further down: "Songs/One/a b.mp3". */
BOOL NetIndexBelow(LPCWSTR pszFolder, LPCWSTR pszName, LPWSTR pszOut);

#define NETENTRIES_MAX     10000     /* in one folder; a whole folder with more is refused */

/* Makes room for one more entry behind the c there are. Begins with NULL and *pcRoom 0. FALSE if there is none; what is
   there stays. */
BOOL NetIndexRoom(NETENTRY **ppEntries, INT c, INT *pcRoom);

/* Writes szAbout and cb, which is -1 if nobody knows it; pft can be NULL or 0. */
VOID NetIndexAbout(NETENTRY *pEntry, LONGLONG cb, const FILETIME *pft);

/* Folders first, and then by name. */
VOID NetIndexSort(NETENTRY *pEntries, INT c);

/* The last step of an address, as people write it: "My songs" of "https://host/music/My%20songs/". */
VOID NetIndexName(LPCWSTR pszUrl, LPWSTR pszName, INT cch);
