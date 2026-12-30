/********************************************************************

   wfnettrust.h

   Whether an encrypted server is who it says it is, before it gets a
   password. Many small servers have a certificate that they have made
   themselves: the user is asked about it once, and it is remembered.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetline.h"

#define E_NOLONGERSECURE  0x20070000

/* pLine is NULL if the connection is not encrypted. 0; ERROR_CANCELLED if the user does not want it; or
   E_NOLONGERSECURE if this server was encrypted the last time and now is not: somebody may be in between.
   *pbAsked says whether the user was asked, which takes longer than some servers wait. */
DWORD NetTrustCheck(const NETWAITER *pWaiter, LPCWSTR pszHost, WORD nPort, NETLINE *pLine, BOOL *pbAsked);
