/********************************************************************

   wfnetwho.c

   Name and password for a server: see wfnetwho.h.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetwho.h"
#include "wfnetvault.h"
#include "../../src/spin.h"

#include <shlwapi.h>
#include <wincred.h>

/* For the servers that asked last, until the window closes: every folder would ask again. */
#define SERVERS_MAX     8
typedef struct {
   WCHAR szOrigin[NETORIGIN_CCH];
   NETWHO who;
} SERVER;
static SERVER s_aServers[SERVERS_MAX];
static INT s_iNext;
static volatile LONG s_nLock;

typedef DWORD (WINAPI *PROMPTPROC)(PCREDUI_INFOW, PCWSTR, PCtxtHandle, DWORD, PWSTR, ULONG, PWSTR, ULONG, BOOL *, DWORD);
typedef DWORD (WINAPI *CONFIRMPROC)(PCWSTR, BOOL);
typedef VOID (*ANYPROC)(VOID);

VOID
NetWhoOrigin(LPCWSTR pszUrl, LPWSTR pszOrigin)
{
   LPWSTR psz;

   lstrcpynW(pszOrigin, pszUrl, NETORIGIN_CCH);
   psz = StrStrW(pszOrigin, L"//");
   if (psz && (psz = StrPBrkW(psz + 2, L"/?#")) != NULL)
      *psz = CHAR_NULL;
}

/* Only while s_nLock is ours. */
static SERVER *
Find(LPCWSTR pszOrigin)
{
   INT i;

   for (i = 0; i < SERVERS_MAX; i++)
      if (s_aServers[i].szOrigin[0] && lstrcmpiW(pszOrigin, s_aServers[i].szOrigin) == 0)
         return &s_aServers[i];
   return NULL;
}

BOOL
NetWhoKnown(LPCWSTR pszOrigin, NETWHO *pWho)
{
   const SERVER *pServer;

   Spin_Take(&s_nLock);
   pServer = Find(pszOrigin);
   if (pServer)
      *pWho = pServer->who;
   Spin_Give(&s_nLock);
   return pServer != NULL;
}

VOID
NetWhoWipe(NETWHO *pWho)
{
   SecureZeroMemory(pWho, sizeof(*pWho));
}

static VOID
Learn(LPCWSTR pszOrigin, const NETWHO *pWho)
{
   SERVER *pServer;

   Spin_Take(&s_nLock);
   pServer = Find(pszOrigin);
   if (!pServer) {
      pServer = &s_aServers[s_iNext];
      s_iNext = (s_iNext + 1) % SERVERS_MAX;
   }
   pServer->who = *pWho;
   lstrcpynW(pServer->szOrigin, pszOrigin, COUNTOF(pServer->szOrigin));
   Spin_Give(&s_nLock);
}

/* They were wrong. What other servers were given stays. */
static VOID
Unlearn(LPCWSTR pszOrigin)
{
   SERVER *pServer;

   Spin_Take(&s_nLock);
   pServer = Find(pszOrigin);
   if (pServer)
      SecureZeroMemory(pServer, sizeof(*pServer));
   Spin_Give(&s_nLock);
}

VOID
NetWhoForget(VOID)
{
   Spin_Take(&s_nLock);
   SecureZeroMemory(s_aServers, sizeof(s_aServers));
   Spin_Give(&s_nLock);
}

/* Not there on Windows 2000: then wfnetvault.c does it. */
static ANYPROC
CredUI(LPCSTR pszName)
{
   HMODULE hModule = LoadLibraryW(L"credui.dll");

   return hModule ? (ANYPROC)GetProcAddress(hModule, pszName) : NULL;
}

static VOID
Target(LPWSTR pszTarget, INT cch, LPCWSTR pszOrigin)
{
   wnsprintfW(pszTarget, cch, L"PMShell:%s", pszOrigin);
}

