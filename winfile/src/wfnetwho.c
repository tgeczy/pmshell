/********************************************************************

   wfnetwho.c

   Name and password for a server: see wfnetwho.h.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetwho.h"
#include "wfnetvault.h"

#include <shlwapi.h>
#include <wincred.h>

/* For the server that asked last, until the window closes: every folder would ask again. */
static WCHAR s_szOrigin[NETORIGIN_CCH];
static WCHAR s_szUser[CREDUI_MAX_USERNAME_LENGTH + 1], s_szPassword[CREDUI_MAX_PASSWORD_LENGTH + 1];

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
NetWhoKnown(LPCWSTR pszOrigin, LPCWSTR *ppszUser, LPCWSTR *ppszPassword)
{
   if (!s_szOrigin[0] || lstrcmpiW(pszOrigin, s_szOrigin) != 0)
      return FALSE;
   *ppszUser = s_szUser;
   *ppszPassword = s_szPassword;
   return TRUE;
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
NetWhoConfirm(LPCWSTR pszOrigin, BOOL bRight)
{
   CONFIRMPROC pfnConfirm = (CONFIRMPROC)CredUI("CredUIConfirmCredentialsW");
   WCHAR szTarget[NETORIGIN_CCH + 16];

   Target(szTarget, COUNTOF(szTarget), pszOrigin);
   if (pfnConfirm)
      pfnConfirm(szTarget, bRight);
   else
      NetVaultConfirm(pszOrigin, s_szUser, s_szPassword, bRight);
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
   DWORD dwError;
   BOOL bSave = FALSE;

   if (bAgain)
      dwFlags |= CREDUI_FLAGS_INCORRECT_PASSWORD | CREDUI_FLAGS_ALWAYS_SHOW_UI;
   else
      lstrcpynW(s_szUser, pszAt ? pszHost : L"", pszAt ? (INT)min(pszAt - pszHost + 1, COUNTOF(s_szUser)) : 1);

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
   s_szOrigin[0] = s_szPassword[0] = CHAR_NULL;
   if (pfnPrompt)
      dwError = pfnPrompt(&ui, szTarget, NULL, 0, s_szUser, COUNTOF(s_szUser), s_szPassword, COUNTOF(s_szPassword),
         &bSave, dwFlags);
   else
      dwError = NetVaultAsk(hwnd, pszOrigin, szAsk, szCaption, bAgain, s_szUser, COUNTOF(s_szUser), s_szPassword,
         COUNTOF(s_szPassword));
   if (dwError == NO_ERROR)
      lstrcpynW(s_szOrigin, pszOrigin, COUNTOF(s_szOrigin));
   else
      SecureZeroMemory(s_szPassword, sizeof(s_szPassword));
   return dwError;
}
