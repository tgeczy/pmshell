/********************************************************************

   wfnettrust.c

   The certificate of a server: see wfnettrust.h.

   What is remembered is a line "host:port=1" for a certificate that Windows
   trusts, or the fingerprint of the one that the user has said yes to.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnettrust.h"

#include <shlwapi.h>
#include <wincrypt.h>

#define SECTION         L"NetworkCertificates"
#define TRUSTED         L"1"
#define HASH_CB         20
#define PRINT_CCH       (HASH_CB * 2 + 1)

static VOID
Fingerprint(PCCERT_CONTEXT pCert, LPWSTR pszOut)
{
   BYTE ab[HASH_CB];
   DWORD cb = sizeof(ab), i;

   pszOut[0] = CHAR_NULL;
   if (CertGetCertificateContextProperty(pCert, CERT_SHA1_HASH_PROP_ID, ab, &cb))
      for (i = 0; i < cb; i++)
         wnsprintfW(pszOut + i * 2, 3, L"%02X", ab[i]);
}

static BOOL
IsTrustedByWindows(PCCERT_CONTEXT pCert, LPCWSTR pszHost)
{
   LPSTR apszUse[] = { (LPSTR)szOID_PKIX_KP_SERVER_AUTH };
   CERT_CHAIN_PARA para;
   CERT_CHAIN_POLICY_PARA policy;
   CERT_CHAIN_POLICY_STATUS status;
   SSL_EXTRA_CERT_CHAIN_POLICY_PARA ssl;
   PCCERT_CHAIN_CONTEXT pChain;
   BOOL bOk;

   ZeroMemory(&para, sizeof(para));
   para.cbSize = sizeof(para);
   para.RequestedUsage.dwType = USAGE_MATCH_TYPE_OR;
   para.RequestedUsage.Usage.cUsageIdentifier = 1;
   para.RequestedUsage.Usage.rgpszUsageIdentifier = apszUse;
   if (!CertGetCertificateChain(NULL, pCert, NULL, pCert->hCertStore, &para, 0, NULL, &pChain))
      return FALSE;
   ZeroMemory(&ssl, sizeof(ssl));
   ssl.cbSize = sizeof(ssl);
   ssl.dwAuthType = AUTHTYPE_SERVER;
   ssl.pwszServerName = (LPWSTR)pszHost;
   ZeroMemory(&policy, sizeof(policy));
   policy.cbSize = sizeof(policy);
   policy.pvExtraPolicyPara = &ssl;
   ZeroMemory(&status, sizeof(status));
   status.cbSize = sizeof(status);
   bOk = CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, pChain, &policy, &status) && !status.dwError;
   CertFreeCertificateChain(pChain);
   return bOk;
}

static BOOL
Ask(HWND hwnd, LPCWSTR pszHost, LPCWSTR pszPrint, BOOL bChanged)
{
   WCHAR szFormat[400], sz[800], szHead[64];

   LoadString(hAppInstance, bChanged ? IDS_NET_CERTCHANGED : IDS_NET_CERTUNKNOWN, szFormat, COUNTOF(szFormat));
   wnsprintfW(sz, COUNTOF(sz), szFormat, pszHost, pszPrint);
   LoadString(hAppInstance, IDS_NET_TITLE, szHead, COUNTOF(szHead));
   return NetWhoMayAsk(hwnd) && MessageBox(hwnd, sz, szHead, bChanged ? MB_YESNO | MB_ICONEXCLAMATION | MB_DEFBUTTON2 :
      MB_YESNO | MB_ICONQUESTION) == IDYES;
}

DWORD
NetTrustCheck(const NETWAITER *pWaiter, LPCWSTR pszHost, WORD nPort, NETLINE *pLine, BOOL *pbAsked)
{
   static WCHAR s_szKey[300], s_szYes[PRINT_CCH];     /* the last yes, if the settings cannot be written */
   WCHAR szKey[300], szBefore[PRINT_CCH], szNow[PRINT_CCH] = TRUSTED;
   PCCERT_CONTEXT pCert = pLine ? NetLineCertificate(pLine) : NULL;

   *pbAsked = FALSE;
   wnsprintfW(szKey, COUNTOF(szKey), L"%s:%u", pszHost, (UINT)nPort);
   GetPrivateProfileString(SECTION, szKey, L"", szBefore, COUNTOF(szBefore), szTheINIFile);
   if (!pCert)
      return szBefore[0] || pLine ? E_NOLONGERSECURE : NO_ERROR;

   if (!IsTrustedByWindows(pCert, pszHost))
      Fingerprint(pCert, szNow);
   CertFreeCertificateContext(pCert);
   if (!szNow[0])
      return E_NOLONGERSECURE;
   if (lstrcmpi(szNow, szBefore) == 0 || (!lstrcmpi(szKey, s_szKey) && !lstrcmpi(szNow, s_szYes)))
      return NO_ERROR;
   if (lstrcmp(szNow, TRUSTED)) {
      *pbAsked = TRUE;
      if (!NetWaits(pWaiter) || !Ask(pWaiter->hwnd, pszHost, szNow, szBefore[0] != CHAR_NULL))
         return ERROR_CANCELLED;
      lstrcpynW(s_szKey, szKey, COUNTOF(s_szKey));
      lstrcpynW(s_szYes, szNow, COUNTOF(s_szYes));
   }
   WritePrivateProfileString(SECTION, szKey, szNow, szTheINIFile);
   return NO_ERROR;
}
