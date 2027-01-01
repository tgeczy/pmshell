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

/* For the server that asked last, until the window closes: every folder would ask again. */
static WCHAR s_szOrigin[NETORIGIN_CCH];
static NETWHO s_who;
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

BOOL
NetWhoKnown(LPCWSTR pszOrigin, NETWHO *pWho)
{
   BOOL bKnown;

   Spin_Take(&s_nLock);
   bKnown = s_szOrigin[0] && lstrcmpiW(pszOrigin, s_szOrigin) == 0;
   if (bKnown)
      *pWho = s_who;
   Spin_Give(&s_nLock);
   return bKnown;
}

VOID
NetWhoWipe(NETWHO *pWho)
{
   SecureZeroMemory(pWho, sizeof(*pWho));
}

static VOID
Learn(LPCWSTR pszOrigin, const NETWHO *pWho)
{
   Spin_Take(&s_nLock);
   s_who = *pWho;
   lstrcpynW(s_szOrigin, pszOrigin, COUNTOF(s_szOrigin));
   Spin_Give(&s_nLock);
}

/* They were wrong. What another server was given meanwhile stays. */
static VOID
Unlearn(LPCWSTR pszOrigin)
{
   Spin_Take(&s_nLock);
   if (lstrcmpiW(pszOrigin, s_szOrigin) == 0) {
      s_szOrigin[0] = CHAR_NULL;
      NetWhoWipe(&s_who);
   }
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
