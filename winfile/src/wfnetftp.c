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
#include "wfnetftplist.h"
#include "wfnetline.h"
#include "wfnettrust.h"

#include <shlwapi.h>

#define PORT_FTP        21
#define PORT_FTPS       990               /* encrypted from the first word on */
#define CB_BLOCK        0x8000
#define LIST_MAX        (8 * 1024 * 1024)
#define ASKED_MAX       12
#define PATH_CB         (NETPATH_CCH * 3)
#define ANSWER_CB       512
#define E_ANSWER        0x20020000        /* and the answer of the server */
#define E_NOTSHOWN      0x20030000
#define E_NOTSECURE     0x20060000

typedef struct {
   WCHAR szName[256];
   CHAR szHost[256];
   WORD nPort;                            /* 0 if the address has none */
   BOOL bMust;                            /* "ftps://": never without encryption */
   CHAR szPath[PATH_CB];                  /* without the slashes at both ends */
   BOOL bSlash;                           /* there was one at the end */
} ADDRESS;

/* A server we talk to. */
typedef struct {
   const NETWAITER *pWaiter;
   const ADDRESS *pAddress;
   NETLINE *pLine;
   WORD nPort;
   BOOL bSecure;
   INT nAnswer;                           /* the number of the last answer, */
   CHAR szAnswer[ANSWER_CB];              /* and its last line */
   BOOL bOwed;                            /* there is one more to come, when the files have gone over */
   BOOL bRefused, bBegun;                 /* the server did not take the last command about files, or it did */
   BOOL bBinary;
   BYTE ab[1024];
   DWORD cb, i;
} FTP;

BOOL
NetFtpIsSecure(LPCWSTR pszPath)
{
   return StrCmpNIW(pszPath, L"ftps://", 7) == 0;
}

