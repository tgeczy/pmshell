/********************************************************************

   wfnetfind.h

   The computers on your own network. They are asked for directly, as
   Windows Vista and later and many NAS boxes answer (WS-Discovery):
   Windows' own list takes up to a minute, and on Windows 10 and 11 it
   is mostly empty.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#define NETNAME_CCH     64

typedef struct {
   WCHAR szName[NETNAME_CCH];       /* what the user sees; the address if it does not say its name */
   WCHAR szGroup[NETNAME_CCH];      /* workgroup or domain, or empty */
   WCHAR szAddress[16];             /* what to connect to: the name alone is often not found */
} NETCOMPUTER;

/* Begins to look, and returns at once. For each computer uMsg is posted to hwnd with a NETCOMPUTER in lParam,
   which is then the window's to LocalFree; a last one with 0 says that these were all. wParam is always nSearch. */
BOOL NetFindBegin(HWND hwnd, UINT uMsg, WPARAM nSearch);

/* What a computer says of itself in <pub:Computer>: "NAME/Workgroup:GROUP" or "NAME\Domain:GROUP". FALSE without it. */
BOOL NetFindReadName(LPCSTR pszAnswer, NETCOMPUTER *pComputer);

/* The port and the path of a web address in the answer, if it is one of the computer that sent it. */
BOOL NetFindReadPlace(LPCSTR pszAnswer, LPCSTR pszSender, USHORT *pusPort, LPSTR pszPath, INT cchPath);

/* The text of the first element of this name in XML, whatever its prefix. NULL if there is none. */
LPCSTR NetFindElement(LPCSTR psz, LPCSTR pszName, INT *pcch);
