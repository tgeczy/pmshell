/********************************************************************

   wfnetline.c

   A connection, plain or encrypted: see wfnetline.h.

   The encryption is that of Windows (Schannel), up to TLS 1.2: with 1.3 a
   second line cannot reliably go on with the session of the first, and FTP
   servers insist on that.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

/* gethostbyname is for Windows 2000, which has nothing newer. */
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#define SECURITY_WIN32

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <security.h>
#include <schannel.h>
#include <wincrypt.h>

#include "wfnetline.h"

#define CONNECT_MS      15000
#define ANSWER_MS       30000
#define KEEPON_MS       5000
#define SLICE_MS        200
#define IN_CB           0x10000
#define SEND_CB         0x4000

#define TLS_10          0x00000080        /* the names are not in every header */
#define TLS_11          0x00000200
#define TLS_12          0x00000800
#define TLS_ALERT       21                /* the first byte of such a message */
#define STRONG_CRYPTO   0x00400000
#define MANUAL_CHECK    0x00080000

#define CONTEXT_FLAGS   (ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT | ISC_REQ_CONFIDENTIALITY | \
                         ISC_REQ_EXTENDED_ERROR | ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM | MANUAL_CHECK)

struct NETLINE {
   const NETWAITER *pWaiter;              /* NULL: goes on in any case */
   DWORD dwTimeout;
   SOCKET s;
   BOOL bContext, bSecure, bEnd;
   CtxtHandle context;
   SecPkgContext_StreamSizes sizes;
   BYTE *pbOut;
   BYTE *pbPlain;                         /* what is decrypted and not yet read, inside of abIn, */
   DWORD cbPlain, cbRest;                 /* and how much there is behind it that is still encrypted */
   DWORD cbIn;
   BYTE abIn[IN_CB];
};

typedef int (WSAAPI *GETADDRPROC)(PCSTR, PCSTR, const struct addrinfo *, struct addrinfo **);
typedef void (WSAAPI *FREEADDRPROC)(struct addrinfo *);
typedef VOID (*ANYPROC)(VOID);

/* ---- The connection ---- */

/* Until there is something to read, or room to write. */
static DWORD
Wait(const NETLINE *pLine, BOOL bWrite, DWORD dwTimeout)
{
   DWORD dwStart = GetTickCount();
   fd_set fds, fdsBad;
   struct timeval tv;
   int n;

   for (;;) {
      if (pLine->pWaiter && !NetWaits(pLine->pWaiter))
         return ERROR_CANCELLED;
      FD_ZERO(&fds);
      FD_ZERO(&fdsBad);
      fds.fd_array[fds.fd_count++] = pLine->s;
      fdsBad.fd_array[fdsBad.fd_count++] = pLine->s;
      tv.tv_sec = 0;
      tv.tv_usec = SLICE_MS * 1000;
      n = select(0, bWrite ? NULL : &fds, bWrite ? &fds : NULL, &fdsBad, &tv);
      if (n == SOCKET_ERROR)
         return WSAGetLastError();
      if (n > 0 && fds.fd_count)
         return NO_ERROR;
      if (n > 0) {
         int nError = 0, cb = sizeof(nError);

         getsockopt(pLine->s, SOL_SOCKET, SO_ERROR, (char *)&nError, &cb);
         return nError ? nError : WSAECONNREFUSED;
      }
      if (GetTickCount() - dwStart > dwTimeout)
         return WSAETIMEDOUT;
   }
}

static DWORD
Connect(NETLINE *pLine, const struct sockaddr *psa, int cb)
{
   u_long ulYes = 1;
   DWORD dwError;

   pLine->s = socket(psa->sa_family, SOCK_STREAM, IPPROTO_TCP);
   if (pLine->s == INVALID_SOCKET)
      return WSAGetLastError();
   ioctlsocket(pLine->s, FIONBIO, &ulYes);
   dwError = connect(pLine->s, psa, cb) ? WSAGetLastError() : NO_ERROR;
   if (dwError == WSAEWOULDBLOCK)
      dwError = Wait(pLine, TRUE, CONNECT_MS);
   if (dwError) {
      closesocket(pLine->s);
      pLine->s = INVALID_SOCKET;
   }
   return dwError;
}

