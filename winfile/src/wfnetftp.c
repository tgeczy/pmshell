/********************************************************************

   wfnetftp.c

   FTP: see wfnetftp.h.

   The names go to the server and come from it as the bytes they are. WinINet
   leaves them alone in its ANSI functions, but not in the others, which
   take UTF-8 for the code page of this PC.

   A path begins where one is after signing in, which need not be the root.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetftp.h"

#include <shlwapi.h>
#include <wininet.h>

#define TIMEOUT_MS      30000
#define CB_BLOCK        0x10000
#define ASKED_MAX       6
#define PATH_CB         (NETPATH_CCH * 3)
#define E_ANSWER        0x20020000        /* and the answer of the server */
#define E_NOTSHOWN      0x20030000
#define E_NOTTAKEN      0x20040000
#define E_NOROOM        0x20050000
#define FLAGS_FRESH     (INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE)

typedef struct {
   CHAR szHost[256];
   INTERNET_PORT nPort;
   CHAR szPath[PATH_CB];                  /* without the slashes at both ends */
   BOOL bSlash;                           /* there was one at the end */
} ADDRESS;

typedef HINTERNET (WINAPI *OPENPROC)(LPCSTR, DWORD, LPCSTR, LPCSTR, DWORD);
typedef HINTERNET (WINAPI *CONNECTPROC)(HINTERNET, LPCSTR, INTERNET_PORT, LPCSTR, LPCSTR, DWORD, DWORD, DWORD_PTR);
typedef BOOL (WINAPI *SETOPTIONPROC)(HINTERNET, DWORD, LPVOID, DWORD);
typedef BOOL (WINAPI *CLOSEPROC)(HINTERNET);
typedef BOOL (WINAPI *LASTANSWERPROC)(LPDWORD, LPSTR, LPDWORD);
typedef BOOL (WINAPI *SETFOLDERPROC)(HINTERNET, LPCSTR);
typedef HINTERNET (WINAPI *FINDFIRSTPROC)(HINTERNET, LPCSTR, LPWIN32_FIND_DATAA, DWORD, DWORD_PTR);
typedef BOOL (WINAPI *FINDNEXTPROC)(HINTERNET, LPVOID);
typedef BOOL (WINAPI *COMMANDPROC)(HINTERNET, BOOL, DWORD, LPCSTR, DWORD_PTR, HINTERNET *);
typedef HINTERNET (WINAPI *OPENFILEPROC)(HINTERNET, LPCSTR, DWORD, DWORD, DWORD_PTR);
typedef DWORD (WINAPI *FILESIZEPROC)(HINTERNET, LPDWORD);
typedef BOOL (WINAPI *READPROC)(HINTERNET, LPVOID, DWORD, LPDWORD);
typedef BOOL (WINAPI *WRITEPROC)(HINTERNET, LPCVOID, DWORD, LPDWORD);
typedef BOOL (WINAPI *DELETEPROC)(HINTERNET, LPCSTR);

static struct {
   OPENPROC       Open;
   CONNECTPROC    Connect;
   SETOPTIONPROC  SetOption;
   CLOSEPROC      Close;
   LASTANSWERPROC LastAnswer;
   SETFOLDERPROC  SetFolder;
   FINDFIRSTPROC  FindFirst;
   FINDNEXTPROC   FindNext;
   COMMANDPROC    Command;
   OPENFILEPROC   OpenFile;
   FILESIZEPROC   FileSize;
   READPROC       Read;
   WRITEPROC      Write;
   DELETEPROC     Delete;
} s_ftp;

static const LPCSTR c_apszNames[] = {
   "InternetOpenA", "InternetConnectA", "InternetSetOptionA", "InternetCloseHandle", "InternetGetLastResponseInfoA",
   "FtpSetCurrentDirectoryA", "FtpFindFirstFileA", "InternetFindNextFileA", "FtpCommandA", "FtpOpenFileA",
   "FtpGetFileSize", "InternetReadFile", "InternetWriteFile", "FtpDeleteFileA"
};

BOOL
NetFtpIs(LPCWSTR pszPath)
{
   return StrCmpNIW(pszPath, L"ftp://", 6) == 0;
}

