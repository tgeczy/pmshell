/*
 * WEB.C
 *   Gets a file for the updater: only over a secure connection.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include <winhttp.h>
#include "util.h"
#include "version.h"
#include "http.h"
#include "web.h"

DWORD Web_Get(const WCHAR *pszUrl, DWORD cbMax, BYTE **ppb, DWORD *pcb, volatile LONG *pcbDone)
{
    static const WCHAR c_szSecure[] = L"https://";
    HTTPGET get;
    DWORD dwError;

    *ppb = NULL;
    *pcb = 0;
    if (StrCmpNIW(pszUrl, c_szSecure, ARRAYSIZE(c_szSecure) - 1) != 0)
        return ERROR_INVALID_PARAMETER;

    ZeroMemory(&get, sizeof(get));
    get.pszUrl = pszUrl;
    get.pszAgent = L"PMShell/" TEXT(VER_STRING);
    get.cbMax = cbMax;
    get.pcbDone = pcbDone;
    dwError = Http_Get(&get);
    *ppb = get.pb;                  /* Mem_Free is for the same heap */
    *pcb = get.cb;
    return dwError;
}

BOOL Web_IsTooOld(DWORD dwError)
{
    return !Windows_IsAtLeast(6, 1) &&
        (dwError == ERROR_WINHTTP_SECURE_FAILURE || dwError == ERROR_WINHTTP_SECURE_CHANNEL_ERROR ||
         dwError == ERROR_WINHTTP_CANNOT_CONNECT || dwError == ERROR_WINHTTP_CONNECTION_ERROR);
}