BOOL
NetFtpIs(LPCWSTR pszPath)
{
   return StrCmpNIW(pszPath, L"ftp://", 6) == 0 || NetFtpIsSecure(pszPath);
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
   INT cchScheme = NetFtpIsSecure(pszUrl) ? 7 : 6;
   LPCWSTR pszPath;
   LPSTR psz = pAddress->szPath, pszTo = psz;

   NetWhoOrigin(pszUrl, szOrigin);
   pszPath = pszUrl + lstrlenW(szOrigin);
   while (*pszPath == L'/')
      pszPath++;
   pszHost = StrRChrW(szOrigin + cchScheme, NULL, L'@');
   pszHost = pszHost ? pszHost + 1 : szOrigin + cchScheme;
   pszPort = StrRChrW(pszHost, NULL, L':');
   pAddress->nPort = pszPort ? (WORD)StrToIntW(pszPort + 1) : 0;
   pAddress->bMust = NetFtpIsSecure(pszUrl);
   if (pszPort)
      *pszPort = CHAR_NULL;
   lstrcpynW(pAddress->szName, pszHost, COUNTOF(pAddress->szName));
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

/* ---- Talking ---- */

/* What does not fit is dropped. */
static DWORD
ReadAnswerLine(FTP *pFtp)
{
   DWORD dwError, c = 0;
   CHAR ch;

   for (;;) {
      if (pFtp->i >= pFtp->cb) {
         pFtp->i = 0;
         dwError = NetLineRead(pFtp->pLine, pFtp->ab, sizeof(pFtp->ab), &pFtp->cb);
         if (dwError)
            return dwError;
         if (!pFtp->cb)
            return WSAECONNRESET;
      }
      ch = (CHAR)pFtp->ab[pFtp->i++];
      if (ch == '\n')
         break;
      if (ch != '\r' && c < ANSWER_CB - 1)
         pFtp->szAnswer[c++] = ch;
   }
   pFtp->szAnswer[c] = '\0';
   return NO_ERROR;
}

/* "230-Welcome" goes on until a line begins with "230 ". */
static DWORD
ReadAnswer(FTP *pFtp)
{
   DWORD dwError;
   INT n, nFirst = 0, cLines = 0;

   for (;;) {
      dwError = ReadAnswerLine(pFtp);
      if (dwError)
         return dwError;
      n = StrSpnA(pFtp->szAnswer, "0123456789") == 3 && pFtp->szAnswer[0] >= '1' && pFtp->szAnswer[0] <= '5' ?
         StrToIntA(pFtp->szAnswer) : 0;
      if (!nFirst)
         nFirst = n;
      if (n >= 100 && n == nFirst && pFtp->szAnswer[3] != '-')
         break;
      if (!nFirst || ++cLines > 5000)
         return ERROR_INVALID_DATA;       /* whoever this is does not speak FTP */
   }
   pFtp->nAnswer = n;
   return n >= 400 ? E_ANSWER | n : NO_ERROR;
}

static DWORD
Do(FTP *pFtp, LPCSTR pszCommand, LPCSTR pszArgument)
{
   CHAR sz[PATH_CB + 16];
   DWORD dwError;

   lstrcpynA(sz, pszCommand, sizeof(sz));
   if (pszArgument) {
      StrCatBuffA(sz, " ", sizeof(sz));
      StrCatBuffA(sz, pszArgument, sizeof(sz) - 2);
   }
   StrCatBuffA(sz, "\r\n", sizeof(sz));
   dwError = NetLineWrite(pFtp->pLine, (const BYTE *)sz, lstrlenA(sz));
   SecureZeroMemory(sz, sizeof(sz));
   return dwError ? dwError : ReadAnswer(pFtp);
}

static BOOL
IsAnswer(DWORD dwError)
{
   return (dwError & 0xFFFF0000) == E_ANSWER;
}

/* ---- Going in ---- */

static VOID
Leave(FTP *pFtp)
{
   if (pFtp->pLine) {
      if (!pFtp->pWaiter || NetWaits(pFtp->pWaiter))
         NetLineWrite(pFtp->pLine, (const BYTE *)"QUIT\r\n", 6);
      NetLineClose(pFtp->pLine, FALSE);
   }
   pFtp->pLine = NULL;
}

static DWORD
Secure(FTP *pFtp)
{
   DWORD dwError = NetLineSecure(pFtp->pLine, pFtp->pAddress->szHost);

   pFtp->bSecure = !dwError;
   return dwError;
}

static DWORD
Greet(FTP *pFtp, WORD nPort, BOOL bPlain)
{
   DWORD dwError;

   pFtp->bSecure = FALSE;
   pFtp->cb = pFtp->i = 0;
   pFtp->nPort = nPort;
   dwError = NetLineOpen(pFtp->pWaiter, pFtp->pAddress->szHost, nPort, NULL, &pFtp->pLine);
   if (!dwError && nPort == PORT_FTPS)
      dwError = Secure(pFtp);
   if (!dwError)
      do
         dwError = ReadAnswer(pFtp);
      while (!dwError && pFtp->nAnswer < 200);        /* "120 Ready in 2 minutes" */
   if (dwError || pFtp->bSecure || bPlain)
      return dwError;

   dwError = Do(pFtp, "AUTH TLS", NULL);
   if (IsAnswer(dwError))
      return pFtp->pAddress->bMust ? E_NOTSECURE : NO_ERROR;
   if (dwError)
      return dwError;
   pFtp->cb = pFtp->i = 0;                /* nothing said in the open counts from here on */
   return Secure(pFtp);
}

/* Every server is asked for encryption. One that has none, or none that this Windows can do, is gone into without it,
   unless the address is "ftps://". */
static DWORD
Open(FTP *pFtp)
{
   const ADDRESS *pAddress = pFtp->pAddress;
   DWORD dwError = Greet(pFtp, pAddress->nPort ? pAddress->nPort : PORT_FTP, FALSE), dwFirst = dwError;
   BOOL bTalked = pFtp->pLine != NULL;

   if (!dwError || dwError == ERROR_CANCELLED)
      return dwError;
   Leave(pFtp);
   if (!pAddress->bMust && bTalked)
      dwError = Greet(pFtp, pAddress->nPort ? pAddress->nPort : PORT_FTP, TRUE);
   else if (pAddress->bMust && !pAddress->nPort && !bTalked)
      dwError = Greet(pFtp, PORT_FTPS, FALSE);
   else
      return dwError;
   return dwError ? dwFirst : NO_ERROR;
}

static DWORD
SignIn(FTP *pFtp, LPCWSTR pszUser, LPCWSTR pszPassword)
{
   CHAR szUser[512] = "anonymous", szPassword[512] = "guest@";
   DWORD dwError;

   if (pszUser && (!WideCharToMultiByte(CP_UTF8, 0, pszUser, -1, szUser, sizeof(szUser), NULL, NULL) ||
      !WideCharToMultiByte(CP_UTF8, 0, pszPassword, -1, szPassword, sizeof(szPassword), NULL, NULL) ||
      StrPBrkA(szUser, "\r\n") || StrPBrkA(szPassword, "\r\n")))
      return ERROR_INVALID_PASSWORD;
   dwError = Do(pFtp, "USER", szUser);
   if (!dwError && pFtp->nAnswer >= 300)
      dwError = Do(pFtp, "PASS", szPassword);
   SecureZeroMemory(szPassword, sizeof(szPassword));
   if (dwError || !pFtp->bSecure)
      return dwError;

   /* The files are to be encrypted as well. */
   dwError = Do(pFtp, "PBSZ", "0");
   if (!dwError)
      dwError = Do(pFtp, "PROT", "P");
   return dwError;
}

/* Signed in, or an error. */
static DWORD
Connect(FTP *pFtp, const NETWAITER *pWaiter, LPCWSTR pszUrl, const ADDRESS *pAddress)
{
   WCHAR szOrigin[NETORIGIN_CCH];
   NETWHO who;
   DWORD dwError = ERROR_CANCELLED;
   BOOL bKnown, bName, bSecure, bAsked = FALSE, bAskedTrust;
   INT i;

   ZeroMemory(pFtp, sizeof(*pFtp));
   pFtp->pWaiter = pWaiter;
   pFtp->pAddress = pAddress;
   NetWhoOrigin(pszUrl, szOrigin);
   bName = StrChrW(szOrigin, L'@') != NULL;
   for (i = 0; i < ASKED_MAX && NetWaits(pWaiter); i++) {
      dwError = Open(pFtp);
      if (dwError)
         break;
      bKnown = NetWhoKnown(szOrigin, &who);
      bName |= bKnown;
      if (bName) {
         dwError = NetTrustCheck(pWaiter, pAddress->szName, pFtp->nPort, pFtp->bSecure ? pFtp->pLine : NULL,
            &bAskedTrust);
         if (dwError)
            break;
         if (bAskedTrust) {               /* the server may not have waited for so long */
            Leave(pFtp);
            continue;
         }
      }
      if (!bName || bKnown) {
         dwError = SignIn(pFtp, bKnown ? who.szUser : NULL, who.szPassword);
         if (bAsked && (!dwError || dwError == (E_ANSWER | 530))) {
            NetWhoConfirm(szOrigin, &who, !dwError);
            bAsked = FALSE;
         }
         if (dwError != (E_ANSWER | 530))
            break;
         if (!bName) {
            bName = TRUE;
            Leave(pFtp);
            continue;
         }
      }
      bSecure = pFtp->bSecure;
      Leave(pFtp);
      if (!NetWaits(pWaiter))
         break;
      dwError = NetWhoAsk(pWaiter->hwnd, szOrigin, bKnown, bSecure);
      if (dwError)
         break;
      bAsked = TRUE;
   }
   NetWhoWipe(&who);
   if (!dwError && !pFtp->pLine)
      dwError = ERROR_CANCELLED;
   if (!dwError) {
      /* What it says to these two does not matter. */
      dwError = Do(pFtp, "OPTS UTF8 ON", NULL);
      if (!dwError || IsAnswer(dwError))
         dwError = Do(pFtp, "TYPE I", NULL);
      pFtp->bBinary = !dwError;
      if (IsAnswer(dwError))
         dwError = NO_ERROR;
   }
   if (dwError)
      Leave(pFtp);
   return dwError;
}

/* ---- The second line, for lists and files ---- */

/* "227 Entering Passive Mode (10,0,0,5,195,80)". The address in it is often one from behind a router, so only the port
   counts. */
static WORD
ReadPassivePort(LPCSTR psz)
{
   INT an[6], i;

   for (psz += 3; *psz && !(*psz >= '0' && *psz <= '9'); psz++)
      ;
   for (i = 0; i < 6; i++) {
      an[i] = StrToIntA(psz);
      psz += StrSpnA(psz, "0123456789");
      if (i < 5 && *psz++ != ',')
         return 0;
   }
   return an[4] >= 0 && an[4] < 256 && an[5] >= 0 && an[5] < 256 ? (WORD)(an[4] * 256 + an[5]) : 0;
}

/* "229 Entering Extended Passive Mode (|||50000|)" */
static WORD
ReadExtendedPort(LPCSTR psz)
{
   psz = StrStrA(psz, "(|||");
   return psz ? (WORD)StrToIntA(psz + 4) : 0;
}

/* PASV has no room for an address of IPv6, and the server of GNU hangs up when it is asked for it there. */
static DWORD
AskForPort(FTP *pFtp, WORD *pnPort)
{
   DWORD dwError = E_ANSWER;

   *pnPort = 0;
   if (!NetLineIsSix(pFtp->pLine) && (dwError = Do(pFtp, "PASV", NULL)) == NO_ERROR)
      *pnPort = ReadPassivePort(pFtp->szAnswer);
   if (IsAnswer(dwError) && (dwError = Do(pFtp, "EPSV", NULL)) == NO_ERROR)
      *pnPort = ReadExtendedPort(pFtp->szAnswer);
   return dwError || *pnPort ? dwError : ERROR_INVALID_DATA;
}

/* Only now does the server say whether it all went well. dwError is what went wrong before, or 0. If that was with a
   file on this PC (bOurs), it counts more than what the server says to it. */
static DWORD
CloseData(FTP *pFtp, NETLINE *pData, DWORD dwError, BOOL bOurs, BOOL bSent)
{
   DWORD dwSaid = NO_ERROR;

   NetLineClose(pData, bSent && !dwError);
   if (dwError == ERROR_CANCELLED)
      return dwError;
   if (pFtp->bOwed)
      dwSaid = ReadAnswer(pFtp);
   pFtp->bOwed = FALSE;
   return dwError && (bOurs || !IsAnswer(dwSaid)) ? dwError : dwSaid;
}

/* Says the command, and opens the line on which its files go. */
static DWORD
OpenData(FTP *pFtp, LPCSTR pszCommand, LPCSTR pszArgument, NETLINE **ppData)
{
   WORD nPort;
   DWORD dwError = AskForPort(pFtp, &nPort);

   *ppData = NULL;
   pFtp->bOwed = pFtp->bRefused = pFtp->bBegun = FALSE;
   if (!dwError)
      dwError = NetLineOpen(pFtp->pWaiter, NULL, nPort, pFtp->pLine, ppData);
   if (!dwError) {
      dwError = Do(pFtp, pszCommand, pszArgument);
      pFtp->bRefused = IsAnswer(dwError);
      pFtp->bBegun = !dwError;
      pFtp->bOwed = !dwError && pFtp->nAnswer < 200;
   }
   /* An empty list may be done already, without anything on the second line. */
   if (!dwError && pFtp->bSecure && pFtp->bOwed) {
      dwError = NetLineSecure(*ppData, pFtp->pAddress->szHost);
      if (!dwError && !NetLineIsSameServer(pFtp->pLine, *ppData))
         dwError = (DWORD)SEC_E_CERT_UNKNOWN;
      if (dwError) {
         dwError = CloseData(pFtp, *ppData, dwError, FALSE, FALSE);     /* the server may say why */
         *ppData = NULL;
      }
   }
   if (dwError) {
      NetLineClose(*ppData, FALSE);
      *ppData = NULL;
   }
   return dwError;
}

/* ---- Lists ---- */

static BOOL
ReadEntry(LPCWSTR pszFolder, LPSTR psz, BOOL bFacts, NETENTRY *pEntry)
{
   NETFTPLINE line;

   ZeroMemory(pEntry, sizeof(*pEntry));
   if (!(bFacts ? NetFtpReadFacts(psz, &line) : NetFtpReadLine(psz, &line)) ||
      !lstrcmpA(line.pszName, ".") || !lstrcmpA(line.pszName, "..") || StrPBrkA(line.pszName, "/\\") ||
      !NetIndexAddress(pszFolder, line.pszName, pEntry->szUrl))
      return FALSE;
   pEntry->bFolder = line.bFolder;
   NetIndexName(pEntry->szUrl, pEntry->szName, COUNTOF(pEntry->szName));
   if (pEntry->bFolder)
      StrCatBuffW(pEntry->szUrl, L"/", COUNTOF(pEntry->szUrl));
   NetIndexAbout(pEntry, line.cb, &line.ft);
   return pEntry->szName[0] != CHAR_NULL;
}

/* All of it, with a zero behind, to be LocalFree'd. */
static DWORD
ReadText(NETLINE *pData, LPSTR *ppsz)
{
   LPSTR psz = LocalAlloc(LMEM_FIXED, CB_BLOCK + 1), pszNew;
   DWORD cb = 0, cbRoom = CB_BLOCK, cbNow, dwError = psz ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;

   while (!dwError) {
      dwError = NetLineRead(pData, (BYTE *)psz + cb, cbRoom - cb, &cbNow);
      if (dwError || !cbNow)
         break;
      cb += cbNow;
      if (cb == cbRoom) {
         pszNew = cbRoom < LIST_MAX ? LocalAlloc(LMEM_FIXED, cbRoom * 2 + 1) : NULL;
         if (!pszNew)
            dwError = ERROR_NOT_ENOUGH_MEMORY;
         else {
            CopyMemory(pszNew, psz, cb);
            LocalFree(psz);
            psz = pszNew;
            cbRoom *= 2;
         }
      }
   }
   if (dwError) {
      LocalFree(psz);
      psz = NULL;
   }
   else
      psz[cb] = '\0';
   *ppsz = psz;
   return dwError;
}

static DWORD
ReadFolder(FTP *pFtp, LPCWSTR pszFolder, NETENTRY **ppEntries, INT *pc)
{
   NETLINE *pData = NULL;
   LPSTR pszText = NULL, psz, pszNext;
   BOOL bFacts = TRUE;
   DWORD dwError = OpenData(pFtp, "MLSD", NULL, &pData);
   INT cRoom = 0;

   if (IsAnswer(dwError) && pFtp->bRefused) {
      bFacts = FALSE;
      dwError = OpenData(pFtp, "LIST", NULL, &pData);
   }
   if (dwError)
      return pFtp->bRefused && (dwError & 0xFFFF) >= 500 ? E_NOTSHOWN : dwError;
   if (pFtp->bOwed)
      dwError = ReadText(pData, &pszText);
   dwError = CloseData(pFtp, pData, dwError, FALSE, FALSE);
   for (psz = pszText; !dwError && psz && *psz; psz = pszNext) {
      pszNext = psz + StrCSpnA(psz, "\r\n");
      while (*pszNext == '\r' || *pszNext == '\n')
         *pszNext++ = '\0';
      if (!*psz)
         continue;
      if (!NetIndexRoom(ppEntries, *pc, &cRoom))
         dwError = ERROR_NOT_ENOUGH_MEMORY;
      else if (ReadEntry(pszFolder, psz, bFacts, &(*ppEntries)[*pc]))
         (*pc)++;
   }
   LocalFree(pszText);
   if (dwError) {
      LocalFree(*ppEntries);
      *ppEntries = NULL;
      *pc = 0;
   }
   else
      NetIndexSort(*ppEntries, *pc);
   return dwError;
}

/* *pcb is -1 if there is no such file, or the server does not say. An error only if there was no answer at all: one that
   comes later would be taken for that to the next command. */
static DWORD
SizeOf(FTP *pFtp, LPCSTR pszPath, LONGLONG *pcb)
{
   DWORD dwError = Do(pFtp, "SIZE", pszPath);

   if (dwError || pFtp->nAnswer != 213 || !StrToInt64ExA(pFtp->szAnswer + 4, STIF_DEFAULT, pcb))
      *pcb = -1;
   return IsAnswer(dwError) ? NO_ERROR : dwError;
}

/* The address of a file: a list with nothing but that. FALSE if there is no such file. */
static BOOL
ReadFileLine(FTP *pFtp, LPCWSTR pszUrl, LPCSTR pszPath, NETENTRY **ppEntries, INT *pc)
{
   LONGLONG cb;

   if (SizeOf(pFtp, pszPath, &cb) || cb < 0 || (*ppEntries = LocalAlloc(LPTR, sizeof(NETENTRY))) == NULL)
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
   FTP ftp;
   DWORD dwError;

   *ppEntries = NULL;
   *pc = 0;
   if (!ReadAddress(pszUrl, &address))
      return ERROR_BAD_PATHNAME;
   dwError = Connect(&ftp, pWaiter, pszUrl, &address);
   if (dwError)
      return dwError;

   dwError = address.szPath[0] ? Do(&ftp, "CWD", address.szPath) : NO_ERROR;
   if (!dwError) {
      if (pszUrl[lstrlenW(pszUrl) - 1] != L'/')
         StrCatBuffW(pszUrl, L"/", NETPATH_CCH);
      dwError = ReadFolder(&ftp, pszUrl, ppEntries, pc);
   }
   else if (IsAnswer(dwError) && !address.bSlash && ReadFileLine(&ftp, pszUrl, address.szPath, ppEntries, pc))
      dwError = NO_ERROR;
   Leave(&ftp);
   return dwError;
}

/* ---- Files ---- */

static DWORD
GetFile(FTP *pFtp, LPCSTR pszPath, HTTPSINK pfnSink, VOID *pvSink)
{
   NETLINE *pData = NULL;
   BYTE *pb;
   LONGLONG cbAll = -1, cbDone = 0;
   DWORD dwError, cb;
   BOOL bOurs = FALSE;

   pb = LocalAlloc(LMEM_FIXED, CB_BLOCK);
   if (!pb)
      return ERROR_NOT_ENOUGH_MEMORY;
   dwError = SizeOf(pFtp, pszPath, &cbAll);
   if (!dwError && !pFtp->bBinary)
      dwError = E_ANSWER | 504;
   if (!dwError)
      dwError = OpenData(pFtp, "RETR", pszPath, &pData);
   if (!dwError) {
      while ((dwError = NetLineRead(pData, pb, CB_BLOCK, &cb)) == NO_ERROR && cb) {
         cbDone += cb;
         if ((dwError = pfnSink(pvSink, pb, cb, max(cbAll, 0))) != NO_ERROR) {
            bOurs = TRUE;
            break;
         }
      }
      dwError = CloseData(pFtp, pData, dwError, bOurs, FALSE);
      if (!dwError && cbAll >= 0 && cbDone != cbAll)
         dwError = ERROR_HANDLE_EOF;
   }
   LocalFree(pb);
   return dwError;
}

DWORD
NetFtpGet(const NETWAITER *pWaiter, LPCWSTR pszUrl, HTTPSINK pfnSink, VOID *pvSink)
{
   ADDRESS address;
   FTP ftp;
   DWORD dwError;

   if (!ReadAddress(pszUrl, &address))
      return ERROR_BAD_PATHNAME;
   dwError = Connect(&ftp, pWaiter, pszUrl, &address);
   if (dwError)
      return dwError;
   dwError = GetFile(&ftp, address.szPath, pfnSink, pvSink);
   Leave(&ftp);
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
      return NETERROR_NOROOM;
   case 500:
   case 502:
   case 530:
   case 532:
   case 550:
   case 553:
      return NETERROR_NOTTAKEN;
   }
   return dwError;
}