static BOOL
Load(VOID)
{
   HMODULE hModule = LoadLibraryW(L"wininet.dll");
   FARPROC *ppfn = (FARPROC *)&s_ftp;
   INT i;

   C_ASSERT(sizeof(s_ftp) == sizeof(c_apszNames));
   for (i = 0; i < (INT)COUNTOF(c_apszNames); i++) {
      ppfn[i] = hModule ? GetProcAddress(hModule, c_apszNames[i]) : NULL;
      if (!ppfn[i])
         return FALSE;
   }
   return TRUE;
}

/* ---- Addresses ---- */

static INT
HexOf(CHAR ch)
{
   if (ch >= '0' && ch <= '9')
      return ch - '0';
   ch |= 0x20;
   return ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : -1;
}

static BOOL
ReadAddress(LPCWSTR pszUrl, ADDRESS *pAddress)
{
   WCHAR szOrigin[NETORIGIN_CCH];
   LPWSTR pszHost, pszPort;
   LPCWSTR pszPath;
   LPSTR psz = pAddress->szPath, pszTo = psz;

   NetWhoOrigin(pszUrl, szOrigin);
   pszPath = pszUrl + lstrlenW(szOrigin);
   while (*pszPath == L'/')
      pszPath++;
   pszHost = StrRChrW(szOrigin + 6, NULL, L'@');
   pszHost = pszHost ? pszHost + 1 : szOrigin + 6;
   pszPort = StrRChrW(pszHost, NULL, L':');
   pAddress->nPort = pszPort ? (INTERNET_PORT)StrToIntW(pszPort + 1) : INTERNET_DEFAULT_FTP_PORT;
   if (pszPort)
      *pszPort = CHAR_NULL;
   if (!WideCharToMultiByte(CP_ACP, 0, pszHost, -1, pAddress->szHost, sizeof(pAddress->szHost), NULL, NULL) ||
      !WideCharToMultiByte(CP_UTF8, 0, pszPath, -1, psz, PATH_CB, NULL, NULL))
      return FALSE;

   while (*psz) {
      if (*psz == '%' && HexOf(psz[1]) >= 0 && HexOf(psz[2]) >= 0) {
         *pszTo = (CHAR)(HexOf(psz[1]) * 16 + HexOf(psz[2]));
         psz += 3;
      }
      else
         *pszTo = *psz++;
      /* The end of a line would end the command, and what follows would be one of its own. */
      if ((BYTE)*pszTo++ < ' ')
         return FALSE;
   }
   *pszTo = '\0';
   pAddress->bSlash = pszTo == pAddress->szPath;
   while (pszTo > pAddress->szPath && pszTo[-1] == '/') {
      *--pszTo = '\0';
      pAddress->bSlash = TRUE;
   }
   return pAddress->szHost[0] != '\0';
}

/* The address of a name in a folder. FALSE if it does not fit. */
static BOOL
WriteAddress(LPCWSTR pszFolder, LPCSTR pszName, LPWSTR pszOut)
{
   INT i = lstrlenW(pszFolder);

   lstrcpynW(pszOut, pszFolder, NETPATH_CCH);
   for (; *pszName; pszName++) {
      if (i >= NETPATH_CCH - 5)
         return FALSE;
      if (IsCharAlphaNumericA(*pszName) && (BYTE)*pszName < 128)
         pszOut[i++] = *pszName;
      else if (StrChrA("-_.~!$'()+,;=@", *pszName))
         pszOut[i++] = *pszName;
      else {
         wnsprintfW(pszOut + i, 4, L"%%%02X", (BYTE)*pszName);
         i += 3;
      }
   }
   pszOut[i] = CHAR_NULL;
   return TRUE;
}

/* ---- The connection ---- */

/* The number that the last line of the answer begins with: "550 Permission denied." 0 if there is none. In pcb comes the
   number behind it, as in "213 4711". */