static DWORD
ConnectOld(NETLINE *pLine, LPCSTR pszHost, WORD nPort)
{
   struct sockaddr_in sa;
   struct hostent *phe = gethostbyname(pszHost);

   if (!phe || phe->h_addrtype != AF_INET)
      return WSAHOST_NOT_FOUND;
   ZeroMemory(&sa, sizeof(sa));
   sa.sin_family = AF_INET;
   sa.sin_port = htons(nPort);
   CopyMemory(&sa.sin_addr, phe->h_addr_list[0], sizeof(sa.sin_addr));
   return Connect(pLine, (const struct sockaddr *)&sa, sizeof(sa));
}

static DWORD
ConnectByName(NETLINE *pLine, LPCSTR pszHost, WORD nPort)
{
   HMODULE hModule = GetModuleHandleW(L"ws2_32.dll");
   GETADDRPROC pfnGet = (GETADDRPROC)(ANYPROC)GetProcAddress(hModule, "getaddrinfo");
   FREEADDRPROC pfnFree = (FREEADDRPROC)(ANYPROC)GetProcAddress(hModule, "freeaddrinfo");
   struct addrinfo hints, *pFirst = NULL, *pai;
   CHAR szPort[8];
   DWORD dwError;

   if (!pfnGet || !pfnFree)
      return ConnectOld(pLine, pszHost, nPort);
   ZeroMemory(&hints, sizeof(hints));
   hints.ai_socktype = SOCK_STREAM;
   wsprintfA(szPort, "%u", (UINT)nPort);
   dwError = pfnGet(pszHost, szPort, &hints, &pFirst);
   if (dwError)
      return dwError;
   dwError = WSAHOST_NOT_FOUND;
   for (pai = pFirst; pai; pai = pai->ai_next) {
      dwError = Connect(pLine, pai->ai_addr, (int)pai->ai_addrlen);
      if (!dwError || dwError == ERROR_CANCELLED)
         break;
   }
   pfnFree(pFirst);
   return dwError;
}

static DWORD
ConnectBeside(NETLINE *pLine, const NETLINE *pBeside, WORD nPort)
{
   struct sockaddr_storage ss;
   int cb = sizeof(ss);

   if (getpeername(pBeside->s, (struct sockaddr *)&ss, &cb))
      return WSAGetLastError();
   if (ss.ss_family == AF_INET6)
      ((struct sockaddr_in6 *)&ss)->sin6_port = htons(nPort);
   else
      ((struct sockaddr_in *)&ss)->sin_port = htons(nPort);
   return Connect(pLine, (const struct sockaddr *)&ss, cb);
}

DWORD
NetLineOpen(const NETWAITER *pWaiter, LPCSTR pszHost, WORD nPort, const NETLINE *pBeside, NETLINE **ppLine)
{
   NETLINE *pLine;
   WSADATA data;
   DWORD dwError;

   *ppLine = NULL;
   dwError = WSAStartup(MAKEWORD(2, 2), &data);       /* it counts, and NetLineClose counts back */
   if (dwError)
      return dwError;
   pLine = LocalAlloc(LPTR, sizeof(*pLine));
   if (!pLine) {
      WSACleanup();
      return ERROR_NOT_ENOUGH_MEMORY;
   }
   pLine->pWaiter = pWaiter;
   pLine->dwTimeout = ANSWER_MS;
   pLine->s = INVALID_SOCKET;
   dwError = pBeside ? ConnectBeside(pLine, pBeside, nPort) : ConnectByName(pLine, pszHost, nPort);
   if (dwError) {
      LocalFree(pLine);
      WSACleanup();
   }
   else
      *ppLine = pLine;
   return dwError;
}