static DWORD
Send(FTP *pFtp, LPCSTR pszPath, HTTPSOURCE pfnSource, VOID *pvSource, BYTE *pb)
{
   NETLINE *pData = NULL;
   LONGLONG cbAll = 0, cbThere = -1;
   DWORD dwError = OpenData(pFtp, "STOR", pszPath, &pData), dwSaid, cb;
   BOOL bOurs = FALSE;

   if (!dwError) {
      dwError = pfnSource(pvSource, NULL, 0, &cb);
      bOurs = dwError != NO_ERROR;
      while (!dwError) {
         dwError = pfnSource(pvSource, pb, CB_BLOCK, &cb);
         bOurs = dwError != NO_ERROR;
         if (dwError || !cb || (dwError = NetLineWrite(pData, pb, cb)) != NO_ERROR)
            break;
         cbAll += cb;
      }
      dwError = CloseData(pFtp, pData, dwError, bOurs, TRUE);
      if (!dwError)
         dwError = SizeOf(pFtp, pszPath, &cbThere);
      if (!dwError && cbThere >= 0 && cbThere != cbAll)
         dwError = ERROR_WRITE_FAULT;
   }
   if (dwError && pFtp->bBegun) {
      /* The answer to the file comes first, if it has not come yet. */
      NetLineKeepOn(pFtp->pLine);
      dwSaid = pFtp->bOwed ? ReadAnswer(pFtp) : NO_ERROR;
      if (!dwSaid || IsAnswer(dwSaid))
         Do(pFtp, "DELE", pszPath);
      pFtp->bOwed = FALSE;
   }
   return dwError;
}