VOID
NetWhoConfirm(LPCWSTR pszOrigin, const NETWHO *pWho, BOOL bRight)
{
   CONFIRMPROC pfnConfirm = (CONFIRMPROC)CredUI("CredUIConfirmCredentialsW");
   WCHAR szTarget[NETORIGIN_CCH + 16];

   Target(szTarget, COUNTOF(szTarget), pszOrigin);
   if (pfnConfirm)
      pfnConfirm(szTarget, bRight);
   else
      NetVaultConfirm(pszOrigin, pWho->szUser, pWho->szPassword, bRight);
}

BOOL
NetWhoMayAsk(HWND hwnd)
{
   /* A box that is just coming up counts as the window it belongs to. */
   return hwnd && IsWindowVisible(GetAncestor(hwnd, GA_ROOTOWNER));
}

DWORD
NetWhoAsk(HWND hwnd, LPCWSTR pszOrigin, BOOL bAgain, BOOL bSecure)
{
   PROMPTPROC pfnPrompt = (PROMPTPROC)CredUI("CredUIPromptForCredentialsW");
   WCHAR szTarget[NETORIGIN_CCH + 16], szFormat[256], szAsk[NETORIGIN_CCH + 512], szCaption[CREDUI_MAX_CAPTION_LENGTH];
   DWORD dwFlags = CREDUI_FLAGS_GENERIC_CREDENTIALS | CREDUI_FLAGS_EXPECT_CONFIRMATION |
      CREDUI_FLAGS_SHOW_SAVE_CHECK_BOX;
   LPCWSTR pszHost = StrStrW(pszOrigin, L"//") + 2, pszAt = StrRChrW(pszHost, NULL, L'@');
   CREDUI_INFOW ui;
   NETWHO who;
   DWORD dwError;
   BOOL bSave = FALSE;

   if (!NetWhoMayAsk(hwnd))
      return ERROR_NOT_AUTHENTICATED;
   ZeroMemory(&who, sizeof(who));
   if (bAgain)
      dwFlags |= CREDUI_FLAGS_INCORRECT_PASSWORD | CREDUI_FLAGS_ALWAYS_SHOW_UI;
   /* The name from before comes up again, or the one in the address. */
   if ((!bAgain || !NetWhoKnown(pszOrigin, &who)) && pszAt)
      lstrcpynW(who.szUser, pszHost, (INT)min(pszAt - pszHost + 1, COUNTOF(who.szUser)));
   SecureZeroMemory(who.szPassword, sizeof(who.szPassword));
   Unlearn(pszOrigin);

   LoadString(hAppInstance, IDS_NET_ASKWHO, szFormat, COUNTOF(szFormat));
   wnsprintfW(szAsk, COUNTOF(szAsk), szFormat, pszOrigin);
   /* The title has all of it too: a screen reader reads that, but not the text. */
   LoadString(hAppInstance, bSecure ? IDS_NET_SIGNIN : IDS_NET_SIGNINOPEN, szFormat, COUNTOF(szFormat));
   wnsprintfW(szCaption, COUNTOF(szCaption), szFormat, pszAt ? pszAt + 1 : pszHost);
   if (!bSecure && LoadString(hAppInstance, IDS_NET_NOTSECRET, szFormat, COUNTOF(szFormat)))
      StrCatBuffW(szAsk, szFormat, COUNTOF(szAsk));

   ZeroMemory(&ui, sizeof(ui));
   ui.cbSize = sizeof(ui);
   ui.hwndParent = hwnd;
   ui.pszMessageText = szAsk;
   ui.pszCaptionText = szCaption;
   Target(szTarget, COUNTOF(szTarget), pszOrigin);
   if (pfnPrompt)
      dwError = pfnPrompt(&ui, szTarget, NULL, 0, who.szUser, COUNTOF(who.szUser), who.szPassword,
         COUNTOF(who.szPassword), &bSave, dwFlags);
   else
      dwError = NetVaultAsk(hwnd, pszOrigin, szAsk, szCaption, bAgain, who.szUser, COUNTOF(who.szUser), who.szPassword,
         COUNTOF(who.szPassword));
   if (dwError == NO_ERROR)
      Learn(pszOrigin, &who);
   NetWhoWipe(&who);
   return dwError;
}