BOOL
NetLineIsSix(const NETLINE *pLine)
{
   struct sockaddr_storage ss;
   int cb = sizeof(ss);

   return !getpeername(pLine->s, (struct sockaddr *)&ss, &cb) && ss.ss_family == AF_INET6;
}

static DWORD
Send(NETLINE *pLine, const BYTE *pb, DWORD cb)
{
   DWORD dwError;
   int n;

   while (cb) {
      n = send(pLine->s, (const char *)pb, (int)cb, 0);
      if (n > 0) {
         pb += n;
         cb -= n;
         continue;
      }
      dwError = WSAGetLastError();
      if (dwError == WSAEWOULDBLOCK)
         dwError = Wait(pLine, TRUE, pLine->dwTimeout);
      if (dwError)
         return dwError;
   }
   return NO_ERROR;
}

static DWORD
Receive(NETLINE *pLine, BYTE *pb, DWORD cbMax, DWORD *pcb)
{
   DWORD dwError;
   int n;

   *pcb = 0;
   for (;;) {
      if (pLine->pWaiter && !NetWaits(pLine->pWaiter))
         return ERROR_CANCELLED;
      n = recv(pLine->s, (char *)pb, (int)cbMax, 0);
      if (n >= 0) {
         *pcb = n;
         return NO_ERROR;
      }
      dwError = WSAGetLastError();
      if (dwError == WSAEWOULDBLOCK)
         dwError = Wait(pLine, FALSE, pLine->dwTimeout);
      if (dwError)
         return dwError;
   }
}

/* More of what is encrypted. *pcb is 0 at the end. */
static DWORD
ReceiveMore(NETLINE *pLine, DWORD *pcb)
{
   DWORD dwError;

   *pcb = 0;
   if (pLine->cbIn >= IN_CB)
      return (DWORD)SEC_E_ILLEGAL_MESSAGE;
   dwError = Receive(pLine, pLine->abIn + pLine->cbIn, IN_CB - pLine->cbIn, pcb);
   pLine->cbIn += *pcb;
   return dwError;
}

/* ---- Encryption ---- */

static SecurityFunctionTableA *s_pSecurity;
static CredHandle s_credentials;          /* one for all: sessions are gone on with only inside of it */

static DWORD
GetCredentials(DWORD dwProtocols, DWORD dwFlags)
{
   SCHANNEL_CRED sc;
   TimeStamp ts;

   ZeroMemory(&sc, sizeof(sc));
   sc.dwVersion = SCHANNEL_CRED_VERSION;
   sc.grbitEnabledProtocols = dwProtocols;
   sc.dwFlags = SCH_CRED_MANUAL_CRED_VALIDATION | SCH_CRED_NO_DEFAULT_CREDS | dwFlags;
   return (DWORD)s_pSecurity->AcquireCredentialsHandleA(NULL, (LPSTR)UNISP_NAME_A, SECPKG_CRED_OUTBOUND, NULL, &sc, NULL,
      NULL, &s_credentials, &ts);
}

static DWORD
BeginSecurity(VOID)
{
   static LONG s_nTurn;
   static BOOL s_bReady;
   DWORD dwError = NO_ERROR;

   while (InterlockedExchange(&s_nTurn, TRUE))
      Sleep(10);
   if (!s_bReady) {
      s_pSecurity = InitSecurityInterfaceA();
      dwError = s_pSecurity ? GetCredentials(TLS_12 | TLS_11 | TLS_10, STRONG_CRYPTO) : ERROR_MOD_NOT_FOUND;
      if (dwError && s_pSecurity)
         dwError = GetCredentials(TLS_10, 0);         /* Windows XP */
      s_bReady = !dwError;
   }
   InterlockedExchange(&s_nTurn, FALSE);
   return dwError;
}