static DWORD
Rename(FTP *pFtp, LPCSTR pszFrom, LPCSTR pszTo)
{
   DWORD dwError = Do(pFtp, "RNFR", pszFrom);

   return dwError ? dwError : Do(pFtp, "RNTO", pszTo);
}

/* A new file goes there under its name. One in place of another gets a name for the time being, and the other goes only
   when all of it is there. */
static DWORD
PutFile(FTP *pFtp, LPCSTR pszPath, BOOL bReplace, HTTPSOURCE pfnSource, VOID *pvSource, BYTE *pb)
{
   CHAR szPart[PATH_CB + 24];
   LONGLONG cb;
   DWORD dwError = SizeOf(pFtp, pszPath, &cb);

   if (dwError)
      return dwError;
   if (!pFtp->bBinary)
      return E_ANSWER | 504;
   if (cb >= 0 && !bReplace)
      return ERROR_FILE_EXISTS;
   if (cb < 0 && (!bReplace || pFtp->nAnswer == 550))
      return Send(pFtp, pszPath, pfnSource, pvSource, pb);

   wnsprintfA(szPart, sizeof(szPart), "%s.%08lx.part", pszPath, GetTickCount());
   dwError = Send(pFtp, szPart, pfnSource, pvSource, pb);
   if (dwError)
      return dwError;
   NetLineKeepOn(pFtp->pLine);
   dwError = Rename(pFtp, szPart, pszPath);
   if (IsAnswer(dwError)) {
      /* Some servers rename only to a name that is free. */
      if (pFtp->nAnswer == 502 || Do(pFtp, "DELE", pszPath))
         Do(pFtp, "DELE", szPart);
      else
         dwError = Rename(pFtp, szPart, pszPath);
   }
   return dwError;
}

