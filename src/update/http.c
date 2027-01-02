/*
 * HTTP.C
 *   Gets a page or a file with WinHTTP, which is loaded when it is needed:
 *   most of the time it is not.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "http.h"
#include <winhttp.h>
#include <shlwapi.h>

#define TIMEOUT_MS      30000
#define CB_MORE         0x10000
#define SENT_MAX        5
#define STORE_MS        300000      /* a server may take its time to put a big file away */
#define STATUS_MULTI    207         /* WebDAV: the answer has more than one in it */
#define URL_CCH         1200        /* two pages of stack would need the C runtime */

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
typedef BOOL (WINAPI *ADDHEADERSPROC)(HINTERNET, LPCWSTR, DWORD, DWORD);
typedef BOOL (WINAPI *WRITEPROC)(HINTERNET, LPCVOID, DWORD, LPDWORD);
typedef BOOL (WINAPI *SETOPTIONPROC)(HINTERNET, DWORD, LPVOID, DWORD);
typedef BOOL (WINAPI *SETTIMEOUTSPROC)(HINTERNET, int, int, int, int);
typedef BOOL (WINAPI *GETIEPROXYPROC)(WINHTTP_CURRENT_USER_IE_PROXY_CONFIG *);
typedef BOOL (WINAPI *CLOSEPROC)(HINTERNET);
typedef BOOL (WINAPI *CRACKPROC)(LPCWSTR, DWORD, DWORD, LPURL_COMPONENTS);
typedef BOOL (WINAPI *QUERYOPTIONPROC)(HINTERNET, DWORD, LPVOID, LPDWORD);
typedef BOOL (WINAPI *QUERYSCHEMESPROC)(HINTERNET, LPDWORD, LPDWORD, LPDWORD);
typedef BOOL (WINAPI *SETCREDENTIALSPROC)(HINTERNET, DWORD, DWORD, LPCWSTR, LPCWSTR, LPVOID);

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
    CRACKPROC        Crack;
    QUERYOPTIONPROC  QueryOption;
    QUERYSCHEMESPROC QuerySchemes;
    SETCREDENTIALSPROC SetCredentials;
    WRITEPROC        Write;
    ADDHEADERSPROC   AddHeaders;
} s_http;

static const char *const c_apszNames[] = {
    "WinHttpOpen", "WinHttpConnect", "WinHttpOpenRequest", "WinHttpSendRequest", "WinHttpReceiveResponse",
    "WinHttpQueryHeaders", "WinHttpReadData", "WinHttpSetOption", "WinHttpSetTimeouts",
    "WinHttpGetIEProxyConfigForCurrentUser", "WinHttpCloseHandle", "WinHttpCrackUrl", "WinHttpQueryOption",
    "WinHttpQueryAuthSchemes", "WinHttpSetCredentials", "WinHttpWriteData",
    "WinHttpAddRequestHeaders"
};

static BOOL Load(void)
{
    static volatile LONG s_fLoaded;
    HMODULE hModule;
    FARPROC *ppfn = (FARPROC *)&s_http;
    UINT i;

    C_ASSERT(sizeof(s_http) == sizeof(c_apszNames));
    if (s_fLoaded)
        return TRUE;
    hModule = LoadLibraryW(L"winhttp.dll");
    for (i = 0; i < ARRAYSIZE(c_apszNames); i++)
    {
        ppfn[i] = hModule != NULL ? GetProcAddress(hModule, c_apszNames[i]) : NULL;
        if (ppfn[i] == NULL)
            return FALSE;
    }
    InterlockedExchange(&s_fLoaded, TRUE);
    return TRUE;
}

/* The first one is kept: Windows 7 leaves three handles behind for each. */
static HINTERNET volatile s_hSession;