static DWORD
SendToken(NETLINE *pLine, SecBuffer *pToken)
{
   DWORD dwError = NO_ERROR;

   if (pToken->pvBuffer) {
      if (pToken->cbBuffer)
         dwError = Send(pLine, pToken->pvBuffer, pToken->cbBuffer);
      s_pSecurity->FreeContextBuffer(pToken->pvBuffer);
   }
   return dwError;
}

static DWORD
ShakeHands(NETLINE *pLine, LPCSTR pszHost)
{
   SecBuffer aIn[2], token;
   SecBufferDesc in, out;
   SECURITY_STATUS status;
   BOOL bMore = FALSE;
   ULONG ulFlags;
   TimeStamp ts;
   DWORD dwError, cb;

   in.ulVersion = out.ulVersion = SECBUFFER_VERSION;
   in.cBuffers = 2;
   in.pBuffers = aIn;
   out.cBuffers = 1;
   out.pBuffers = &token;
   for (;;) {
      if (bMore) {
         dwError = ReceiveMore(pLine, &cb);
         if (dwError)
            return dwError;
         if (!cb)
            return WSAECONNRESET;
      }
      aIn[0].BufferType = SECBUFFER_TOKEN;
      aIn[0].pvBuffer = pLine->abIn;
      aIn[0].cbBuffer = pLine->cbIn;
      aIn[1].BufferType = SECBUFFER_EMPTY;
      aIn[1].pvBuffer = NULL;
      aIn[1].cbBuffer = 0;
      token.BufferType = SECBUFFER_TOKEN;
      token.pvBuffer = NULL;
      token.cbBuffer = 0;
      status = s_pSecurity->InitializeSecurityContextA(&s_credentials, pLine->bContext ? &pLine->context : NULL,
         (LPSTR)pszHost, CONTEXT_FLAGS, 0, 0, pLine->bContext ? &in : NULL, 0, pLine->bContext ? NULL : &pLine->context,
         &out, &ulFlags, &ts);
      if (status == SEC_E_INCOMPLETE_MESSAGE) {
         bMore = TRUE;
         continue;
      }
      if (!FAILED(status))
         pLine->bContext = TRUE;
      dwError = SendToken(pLine, &token);
      if (FAILED(status))
         return (DWORD)status;
      if (dwError)
         return dwError;
      if (status == SEC_I_INCOMPLETE_CREDENTIALS) {   /* it would like to know who we are; we go on without */
         bMore = FALSE;
         continue;
      }

      /* What comes behind may belong to the next step, or be the first words after the handshake. */
      cb = aIn[1].BufferType == SECBUFFER_EXTRA ? aIn[1].cbBuffer : 0;
      if (cb)
         MoveMemory(pLine->abIn, pLine->abIn + pLine->cbIn - cb, cb);
      pLine->cbIn = cb;
      if (status == SEC_E_OK)
         return NO_ERROR;
      bMore = !cb;
   }
}

DWORD
NetLineSecure(NETLINE *pLine, LPCSTR pszHost)
{
   DWORD dwError = BeginSecurity();

   if (!dwError)
      dwError = ShakeHands(pLine, pszHost);
   if (!dwError)
      dwError = (DWORD)s_pSecurity->QueryContextAttributesA(&pLine->context, SECPKG_ATTR_STREAM_SIZES, &pLine->sizes);
   if (!dwError) {
      pLine->pbOut = LocalAlloc(LMEM_FIXED, pLine->sizes.cbHeader + SEND_CB + pLine->sizes.cbTrailer);
      if (!pLine->pbOut)
         dwError = ERROR_NOT_ENOUGH_MEMORY;
   }
   pLine->bSecure = !dwError;
   return dwError;
}

const VOID *
NetLineCertificate(NETLINE *pLine)
{
   const VOID *pv = NULL;

   if (!pLine->bSecure ||
      s_pSecurity->QueryContextAttributesA(&pLine->context, SECPKG_ATTR_REMOTE_CERT_CONTEXT, &pv) != SEC_E_OK)
      return NULL;
   return pv;
}