struct NETFTPPUT {
   ADDRESS address;                       /* of the folder */
   FTP ftp;
   CHAR szPath[PATH_CB];
   BYTE ab[CB_BLOCK];
};

DWORD
NetFtpBegin(const NETWAITER *pWaiter, LPCWSTR pszFolder, NETFTPPUT **ppPut)
{
   NETFTPPUT *pPut = LocalAlloc(LPTR, sizeof(*pPut));
   DWORD dwError;

   *ppPut = NULL;
   if (!pPut)
      return ERROR_NOT_ENOUGH_MEMORY;
   dwError = ReadAddress(pszFolder, &pPut->address) ? Connect(&pPut->ftp, pWaiter, pszFolder, &pPut->address) :
      ERROR_BAD_PATHNAME;
   if (dwError)
      LocalFree(pPut);
   else
      *ppPut = pPut;
   return dwError;
}

VOID
NetFtpEnd(NETFTPPUT *pPut)
{
   Leave(&pPut->ftp);
   LocalFree(pPut);
}

/* Into szPath: where a name of ours goes. FALSE if it does not fit. */
static BOOL
SetPath(NETFTPPUT *pPut, LPCWSTR pszName)
{
   INT cch = lstrlenA(pPut->address.szPath);

   lstrcpynA(pPut->szPath, pPut->address.szPath, sizeof(pPut->szPath));
   if (cch && cch < (INT)sizeof(pPut->szPath) - 1)
      lstrcpyA(pPut->szPath + cch++, "/");
   return WideCharToMultiByte(CP_UTF8, 0, pszName, -1, pPut->szPath + cch, sizeof(pPut->szPath) - cch, NULL, NULL) != 0;
}

