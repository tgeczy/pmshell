/********************************************************************

   wfnetline.h

   A connection to a server, which can be encrypted (TLS) at any time.
   Waiting for the server ends at once when nobody waits any more.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

#include "wfnetwho.h"

typedef struct NETLINE NETLINE;

/* All of these return 0 or an error of Windows. */

/* With pBeside, a second one to the same computer, and pszHost is not looked at. pWaiter has to live as long as the
   line. */
DWORD NetLineOpen(const NETWAITER *pWaiter, LPCSTR pszHost, WORD nPort, const NETLINE *pBeside, NETLINE **ppLine);

/* TRUE if the server was reached by an address of IPv6. */
BOOL NetLineIsSix(const NETLINE *pLine);

/* From here on encrypted. Who the server is has not been looked at then: see wfnettrust.h. A second line to a host goes
   on with what the first one has agreed on, as many FTP servers want it. */
DWORD NetLineSecure(NETLINE *pLine, LPCSTR pszHost);

/* The certificate of the server, a PCCERT_CONTEXT for CertFreeCertificateContext, or NULL. */
const VOID *NetLineCertificate(NETLINE *pLine);

/* TRUE if both have shown the same certificate. */
BOOL NetLineIsSameServer(NETLINE *pLine, NETLINE *pOther);

/* *pcb is 0 at the end. */
DWORD NetLineRead(NETLINE *pLine, BYTE *pb, DWORD cbMax, DWORD *pcb);
DWORD NetLineWrite(NETLINE *pLine, const BYTE *pb, DWORD cb);

/* Goes on although nobody waits any more, for a few seconds: to put things in order. */
VOID NetLineKeepOn(NETLINE *pLine);

/* bSent: after sending a file. Waits until the server has all of it. */
VOID NetLineClose(NETLINE *pLine, BOOL bSent);