BOOL
NetLineIsSameServer(NETLINE *pLine, NETLINE *pOther)
{
   PCCERT_CONTEXT pCert = NetLineCertificate(pLine), pCertOther = NetLineCertificate(pOther);
   BOOL bSame = pCert && pCertOther && pCert->cbCertEncoded == pCertOther->cbCertEncoded &&
      !memcmp(pCert->pbCertEncoded, pCertOther->pbCertEncoded, pCert->cbCertEncoded);

   if (pCert)
      CertFreeCertificateContext(pCert);
   if (pCertOther)
      CertFreeCertificateContext(pCertOther);
   return bSame;
}

/* All that was decrypted has been read: what is behind it moves to the front. */
static VOID
DropRead(NETLINE *pLine)
{
   if (pLine->cbRest)
      MoveMemory(pLine->abIn, pLine->abIn + pLine->cbIn - pLine->cbRest, pLine->cbRest);
   pLine->cbIn = pLine->cbRest;
   pLine->cbRest = 0;
   pLine->pbPlain = NULL;
}

static DWORD
Decrypt(NETLINE *pLine, BOOL *pbMore)
{
   SecBuffer a[4];
   SecBufferDesc desc;
   SECURITY_STATUS status;
   INT i;

   *pbMore = FALSE;
   if (!pLine->cbIn) {
      *pbMore = TRUE;
      return NO_ERROR;
   }
   ZeroMemory(a, sizeof(a));
   a[0].BufferType = SECBUFFER_DATA;
   a[0].pvBuffer = pLine->abIn;
   a[0].cbBuffer = pLine->cbIn;
   desc.ulVersion = SECBUFFER_VERSION;
   desc.cBuffers = 4;
   desc.pBuffers = a;
   status = s_pSecurity->DecryptMessage(&pLine->context, &desc, 0, NULL);
   if (status == SEC_E_INCOMPLETE_MESSAGE) {
      *pbMore = TRUE;
      return NO_ERROR;
   }
   if (status == SEC_I_CONTEXT_EXPIRED) {
      pLine->bEnd = TRUE;
      return NO_ERROR;
   }
   if (status != SEC_E_OK)
      return FAILED(status) ? (DWORD)status : (DWORD)SEC_E_UNSUPPORTED_FUNCTION;

   pLine->cbRest = 0;
   for (i = 1; i < 4; i++) {
      if (a[i].BufferType == SECBUFFER_DATA) {
         pLine->pbPlain = a[i].pvBuffer;
         pLine->cbPlain = a[i].cbBuffer;
      }
      else if (a[i].BufferType == SECBUFFER_EXTRA)
         pLine->cbRest = a[i].cbBuffer;
   }
   if (!pLine->cbPlain)
      DropRead(pLine);
   return NO_ERROR;
}

DWORD
NetLineRead(NETLINE *pLine, BYTE *pb, DWORD cbMax, DWORD *pcb)
{
   DWORD dwError, cb;
   BOOL bMore;

   if (!pLine->bSecure)
      return Receive(pLine, pb, cbMax, pcb);

   *pcb = 0;
   while (!pLine->cbPlain && !pLine->bEnd) {
      dwError = Decrypt(pLine, &bMore);
      if (!dwError && bMore) {
         dwError = ReceiveMore(pLine, &cb);
         if (!dwError && !cb)
            pLine->bEnd = TRUE;
      }
      if (dwError)
         return dwError;
   }
   if (pLine->cbPlain) {
      *pcb = min(cbMax, pLine->cbPlain);
      CopyMemory(pb, pLine->pbPlain, *pcb);
      pLine->pbPlain += *pcb;
      pLine->cbPlain -= *pcb;
      if (!pLine->cbPlain)
         DropRead(pLine);
   }
   return NO_ERROR;
}

