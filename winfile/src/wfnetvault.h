/********************************************************************

   wfnetvault.h

   Name and password on Windows 2000, which has neither the question
   nor the store of later versions. A password that is remembered is
   encrypted by Windows, with a key of this user that only Windows has,
   and kept in winfile.ini.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* Takes what has been kept for this server, or asks; with bAgain always asks. pszUser may come with a name.
   0, or ERROR_CANCELLED. */
DWORD NetVaultAsk(HWND hwnd, LPCWSTR pszOrigin, LPCWSTR pszText, LPCWSTR pszCaption, BOOL bAgain, LPWSTR pszUser,
   INT cchUser, LPWSTR pszPassword, INT cchPassword);

/* Whether the server took them. They are kept only then, and only if the user wanted that. */
VOID NetVaultConfirm(LPCWSTR pszOrigin, LPCWSTR pszUser, LPCWSTR pszPassword, BOOL bRight);
