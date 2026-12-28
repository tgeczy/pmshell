/*
 * WEB.C
 *   Gets a file from the web with WinHTTP, which is loaded when it is
 *   needed: most of the time it is not.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include <winhttp.h>
#include "util.h"
#include "version.h"
#include "web.h"

#define TIMEOUT_MS      30000
#define CB_MORE         0x10000

/* Newer than the headers of some compilers. */
#define PROXY_AUTOMATIC 4           /* Windows 8.1 and later */
#define TLS_1_2         0x00000800
#define TLS_1_3         0x00002000  /* Windows 11 */

typedef HINTERNET (WINAPI *OPENPROC)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
typedef HINTERNET (WINAPI *CONNECTPROC)(HINTERNET, LPCWSTR, INTERNET_PORT, DWORD);
typedef HINTERNET (WINAPI *OPENREQUESTPROC)(HINTERNET, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR *, DWORD);
typedef BOOL (WINAPI *SENDPROC)(HINTERNET, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
typedef BOOL (WINAPI *RECEIVEPROC)(HINTERNET, LPVOID);
typedef BOOL (WINAPI *QUERYHEADERSPROC)(HINTERNET, DWORD, LPCWSTR, LPVOID, LPDWORD, LPDWORD);
typedef BOOL (WINAPI *READPROC)(HINTERNET, LPVOID, DWORD, LPDWORD);
typedef BOOL (WINAPI *SETOPTIONPROC)(HINTERNET, DWORD, LPVOID, DWORD);
typedef BOOL (WINAPI *SETTIMEOUTSPROC)(HINTERNET, int, int, int, int);
typedef BOOL (WINAPI *GETIEPROXYPROC)(WINHTTP_CURRENT_USER_IE_PROXY_CONFIG *);
typedef BOOL (WINAPI *CLOSEPROC)(HINTERNET);

static struct {
    OPENPROC         Open;
    CONNECTPROC      Connect;
    OPENREQUESTPROC  OpenRequest;
    SENDPROC         Send;
    RECEIVEPROC      Receive;
    QUERYHEADERSPROC QueryHeaders;
    READPROC         Read;
    SETOPTIONPROC    SetOption;
    SETTIMEOUTSPROC  SetTimeouts;
    GETIEPROXYPROC   GetIEProxy;
    CLOSEPROC        Close;
} s_http;

static const char *const c_apszNames[] = {
    "WinHttpOpen", "WinHttpConnect", "WinHttpOpenRequest", "WinHttpSendRequest", "WinHttpReceiveResponse",
    "WinHttpQueryHeaders", "WinHttpReadData", "WinHttpSetOption", "WinHttpSetTimeouts",
    "WinHttpGetIEProxyConfigForCurrentUser", "WinHttpCloseHandle"
};

static BOOL Load(void)
{
    HMODULE hModule = LoadLibraryW(L"winhttp.dll");
    FARPROC *ppfn = (FARPROC *)&s_http;
    UINT i;

    C_ASSERT(sizeof(s_http) == sizeof(c_apszNames));
    for (i = 0; i < ARRAYSIZE(c_apszNames); i++)
    {
        ppfn[i] = hModule != NULL ? GetProcAddress(hModule, c_apszNames[i]) : NULL;
        if (ppfn[i] == NULL)
            return FALSE;
    }
    return TRUE;
}

/* The first one is kept: Windows 7 leaves three handles behind for each. */
static HINTERNET volatile s_hSession;

/* By the proxy the user has set for the web, if there is one. */
static HINTERNET MakeSession(void)
{
    static const WCHAR c_szAgent[] = L"PMShell/" TEXT(VER_STRING);
    WINHTTP_CURRENT_USER_IE_PROXY_CONFIG proxy;
    DWORD dwProtocols = TLS_1_2 | TLS_1_3;
    HINTERNET hSession = s_http.Open(c_szAgent, PROXY_AUTOMATIC, NULL, NULL, 0);

    if (hSession == NULL)
    {
        ZeroMemory(&proxy, sizeof(proxy));
        s_http.GetIEProxy(&proxy);
        hSession = s_http.Open(c_szAgent,
            proxy.lpszProxy != NULL ? WINHTTP_ACCESS_TYPE_NAMED_PROXY : WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
            proxy.lpszProxy, proxy.lpszProxyBypass, 0);
        GlobalFree(proxy.lpszAutoConfigUrl);
        GlobalFree(proxy.lpszProxy);
        GlobalFree(proxy.lpszProxyBypass);
    }
    if (hSession == NULL)
        return NULL;

    /* Windows 7 can do 1.2, but does so only when it is asked to. */
    if (!s_http.SetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &dwProtocols, sizeof(dwProtocols)))
    {
        dwProtocols = TLS_1_2;
        s_http.SetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &dwProtocols, sizeof(dwProtocols));
    }
    s_http.SetTimeouts(hSession, TIMEOUT_MS, TIMEOUT_MS, TIMEOUT_MS, TIMEOUT_MS);
    return hSession;
}

