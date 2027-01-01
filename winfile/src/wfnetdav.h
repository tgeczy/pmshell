/********************************************************************

   wfnetdav.h

   WebDAV: how a web server is asked for the list of a folder, and what it
   answers. Many have no "Index of" page, but tell it this way: Nextcloud,
   and the boxes at home that keep files. Nothing here asks the network.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetindex.h"
#include "../../src/update/http.h"

/* Makes a question for WebDAV out of one for a page. */
VOID NetDavAsk(HTTPGET *pGet);

/* Whether the answer about one thing alone, with "Depth: 0", is about a folder. */
BOOL NetDavIsFolder(LPCSTR pszAnswer);

/* The entries of the folder pszUrl, which ends with a slash. As NetIndexRead; pbFolder says whether it is a folder. */
NETENTRY *NetDavRead(LPCSTR pszAnswer, LPCWSTR pszUrl, INT *pc, BOOL *pbFolder);