static DWORD
SendEncrypted(NETLINE *pLine, const BYTE *pb, DWORD cb)
{
   SecBuffer a[4];
   SecBufferDesc desc;
   SECURITY_STATUS status;

   ZeroMemory(a, sizeof(a));
   a[0].BufferType = SECBUFFER_STREAM_HEADER;
   a[0].pvBuffer = pLine->pbOut;
   a[0].cbBuffer = pLine->sizes.cbHeader;
   a[1].BufferType = SECBUFFER_DATA;
   a[1].pvBuffer = pLine->pbOut + pLine->sizes.cbHeader;
   a[1].cbBuffer = cb;
   a[2].BufferType = SECBUFFER_STREAM_TRAILER;
   a[2].pvBuffer = pLine->pbOut + pLine->sizes.cbHeader + cb;
   a[2].cbBuffer = pLine->sizes.cbTrailer;
   desc.ulVersion = SECBUFFER_VERSION;
   desc.cBuffers = 4;
   desc.pBuffers = a;
   CopyMemory(a[1].pvBuffer, pb, cb);
   status = s_pSecurity->EncryptMessage(&pLine->context, 0, &desc, 0);
   if (status != SEC_E_OK)
      return (DWORD)status;
   return Send(pLine, pLine->pbOut, a[0].cbBuffer + a[1].cbBuffer + a[2].cbBuffer);
}

DWORD
NetLineWrite(NETLINE *pLine, const BYTE *pb, DWORD cb)
{
   DWORD dwError = NO_ERROR, cbNow;

   if (!pLine->bSecure)
      return Send(pLine, pb, cb);
   for (; cb && !dwError; pb += cbNow, cb -= cbNow) {
      cbNow = min(cb, min(SEND_CB, pLine->sizes.cbMaximumMessage));
      dwError = SendEncrypted(pLine, pb, cbNow);
   }
   return dwError;
}

/* ---- The end ---- */

VOID
NetLineKeepOn(NETLINE *pLine)
{
   pLine->pWaiter = NULL;
   pLine->dwTimeout = KEEPON_MS;
}

/* "This is all": without it the server may take the file for a part of one. */
static VOID
SayEnd(NETLINE *pLine)
{
   DWORD dwType = SCHANNEL_SHUTDOWN;
   SecBuffer buffer, token;
   SecBufferDesc desc, out;
   ULONG ulFlags;
   TimeStamp ts;

   desc.ulVersion = out.ulVersion = SECBUFFER_VERSION;
   desc.cBuffers = out.cBuffers = 1;
   desc.pBuffers = &buffer;
   out.pBuffers = &token;
   buffer.BufferType = SECBUFFER_TOKEN;
   buffer.pvBuffer = &dwType;
   buffer.cbBuffer = sizeof(dwType);
   if (s_pSecurity->ApplyControlToken(&pLine->context, &desc) != SEC_E_OK)
      return;
   token.BufferType = SECBUFFER_TOKEN;
   token.pvBuffer = NULL;
   token.cbBuffer = 0;
   if (!FAILED(s_pSecurity->InitializeSecurityContextA(&s_credentials, &pLine->context, NULL, CONTEXT_FLAGS, 0, 0, NULL,
      0, NULL, &out, &ulFlags, &ts))) {
      /* Windows XP with TLS 1.2 puts the room for a header in front of it and cuts off as much at the end. A server that
         is not strict takes the file without it, but none does with half of it. */
      if (token.pvBuffer && *(BYTE *)token.pvBuffer != TLS_ALERT)
         token.cbBuffer = 0;
      SendToken(pLine, &token);
   }
}

VOID
NetLineClose(NETLINE *pLine, BOOL bSent)
{
   BYTE ab[1024];
   DWORD cb;

   if (!pLine)
      return;
   if (pLine->bSecure)
      SayEnd(pLine);
   shutdown(pLine->s, SD_SEND);
   while (bSent && !Receive(pLine, ab, sizeof(ab), &cb) && cb)
      ;
   closesocket(pLine->s);
   if (pLine->bContext)
      s_pSecurity->DeleteSecurityContext(&pLine->context);
   LocalFree(pLine->pbOut);
   LocalFree(pLine);
   WSACleanup();
}