static HINTERNET GetSession(void)
{
    HINTERNET hSession = s_hSession;

    if (hSession == NULL)
    {
        hSession = MakeSession();
        if (hSession != NULL && InterlockedCompareExchangePointer((void *volatile *)&s_hSession, hSession, NULL) != NULL)
        {
            s_http.Close(hSession);
            hSession = s_hSession;
        }
    }
    return hSession;
}

/* All of the answer. 0, or what went wrong. */
static DWORD ReadAll(HINTERNET hRequest, DWORD cbMax, BYTE **ppb, DWORD *pcb)
{
    BYTE *pbAll = NULL;
    DWORD cbAll = 0;
    DWORD dwError = 0;

    for (;;)
    {
        BYTE *pbMore = Mem_Realloc(pbAll, cbAll + CB_MORE);
        DWORD cb = 0;

        if (pbMore == NULL)
        {
            dwError = ERROR_NOT_ENOUGH_MEMORY;
            break;
        }
        pbAll = pbMore;
        if (!s_http.Read(hRequest, pbAll + cbAll, CB_MORE, &cb))
        {
            dwError = GetLastError();
            break;
        }
        if (cb == 0)
            break;
        cbAll += cb;
        if (cbAll > cbMax)
        {
            dwError = ERROR_FILE_TOO_LARGE;
            break;
        }
    }

    if (dwError != 0)
    {
        Mem_Free(pbAll);
        return dwError;
    }
    *ppb = pbAll;
    *pcb = cbAll;
    return 0;
}

static DWORD Ask(HINTERNET hRequest, DWORD cbMax, BYTE **ppb, DWORD *pcb)
{
    DWORD dwStatus = 0;
    DWORD cb = sizeof(dwStatus);

    if (!s_http.Send(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !s_http.Receive(hRequest, NULL) ||
        !s_http.QueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &dwStatus, &cb, WINHTTP_NO_HEADER_INDEX))
        return GetLastError();

    return dwStatus == HTTP_STATUS_OK ? ReadAll(hRequest, cbMax, ppb, pcb) : dwStatus;
}

DWORD Web_Get(const WCHAR *pszUrl, DWORD cbMax, BYTE **ppb, DWORD *pcb)
{
    static const WCHAR c_szSecure[] = L"https://";
    WCHAR szHost[128];
    const WCHAR *pszPath;
    HINTERNET hSession, hConnection, hRequest;
    DWORD dwError;

    *ppb = NULL;
    *pcb = 0;
    if (StrCmpNIW(pszUrl, c_szSecure, ARRAYSIZE(c_szSecure) - 1) != 0)
        return ERROR_INVALID_PARAMETER;
    pszUrl += ARRAYSIZE(c_szSecure) - 1;
    pszPath = StrChrW(pszUrl, L'/');
    if (pszPath == NULL || (UINT)(pszPath - pszUrl) >= ARRAYSIZE(szHost))
        return ERROR_INVALID_PARAMETER;
    Str_Copy(szHost, (UINT)(pszPath - pszUrl) + 1, pszUrl);

    if (!Load())
        return ERROR_MOD_NOT_FOUND;

    hSession = GetSession();
    hConnection = hSession != NULL ? s_http.Connect(hSession, szHost, INTERNET_DEFAULT_HTTPS_PORT, 0) : NULL;
    hRequest = hConnection != NULL ? s_http.OpenRequest(hConnection, NULL, pszPath, NULL, WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : NULL;
    dwError = hRequest != NULL ? Ask(hRequest, cbMax, ppb, pcb) : GetLastError();

    if (hRequest != NULL)
        s_http.Close(hRequest);
    if (hConnection != NULL)
        s_http.Close(hConnection);
    return dwError;
}

BOOL Web_IsTooOld(DWORD dwError)
{
    return !Windows_IsAtLeast(6, 1) &&
        (dwError == ERROR_WINHTTP_SECURE_FAILURE || dwError == ERROR_WINHTTP_SECURE_CHANNEL_ERROR ||
         dwError == ERROR_WINHTTP_CANNOT_CONNECT || dwError == ERROR_WINHTTP_CONNECTION_ERROR);
}