/* By the proxy the user has set for the web, if there is one. */
static HINTERNET MakeSession(const WCHAR *pszAgent)
{
    WINHTTP_CURRENT_USER_IE_PROXY_CONFIG proxy;
    DWORD dwProtocols = TLS_1_2 | TLS_1_3;
    HINTERNET hSession = s_http.Open(pszAgent, PROXY_AUTOMATIC, NULL, NULL, 0);

    if (hSession == NULL)
    {
        ZeroMemory(&proxy, sizeof(proxy));
        s_http.GetIEProxy(&proxy);
        hSession = s_http.Open(pszAgent,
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

static HINTERNET GetSession(const WCHAR *pszAgent)
{
    HINTERNET hSession = s_hSession;

    if (hSession == NULL)
    {
        hSession = MakeSession(pszAgent);
        if (hSession != NULL && InterlockedCompareExchangePointer((void *volatile *)&s_hSession, hSession, NULL) != NULL)
        {
            s_http.Close(hSession);
            hSession = s_hSession;
        }
    }
    return hSession;
}

/* All of the answer. 0, or what went wrong. */
static DWORD ReadAll(HINTERNET hRequest, HTTPGET *pGet)
{
    BYTE *pbAll = NULL;
    DWORD cbAll = 0;
    DWORD dwError = 0;

    for (;;)
    {
        BYTE *pbMore = pbAll == NULL ? HeapAlloc(GetProcessHeap(), 0, CB_MORE) :
            HeapReAlloc(GetProcessHeap(), 0, pbAll, cbAll + CB_MORE);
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
        if (cbAll > pGet->cbMax)
        {
            dwError = ERROR_FILE_TOO_LARGE;
            break;
        }
        if (pGet->pcbDone != NULL)
            InterlockedExchange(pGet->pcbDone, (LONG)cbAll);
    }

    if (dwError != 0)
    {
        if (pbAll != NULL)
            HeapFree(GetProcessHeap(), 0, pbAll);
        return dwError;
    }
    pGet->pb = pbAll;
    pGet->cb = cbAll;
    return 0;
}

static ULONGLONG GetLength(HINTERNET hRequest)
{
    WCHAR sz[32];
    DWORD cb = sizeof(sz);
    LONGLONG cbAll = 0;

    /* As text: the number would end at 4 GB. */
    if (!s_http.QueryHeaders(hRequest, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, sz, &cb,
        WINHTTP_NO_HEADER_INDEX) || !StrToInt64ExW(sz, STIF_DEFAULT, &cbAll))
        return 0;
    return (ULONGLONG)cbAll;
}

static DWORD PassOn(HINTERNET hRequest, const HTTPGET *pGet)
{
    ULONGLONG cbAll = GetLength(hRequest);
    BYTE *pb = HeapAlloc(GetProcessHeap(), 0, CB_MORE);
    DWORD dwError = pb != NULL ? 0 : ERROR_NOT_ENOUGH_MEMORY;
    DWORD cb = 0;

    while (dwError == 0)
    {
        if (!s_http.Read(hRequest, pb, CB_MORE, &cb))
            dwError = GetLastError();
        else if (cb == 0)
            break;
        else
            dwError = pGet->pfnSink(pGet->pvSink, pb, cb, cbAll);
    }
    if (pb != NULL)
        HeapFree(GetProcessHeap(), 0, pb);
    return dwError;
}

/* The best way of proving who we are that the server and Windows both know. */
static BOOL GiveName(HINTERNET hRequest, HTTPGET *pGet)
{
    static const DWORD c_adwBest[] = { WINHTTP_AUTH_SCHEME_DIGEST, WINHTTP_AUTH_SCHEME_BASIC, WINHTTP_AUTH_SCHEME_NTLM,
        WINHTTP_AUTH_SCHEME_NEGOTIATE };
    DWORD dwSupported = 0, dwFirst = 0, dwTarget = 0;
    UINT i;

    if (!s_http.QuerySchemes(hRequest, &dwSupported, &dwFirst, &dwTarget) || dwTarget != WINHTTP_AUTH_TARGET_SERVER)
        return FALSE;
    for (i = 0; i < ARRAYSIZE(c_adwBest); i++)
    {
        if (dwSupported & c_adwBest[i])
        {
            pGet->dwScheme = c_adwBest[i];
            return s_http.SetCredentials(hRequest, dwTarget, c_adwBest[i], pGet->pszUser, pGet->pszPassword, NULL);
        }
    }
    return FALSE;
}

/* The line that says how long the file is. WinHTTP takes the number itself only up to 4 GB. */
static void WriteLength(ULONGLONG cb, WCHAR *pszOut)
{
    static const WCHAR c_szName[] = L"Content-Length: ";
    WCHAR szDigits[24];
    int i = ARRAYSIZE(szDigits) - 1;

    szDigits[i] = L'\0';
    do
        szDigits[--i] = (WCHAR)(L'0' + cb % 10);
    while ((cb /= 10) != 0);
    lstrcpyW(pszOut, c_szName);
    lstrcatW(pszOut, szDigits + i);
    lstrcatW(pszOut, L"\r\n");
}

/* The file goes after the question. FALSE if it did not: GetLastError has the reason. */
static BOOL SendFile(HINTERNET hRequest, const HTTPGET *pGet)
{
    WCHAR szLength[48];
    BYTE *pb;
    DWORD dwError, cb = 0, cbWritten;
    BOOL fBig = pGet->cbSource >= 0xFFFFFFFF;

    WriteLength(pGet->cbSource, szLength);
    if (fBig && !s_http.AddHeaders(hRequest, szLength, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE))
        return FALSE;
    if (!s_http.Send(hRequest, pGet->pszHeaders, pGet->pszHeaders != NULL ? (DWORD)-1 : 0, NULL, 0,
        fBig ? 0 : (DWORD)pGet->cbSource, 0))
        return FALSE;

    pb = HeapAlloc(GetProcessHeap(), 0, CB_MORE);
    dwError = pb != NULL ? pGet->pfnSource(pGet->pvSource, NULL, 0, &cb) : ERROR_NOT_ENOUGH_MEMORY;
    while (dwError == 0)
    {
        dwError = pGet->pfnSource(pGet->pvSource, pb, CB_MORE, &cb);
        if (dwError != 0 || cb == 0)
            break;
        /* A server that does not want it may close the line; it has said why, then. */
        if (!s_http.Write(hRequest, pb, cb, &cbWritten))
            break;
    }
    if (pb != NULL)
        HeapFree(GetProcessHeap(), 0, pb);
    SetLastError(dwError);
    return dwError == 0;
}

/* What the server answers. 0 if it does not: GetLastError has the reason. */
static DWORD Send(HINTERNET hRequest, const HTTPGET *pGet)
{
    DWORD dwStatus = 0;
    DWORD cb = sizeof(dwStatus);
    DWORD cbBody = pGet->pszBody != NULL ? (DWORD)lstrlenA(pGet->pszBody) : 0;
    BOOL fAnswer;
    int i = 0;

    /* Proving who we are can take several rounds, and then WinHTTP wants all of it again. */
    do
        fAnswer = (pGet->pfnSource != NULL ? SendFile(hRequest, pGet) :
            s_http.Send(hRequest, pGet->pszHeaders, pGet->pszHeaders != NULL ? (DWORD)-1 : 0,
                (void *)pGet->pszBody, cbBody, cbBody, 0)) && s_http.Receive(hRequest, NULL);
    while (!fAnswer && GetLastError() == ERROR_WINHTTP_RESEND_REQUEST && ++i < SENT_MAX);

    if (!fAnswer || !s_http.QueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &dwStatus, &cb, WINHTTP_NO_HEADER_INDEX))
        return 0;
    return dwStatus;
}

/* Where it came from, or where we are sent to. */
static void TellEnd(HINTERNET hRequest, DWORD dwStatus, HTTPGET *pGet)
{
    WCHAR szTo[URL_CCH];
    DWORD cb = sizeof(szTo);
    DWORD cch = pGet->cchEnd;

    if (pGet->pszEnd == NULL)
        return;
    if (dwStatus >= 300 && dwStatus < 400 && s_http.QueryHeaders(hRequest, WINHTTP_QUERY_LOCATION,
        WINHTTP_HEADER_NAME_BY_INDEX, szTo, &cb, WINHTTP_NO_HEADER_INDEX) &&
        SUCCEEDED(UrlCombineW(pGet->pszUrl, szTo, pGet->pszEnd, &cch, 0)))
        return;
    cb = pGet->cchEnd * sizeof(WCHAR);
    if (!s_http.QueryOption(hRequest, WINHTTP_OPTION_URL, pGet->pszEnd, &cb))
        lstrcpynW(pGet->pszEnd, pGet->pszUrl, (int)pGet->cchEnd);
}

static DWORD Ask(HINTERNET hRequest, HTTPGET *pGet)
{
    DWORD dwNever = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    DWORD dwNobody = WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH;
    DWORD dwStatus;

    pGet->dwStatus = 0;

    /* Nobody is told who is signed in to Windows. */
    s_http.SetOption(hRequest, WINHTTP_OPTION_AUTOLOGON_POLICY, &dwNobody, sizeof(dwNobody));
    if ((pGet->pszUser != NULL || pGet->pszMethod != NULL) &&
        !s_http.SetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &dwNever, sizeof(dwNever)))
        return GetLastError();
    if (pGet->pfnSource != NULL)
        s_http.SetTimeouts(hRequest, TIMEOUT_MS, TIMEOUT_MS, TIMEOUT_MS, STORE_MS);

    /* The others need a word from the server first. */
    if (pGet->pszUser != NULL && pGet->dwScheme == WINHTTP_AUTH_SCHEME_BASIC)
        s_http.SetCredentials(hRequest, WINHTTP_AUTH_TARGET_SERVER, pGet->dwScheme, pGet->pszUser, pGet->pszPassword,
            NULL);

    dwStatus = Send(hRequest, pGet);
    if (dwStatus == HTTP_STATUS_DENIED && pGet->pszUser != NULL && GiveName(hRequest, pGet))
        dwStatus = Send(hRequest, pGet);
    if (dwStatus == 0)
    {
        dwStatus = GetLastError();
        return dwStatus != 0 ? dwStatus : ERROR_WINHTTP_INVALID_SERVER_RESPONSE;
    }

    pGet->dwStatus = dwStatus;
    TellEnd(hRequest, dwStatus, pGet);
    if (dwStatus != HTTP_STATUS_OK && dwStatus != STATUS_MULTI)
        return dwStatus;
    return pGet->pfnSink != NULL ? PassOn(hRequest, pGet) : ReadAll(hRequest, pGet);
}

DWORD Http_Get(HTTPGET *pGet)
{
    WCHAR szHost[256], szPath[URL_CCH];
    URL_COMPONENTS url;
    HINTERNET hSession, hConnection, hRequest;
    DWORD dwError;

    pGet->pb = NULL;
    pGet->cb = 0;
    if (!Load())
        return ERROR_MOD_NOT_FOUND;

    ZeroMemory(&url, sizeof(url));
    url.dwStructSize = sizeof(url);
    url.lpszHostName = szHost;
    url.dwHostNameLength = ARRAYSIZE(szHost);
    url.lpszUrlPath = szPath;                   /* what comes after a "?" too */
    url.dwUrlPathLength = ARRAYSIZE(szPath);
    if (!s_http.Crack(pGet->pszUrl, 0, 0, &url))
        return GetLastError();

    hSession = GetSession(pGet->pszAgent);
    hConnection = hSession != NULL ? s_http.Connect(hSession, szHost, url.nPort, 0) : NULL;
    hRequest = hConnection != NULL ? s_http.OpenRequest(hConnection, pGet->pszMethod, szPath, NULL, WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES, url.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : NULL;
    dwError = hRequest != NULL ? Ask(hRequest, pGet) : GetLastError();

    if (hRequest != NULL)
        s_http.Close(hRequest);
    if (hConnection != NULL)
        s_http.Close(hConnection);
    return dwError;
}