/* Where we are. pszHere has ANSWER_CB. FALSE if the server does not say it in a way that can be used. */
static BOOL
Where(FTP *pFtp, LPSTR pszHere)
{
   LPSTR psz, pszEnd;

   if (Do(pFtp, "PWD", NULL) || (psz = StrChrA(pFtp->szAnswer, '"')) == NULL ||
      (pszEnd = StrChrA(psz + 1, '"')) == NULL || pszEnd[1] == '"')
      return FALSE;
   lstrcpynA(pszHere, psz + 1, (INT)(pszEnd - psz));
   return pszHere[0] != '\0';
}

/* Goes there and back: the other paths begin where we are. */
static BOOL
IsFolderThere(FTP *pFtp, LPCSTR pszPath)
{
   CHAR szHere[ANSWER_CB];

   return Where(pFtp, szHere) && !Do(pFtp, "CWD", pszPath) && !Do(pFtp, "CWD", szHere);
}

DWORD
NetFtpListNext(NETFTPPUT *pPut, LPCWSTR pszUrl, NETENTRY **ppEntries, INT *pc)
{
   ADDRESS address;
   CHAR szHere[ANSWER_CB];
   DWORD dwError, dwBack;

   *ppEntries = NULL;
   *pc = 0;
   if (!ReadAddress(pszUrl, &address))
      return ERROR_BAD_PATHNAME;
   if (!address.szPath[0])
      return ReadFolder(&pPut->ftp, pszUrl, ppEntries, pc);
   if (!Where(&pPut->ftp, szHere))
      return E_ANSWER | 502;
   dwError = Do(&pPut->ftp, "CWD", address.szPath);
   if (dwError)
      return dwError;
   dwError = ReadFolder(&pPut->ftp, pszUrl, ppEntries, pc);
   if (dwError && !NetFtpIsRefused(dwError))
      return dwError;
   dwBack = Do(&pPut->ftp, "CWD", szHere);
   if (!dwBack)
      return dwError;
   LocalFree(*ppEntries);
   *ppEntries = NULL;
   *pc = 0;
   return IsAnswer(dwBack) ? ERROR_PATH_NOT_FOUND : dwBack;        /* not where we think we are: no more on this line */
}

