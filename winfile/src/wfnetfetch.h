/********************************************************************

   wfnetfetch.h

   What is in a folder of a server, and in the folders in it, before all of
   it is saved on this PC. Nothing that the server says is believed: a name
   is only ever the name of something in the folder it is in.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetftp.h"
#include "wfnettree.h"
#include "wfnetweb.h"

/* pszUrl is the address of the folder, with its slash, and pszPath where it will be. In the tree the names are addresses.
   pFtp is the line to an FTP server, or NULL for others. pcLeft gets how many have to be left out, because the server
   does not show them or there is no room for the path. pbSizes: cbAll of the tree is right. 0 or an error. */
DWORD NetFetchRead(const NETWAITER *pWaiter, LPCWSTR pszUrl, LPCWSTR pszPath, NETFTPPUT *pFtp, NETTREE **ppTree,
   INT *pcLeft, BOOL *pbSizes);

/* Makes a name of it that Windows can have for a file, without any path in it. pszName has NETTITLE_CCH. */
VOID NetFetchName(LPWSTR pszName);