static INT
LastAnswer(LONGLONG *pcb)
{
   CHAR szAnswer[2048];
   DWORD dw, cb = sizeof(szAnswer) - 1;
   LPCSTR psz = szAnswer;
   INT n = 0;

   ZeroMemory(szAnswer, sizeof(szAnswer));
   if (!s_ftp.LastAnswer(&dw, szAnswer, &cb))
      return 0;
   while (psz && *psz) {
      if (StrToIntA(psz) >= 100 && StrToIntA(psz) < 600 && (psz[3] == ' ' || psz[3] == '\r')) {
         n = StrToIntA(psz);
         if (pcb && !StrToInt64ExA(psz + 3 + StrSpnA(psz + 3, " "), STIF_DEFAULT, pcb))
            *pcb = 0;
      }
      psz = StrChrA(psz, '\n');
      if (psz)
         psz++;
   }
   return n;
}

static DWORD
LastProblem(VOID)
{
   DWORD dwError = GetLastError();
   INT n;

   if (dwError == ERROR_INTERNET_LOGIN_FAILURE || dwError == ERROR_INTERNET_INCORRECT_PASSWORD ||
      dwError == ERROR_INTERNET_INCORRECT_USER_NAME)
      return E_ANSWER | 530;
   if (dwError == ERROR_INTERNET_EXTENDED_ERROR && (n = LastAnswer(NULL)) >= 400)
      return E_ANSWER | n;
   return dwError ? dwError : ERROR_INTERNET_EXTENDED_ERROR;
}