DWORD
NetFtpGetNext(NETFTPPUT *pPut, LPCWSTR pszUrl, HTTPSINK pfnSink, VOID *pvSink)
{
   ADDRESS address;

   return ReadAddress(pszUrl, &address) ? GetFile(&pPut->ftp, address.szPath, pfnSink, pvSink) : ERROR_BAD_PATHNAME;
}

BOOL
NetFtpIsRefused(DWORD dwError)
{
   return dwError == E_NOTSHOWN || (IsAnswer(dwError) && (dwError & 0xFFFF) >= 500 && (dwError & 0xFFFF) != 530);
}

DWORD
NetFtpFolder(NETFTPPUT *pPut, LPCWSTR pszName)
{
   DWORD dwError;

   if (!SetPath(pPut, pszName))
      return ERROR_BAD_PATHNAME;
   dwError = Do(&pPut->ftp, "MKD", pPut->szPath);
   return IsAnswer(dwError) && IsFolderThere(&pPut->ftp, pPut->szPath) ? NO_ERROR : PutProblem(dwError);
}

DWORD
NetFtpFile(NETFTPPUT *pPut, LPCWSTR pszName, BOOL bReplace, HTTPSOURCE pfnSource, VOID *pvSource)
{
   return SetPath(pPut, pszName) ?
      PutProblem(PutFile(&pPut->ftp, pPut->szPath, bReplace, pfnSource, pvSource, pPut->ab)) : ERROR_BAD_PATHNAME;
}

BOOL
NetFtpError(DWORD dwError, LPWSTR pszText, INT cch)
{
   WCHAR szFormat[256];
   UINT ids = IDS_NET_HTTPERROR;

   if (dwError == E_NOTSECURE)
      ids = IDS_NET_NOTLS;
   else if (dwError == E_NOLONGERSECURE)
      ids = IDS_NET_NOLONGERTLS;
   else if (dwError == E_NOTSHOWN)
      ids = IDS_NET_NOTSHOWN;
   else if (dwError == NETERROR_NOTTAKEN)
      ids = IDS_NET_NOTTAKEN;
   else if (dwError == NETERROR_NOROOM)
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