static HINTERNET
GetSession(VOID)
{
   static HINTERNET s_hSession;
   DWORD dwTimeout = TIMEOUT_MS, dwOnce = 1;

   if (!s_hSession) {
      s_hSession = s_ftp.Open("PMShell", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
      s_ftp.SetOption(s_hSession, INTERNET_OPTION_CONNECT_TIMEOUT, &dwTimeout, sizeof(dwTimeout));
      s_ftp.SetOption(s_hSession, INTERNET_OPTION_RECEIVE_TIMEOUT, &dwTimeout, sizeof(dwTimeout));
      s_ftp.SetOption(s_hSession, INTERNET_OPTION_DATA_RECEIVE_TIMEOUT, &dwTimeout, sizeof(dwTimeout));
      s_ftp.SetOption(s_hSession, INTERNET_OPTION_CONNECT_RETRIES, &dwOnce, sizeof(dwOnce));
   }
   return s_hSession;
}

/* Signed in, or an error. */
static DWORD
Connect(const NETWAITER *pWaiter, LPCWSTR pszUrl, const ADDRESS *pAddress, HINTERNET *ph)
{
   WCHAR szOrigin[NETORIGIN_CCH];
   CHAR szUser[512], szPassword[512];
   LPCWSTR pszUser, pszPassword;
   DWORD dwError = ERROR_CANCELLED;
   BOOL bKnown, bAsked = FALSE;
   INT i;

   NetWhoOrigin(pszUrl, szOrigin);
   for (i = 0; i < ASKED_MAX && NetWaits(pWaiter); i++) {
      bKnown = NetWhoKnown(szOrigin, &pszUser, &pszPassword);
      if (bKnown || !StrChrW(szOrigin, L'@')) {
         lstrcpynA(szUser, "anonymous", sizeof(szUser));
         lstrcpynA(szPassword, "guest@", sizeof(szPassword));
         if (bKnown && (!WideCharToMultiByte(CP_UTF8, 0, pszUser, -1, szUser, sizeof(szUser), NULL, NULL) ||
            !WideCharToMultiByte(CP_UTF8, 0, pszPassword, -1, szPassword, sizeof(szPassword), NULL, NULL)))
            return ERROR_INVALID_PASSWORD;
         *ph = s_ftp.Connect(GetSession(), pAddress->szHost, pAddress->nPort, szUser, szPassword, INTERNET_SERVICE_FTP,
            INTERNET_FLAG_PASSIVE, 0);
         dwError = *ph ? NO_ERROR : LastProblem();
         SecureZeroMemory(szPassword, sizeof(szPassword));
         if (bAsked && (*ph || dwError == (E_ANSWER | 530)))
            NetWhoConfirm(szOrigin, *ph != NULL);
         if (dwError != (E_ANSWER | 530) || !NetWaits(pWaiter))
            break;
      }
      dwError = NetWhoAsk(pWaiter->hwnd, szOrigin, bKnown);
      if (dwError == ERROR_CALL_NOT_IMPLEMENTED)
         dwError = E_ANSWER | 530;
      if (dwError)
         break;
      bAsked = TRUE;
   }
   return dwError;
}

/* ---- Lists ---- */

static BOOL
ReadEntry(LPCWSTR pszFolder, const WIN32_FIND_DATAA *pfd, NETENTRY *pEntry)
{
   LPCSTR pszName = pfd->cFileName;

   ZeroMemory(pEntry, sizeof(*pEntry));
   if (!lstrcmpA(pszName, ".") || !lstrcmpA(pszName, "..") || !*pszName || StrPBrkA(pszName, "/\\\r\n") ||
      !WriteAddress(pszFolder, pszName, pEntry->szUrl))
      return FALSE;
   /* A link has no attributes at all, and where it leads is not told. Folders seldom have a dot in their names. */
   pEntry->bFolder = (pfd->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
      (!pfd->dwFileAttributes && !StrChrA(pszName, '.'));
   NetIndexName(pEntry->szUrl, pEntry->szName, COUNTOF(pEntry->szName));
   if (pEntry->bFolder)
      StrCatBuffW(pEntry->szUrl, L"/", COUNTOF(pEntry->szUrl));
   NetIndexAbout(pEntry, ((LONGLONG)pfd->nFileSizeHigh << 32) | pfd->nFileSizeLow, &pfd->ftLastWriteTime);
   return pEntry->szName[0] != CHAR_NULL;
}

static DWORD
ReadFolder(HINTERNET hServer, LPCWSTR pszFolder, NETENTRY **ppEntries, INT *pc)
{
   WIN32_FIND_DATAA fd;
   HINTERNET hFind = s_ftp.FindFirst(hServer, NULL, &fd, FLAGS_FRESH, 0);
   NETENTRY *pEntries = NULL;
   DWORD dwError = NO_ERROR;
   INT c = 0, cRoom = 0;

   if (!hFind) {
      dwError = LastProblem();
      return dwError == ERROR_NO_MORE_FILES ? NO_ERROR : dwError >= E_ANSWER ? E_NOTSHOWN : dwError;
   }
   while (NetIndexRoom(&pEntries, c, &cRoom)) {
      if (ReadEntry(pszFolder, &fd, &pEntries[c]))
         c++;
      if (!s_ftp.FindNext(hFind, &fd)) {
         dwError = GetLastError();
         if (dwError == ERROR_NO_MORE_FILES)
            dwError = NO_ERROR;
         break;
      }
   }
   s_ftp.Close(hFind);
   if (!pEntries)
      return ERROR_NOT_ENOUGH_MEMORY;
   if (dwError) {
      LocalFree(pEntries);
      return dwError;
   }
   NetIndexSort(pEntries, c);
   *ppEntries = pEntries;
   *pc = c;
   return NO_ERROR;
}

/* FALSE if there is no such file, or the server does not say. */
static BOOL
SizeOf(HINTERNET hServer, LPCSTR pszPath, LONGLONG *pcb)
{
   CHAR szCommand[PATH_CB + 8];
   HINTERNET h;

   *pcb = 0;
   s_ftp.Command(hServer, FALSE, FTP_TRANSFER_TYPE_BINARY, "TYPE I", 0, &h);
   wnsprintfA(szCommand, sizeof(szCommand), "SIZE %s", pszPath);
   return s_ftp.Command(hServer, FALSE, FTP_TRANSFER_TYPE_BINARY, szCommand, 0, &h) && LastAnswer(pcb) == 213;
}

/* The address of a file: a list with nothing but that. FALSE if there is no such file. */
static BOOL
ReadFileLine(HINTERNET hServer, LPCWSTR pszUrl, LPCSTR pszPath, NETENTRY **ppEntries, INT *pc)
{
   LONGLONG cb;

   if (!SizeOf(hServer, pszPath, &cb) || (*ppEntries = LocalAlloc(LPTR, sizeof(NETENTRY))) == NULL)
      return FALSE;
   lstrcpynW((*ppEntries)->szUrl, pszUrl, NETPATH_CCH);
   NetIndexName(pszUrl, (*ppEntries)->szName, NETTITLE_CCH);
   NetIndexAbout(*ppEntries, cb, NULL);
   *pc = 1;
   return TRUE;
}

DWORD
NetFtpList(const NETWAITER *pWaiter, LPWSTR pszUrl, NETENTRY **ppEntries, INT *pc)
{
   ADDRESS address;
   HINTERNET hServer = NULL;
   DWORD dwError;

   *ppEntries = NULL;
   *pc = 0;
   if (!Load())
      return ERROR_MOD_NOT_FOUND;
   if (!ReadAddress(pszUrl, &address))
      return ERROR_BAD_PATHNAME;
   dwError = Connect(pWaiter, pszUrl, &address, &hServer);
   if (dwError)
      return dwError;

   if (!address.szPath[0] || s_ftp.SetFolder(hServer, address.szPath)) {
      if (pszUrl[lstrlenW(pszUrl) - 1] != L'/')
         StrCatBuffW(pszUrl, L"/", NETPATH_CCH);
      dwError = ReadFolder(hServer, pszUrl, ppEntries, pc);
   }
   else {
      dwError = LastProblem();
      if (!address.bSlash && ReadFileLine(hServer, pszUrl, address.szPath, ppEntries, pc))
         dwError = NO_ERROR;
   }
   s_ftp.Close(hServer);
   return dwError;
}

/* ---- Files ---- */

static DWORD
ReadAll(HINTERNET hFile, HTTPSINK pfnSink, VOID *pvSink)
{
   BYTE *pb = LocalAlloc(LMEM_FIXED, CB_BLOCK);
   DWORD cb, cbHigh = 0, cbLow, dwError = NO_ERROR;
   ULONGLONG cbAll;

   if (!pb)
      return ERROR_NOT_ENOUGH_MEMORY;
   cbLow = s_ftp.FileSize(hFile, &cbHigh);
   cbAll = cbLow == INVALID_FILE_SIZE ? 0 : ((ULONGLONG)cbHigh << 32) | cbLow;
   for (;;) {
      if (!s_ftp.Read(hFile, pb, CB_BLOCK, &cb)) {
         dwError = LastProblem();
         break;
      }
      if (!cb)
         break;
      dwError = pfnSink(pvSink, pb, cb, cbAll);
      if (dwError)
         break;
   }
   LocalFree(pb);
   return dwError;
}

DWORD
NetFtpGet(const NETWAITER *pWaiter, LPCWSTR pszUrl, HTTPSINK pfnSink, VOID *pvSink)
{
   ADDRESS address;
   HINTERNET hServer = NULL, hFile;
   DWORD dwError;

   if (!Load())
      return ERROR_MOD_NOT_FOUND;
   if (!ReadAddress(pszUrl, &address))
      return ERROR_BAD_PATHNAME;
   dwError = Connect(pWaiter, pszUrl, &address, &hServer);
   if (dwError)
      return dwError;
   hFile = s_ftp.OpenFile(hServer, address.szPath, GENERIC_READ, FTP_TRANSFER_TYPE_BINARY | FLAGS_FRESH, 0);
   dwError = hFile ? ReadAll(hFile, pfnSink, pvSink) : LastProblem();
   if (hFile)
      s_ftp.Close(hFile);
   s_ftp.Close(hServer);
   return dwError;
}

static DWORD
WriteAll(HINTERNET hFile, NETSOURCE pfnSource, VOID *pvSource, LONGLONG *pcbAll)
{
   BYTE *pb = LocalAlloc(LMEM_FIXED, CB_BLOCK);
   DWORD cb, cbWritten, dwError;

   if (!pb)
      return ERROR_NOT_ENOUGH_MEMORY;
   while ((dwError = pfnSource(pvSource, pb, CB_BLOCK, &cb)) == NO_ERROR && cb) {
      if (!s_ftp.Write(hFile, pb, cb, &cbWritten) || cbWritten != cb) {
         dwError = LastProblem();
         break;
      }
      *pcbAll += cb;
   }
   LocalFree(pb);
   return dwError;
}

/* The numbers say something else here than when a file is asked for. */
static DWORD
PutProblem(DWORD dwError)
{
   if ((dwError & 0xFFFF0000) != E_ANSWER)
      return dwError;
   switch (dwError & 0xFFFF) {
   case 452:
   case 552:
      return E_NOROOM;
   case 500:
   case 502:
   case 530:
   case 532:
   case 550:
   case 553:
      return E_NOTTAKEN;
   }
   return dwError;
}

/* Only when the file is closed does the server say whether it has all of it. */
static DWORD
PutFile(HINTERNET hServer, LPCSTR pszPath, NETSOURCE pfnSource, VOID *pvSource)
{
   HINTERNET hFile = s_ftp.OpenFile(hServer, pszPath, GENERIC_WRITE, FTP_TRANSFER_TYPE_BINARY, 0);
   LONGLONG cb = 0, cbThere;
   DWORD dwError;
   INT n;

   if (!hFile)
      return LastProblem();
   dwError = WriteAll(hFile, pfnSource, pvSource, &cb);
   if (!s_ftp.Close(hFile) && !dwError)
      dwError = LastProblem();
   n = LastAnswer(NULL);
   if (dwError != ERROR_CANCELLED && n >= 400)
      dwError = E_ANSWER | n;
   if (!dwError && SizeOf(hServer, pszPath, &cbThere) && cbThere != cb)
      dwError = ERROR_WRITE_FAULT;
   if (dwError)
      s_ftp.Delete(hServer, pszPath);
   return dwError;
}

DWORD
NetFtpPut(const NETWAITER *pWaiter, LPCWSTR pszFolder, LPCWSTR pszName, NETSOURCE pfnSource, VOID *pvSource,
   LPWSTR pszUrl)
{
   ADDRESS address;
   CHAR szName[MAX_PATH * 3];
   HINTERNET hServer = NULL;
   DWORD dwError;

   if (!Load())
      return ERROR_MOD_NOT_FOUND;
   if (!ReadAddress(pszFolder, &address) || !WideCharToMultiByte(CP_UTF8, 0, pszName, -1, szName, sizeof(szName), NULL,
      NULL) || !WriteAddress(pszFolder, szName, pszUrl) ||
      lstrlenA(address.szPath) + lstrlenA(szName) + 2 > (INT)sizeof(address.szPath))
      return ERROR_BAD_PATHNAME;
   if (address.szPath[0])
      StrCatBuffA(address.szPath, "/", sizeof(address.szPath));
   StrCatBuffA(address.szPath, szName, sizeof(address.szPath));

   dwError = Connect(pWaiter, pszFolder, &address, &hServer);
   if (dwError)
      return dwError;
   dwError = PutProblem(PutFile(hServer, address.szPath, pfnSource, pvSource));
   s_ftp.Close(hServer);
   return dwError;
}

BOOL
NetFtpError(DWORD dwError, LPWSTR pszText, INT cch)
{
   WCHAR szFormat[256];
   UINT ids = IDS_NET_HTTPERROR;

   if (dwError == E_NOTSHOWN)
      ids = IDS_NET_NOTSHOWN;
   else if (dwError == E_NOTTAKEN)
      ids = IDS_NET_NOTTAKEN;
   else if (dwError == E_NOROOM)
      ids = IDS_NET_NOROOM;
   else if ((dwError & 0xFFFF0000) != E_ANSWER)
      return FALSE;
   else if ((dwError & 0xFFFF) == 530)
      ids = IDS_NET_NOTALLOWED;
   else if ((dwError & 0xFFFF) == 550)
      ids = IDS_NET_NOTGIVEN;
   if (!LoadString(hAppInstance, ids, szFormat, COUNTOF(szFormat)))
      return FALSE;
   wnsprintfW(pszText, cch, szFormat, dwError & 0xFFFF);
   return TRUE;
}
