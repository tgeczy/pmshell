/********************************************************************

   wfnetweb.c

   Folders on a web server: see wfnetweb.h.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetweb.h"
#include "../../src/version.h"
#include "../../src/update/http.h"
#include "../../src/apps/frontpass.h"

#include <shlwapi.h>
#include <wincred.h>

#define PAGE_MAX        (8 * 1024 * 1024)
#define STEPS_MAX       12                /* sent on, or asked again */
#define E_STATUS        0x20000000        /* and the answer of the server */
#define E_NOTALIST      0x20010000
#define E_WEB_FIRST     12000             /* the errors of WinHTTP */
#define E_WEB_LAST      12999
#define ORIGIN_CCH      300

typedef struct {
   HWND hwnd;
   UINT uMsg;
   WPARAM nJob;
   WCHAR szUrl[NETPATH_CCH];
} JOB;

/* Who we are on the server that asked last, until File Manager's window closes: every folder would ask again. */
static WCHAR s_szOrigin[ORIGIN_CCH];
static WCHAR s_szUser[CREDUI_MAX_USERNAME_LENGTH + 1], s_szPassword[CREDUI_MAX_PASSWORD_LENGTH + 1];
static volatile LONG s_nWanted;

typedef DWORD (WINAPI *PROMPTPROC)(PCREDUI_INFOW, PCWSTR, PCtxtHandle, DWORD, PWSTR, ULONG, PWSTR, ULONG, BOOL *, DWORD);
typedef DWORD (WINAPI *CONFIRMPROC)(PCWSTR, BOOL);
typedef VOID (*ANYPROC)(VOID);

BOOL
NetWebIs(LPCWSTR pszPath)
{
   return StrCmpNIW(pszPath, L"https://", 8) == 0 || StrCmpNIW(pszPath, L"http://", 7) == 0;
}

/* "https://host:port" of an address. */
static VOID
GetOrigin(LPCWSTR pszUrl, LPWSTR pszOrigin)
{
   LPWSTR psz;

   lstrcpynW(pszOrigin, pszUrl, ORIGIN_CCH);
   psz = StrStrW(pszOrigin, L"//");
   if (psz && (psz = StrPBrkW(psz + 2, L"/?#")) != NULL)
      *psz = CHAR_NULL;
}

/* ---- Who are you? ---- */

/* Not there on Windows 2000. */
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

/* Windows keeps the password only if the box is ticked, and only once the server has taken it. */
static VOID
Confirm(LPCWSTR pszOrigin, BOOL bRight)
{
   CONFIRMPROC pfnConfirm = (CONFIRMPROC)CredUI("CredUIConfirmCredentialsW");
   WCHAR szTarget[ORIGIN_CCH + 16];

   Target(szTarget, COUNTOF(szTarget), pszOrigin);
   if (pfnConfirm)
      pfnConfirm(szTarget, bRight);
}

static DWORD
AskWho(HWND hwnd, LPCWSTR pszOrigin, BOOL bAgain)
{
   PROMPTPROC pfnPrompt = (PROMPTPROC)CredUI("CredUIPromptForCredentialsW");
   WCHAR szTarget[ORIGIN_CCH + 16], szFormat[256], szAsk[ORIGIN_CCH + 512], szCaption[CREDUI_MAX_CAPTION_LENGTH];
   DWORD dwFlags = CREDUI_FLAGS_GENERIC_CREDENTIALS | CREDUI_FLAGS_EXPECT_CONFIRMATION |
      CREDUI_FLAGS_SHOW_SAVE_CHECK_BOX;
   DWORD dwError;
   CREDUI_INFOW ui;
   BOOL bSave = FALSE, bOpen = StrCmpNIW(pszOrigin, L"http://", 7) == 0;

   if (!pfnPrompt)
      return ERROR_CALL_NOT_IMPLEMENTED;
   if (bAgain)
      dwFlags |= CREDUI_FLAGS_INCORRECT_PASSWORD | CREDUI_FLAGS_ALWAYS_SHOW_UI;

   LoadString(hAppInstance, IDS_NET_ASKWHO, szFormat, COUNTOF(szFormat));
   wnsprintfW(szAsk, COUNTOF(szAsk), szFormat, pszOrigin);
   /* The title has all of it too: a screen reader reads that, but not the text. */
   LoadString(hAppInstance, bOpen ? IDS_NET_SIGNINOPEN : IDS_NET_SIGNIN, szFormat, COUNTOF(szFormat));
   wnsprintfW(szCaption, COUNTOF(szCaption), szFormat, StrStrW(pszOrigin, L"//") + 2);
   if (bOpen && LoadString(hAppInstance, IDS_NET_NOTSECRET, szFormat, COUNTOF(szFormat)))
      StrCatBuffW(szAsk, szFormat, COUNTOF(szAsk));

   ZeroMemory(&ui, sizeof(ui));
   ui.cbSize = sizeof(ui);
   ui.hwndParent = hwnd;
   ui.pszMessageText = szAsk;
   ui.pszCaptionText = szCaption;
   Target(szTarget, COUNTOF(szTarget), pszOrigin);
   s_szOrigin[0] = s_szPassword[0] = CHAR_NULL;
   dwError = pfnPrompt(&ui, szTarget, NULL, 0, s_szUser, COUNTOF(s_szUser), s_szPassword, COUNTOF(s_szPassword), &bSave,
      dwFlags);
   if (dwError == NO_ERROR)
      lstrcpynW(s_szOrigin, pszOrigin, COUNTOF(s_szOrigin));
   else
      SecureZeroMemory(s_szPassword, sizeof(s_szPassword));
   return dwError;
}

/* ---- Getting the page ---- */

/* The page, and in pszUrl where it is. */
static DWORD
GetPage(const JOB *pJob, LPWSTR pszUrl, HTTPGET *pGet)
{
   WCHAR szEnd[NETPATH_CCH], szOrigin[ORIGIN_CCH], szConfirm[ORIGIN_CCH] = L"";
   DWORD dwError = ERROR_CANCELLED;
   BOOL bNamed;
   INT i;

   for (i = 0; i < STEPS_MAX && pJob->nJob == (WPARAM)s_nWanted; i++) {
      GetOrigin(pszUrl, szOrigin);
      bNamed = s_szOrigin[0] && lstrcmpiW(szOrigin, s_szOrigin) == 0;

      ZeroMemory(pGet, sizeof(*pGet));
      pGet->pszUrl = pszUrl;
      pGet->pszAgent = L"PMShell/" TEXT(VER_STRING);
      pGet->pszUser = bNamed ? s_szUser : NULL;
      pGet->pszPassword = s_szPassword;
      pGet->cbMax = PAGE_MAX;
      pGet->pszEnd = szEnd;
      pGet->cchEnd = COUNTOF(szEnd);
      szEnd[0] = CHAR_NULL;
      dwError = Http_Get(pGet);

      if (szEnd[0])
         lstrcpynW(pszUrl, szEnd, NETPATH_CCH);
      if (dwError >= 300 && dwError < 400 && szEnd[0] && NetWebIs(szEnd))
         continue;
      if (szConfirm[0]) {
         Confirm(szConfirm, dwError != 401);
         szConfirm[0] = CHAR_NULL;
      }
      if (dwError != 401 || pJob->nJob != (WPARAM)s_nWanted)
         break;

      /* Sent on to a server that already knows us. */
      GetOrigin(pszUrl, szOrigin);
      if (!bNamed && s_szOrigin[0] && lstrcmpiW(szOrigin, s_szOrigin) == 0)
         continue;
      dwError = AskWho(pJob->hwnd, szOrigin, bNamed);
      if (dwError == ERROR_CALL_NOT_IMPLEMENTED)
         dwError = 401;
      if (dwError != NO_ERROR)
         break;
      lstrcpynW(szConfirm, szOrigin, COUNTOF(szConfirm));
   }
   return dwError >= 300 && dwError < 600 ? E_STATUS | dwError : dwError;
}

static DWORD WINAPI
JobThread(LPVOID pv)
{
   JOB *pJob = pv;
   NETPAGE *pPage = LocalAlloc(LPTR, sizeof(*pPage));
   HTTPGET get;
   LPSTR pszPage;
   BOOL bList;

   if (pPage) {
      ZeroMemory(&get, sizeof(get));
      pPage->dwError = GetPage(pJob, pJob->szUrl, &get);
      lstrcpynW(pPage->szUrl, pJob->szUrl, COUNTOF(pPage->szUrl));
      if (!pPage->dwError) {
         pszPage = LocalAlloc(LPTR, get.cb + 1);
         if (pszPage) {
            CopyMemory(pszPage, get.pb, get.cb);
            pPage->pEntries = NetIndexRead(pszPage, pPage->szUrl, &pPage->cEntries, &bList);
            if (!bList)
               pPage->dwError = E_NOTALIST;
            LocalFree(pszPage);
         }
         else
            pPage->dwError = ERROR_NOT_ENOUGH_MEMORY;
      }
      if (get.pb)
         HeapFree(GetProcessHeap(), 0, get.pb);
      if (!PostMessage(pJob->hwnd, pJob->uMsg, pJob->nJob, (LPARAM)pPage))
         NetWebFree(pPage);
   }
   LocalFree(pJob);
   return 0;
}

VOID
NetWebFree(NETPAGE *pPage)
{
   LocalFree(pPage->pEntries);
   LocalFree(pPage);
}

VOID
NetWebForget(VOID)
{
   InterlockedExchange(&s_nWanted, 0);
}

BOOL
NetWebList(HWND hwnd, UINT uMsg, WPARAM nJob, LPCWSTR pszUrl)
{
   JOB *pJob = LocalAlloc(LPTR, sizeof(*pJob));
   HANDLE hThread;

   if (!pJob)
      return FALSE;
   pJob->hwnd = hwnd;
   pJob->uMsg = uMsg;
   pJob->nJob = nJob;
   lstrcpynW(pJob->szUrl, pszUrl, COUNTOF(pJob->szUrl));
   InterlockedExchange(&s_nWanted, (LONG)nJob);
   hThread = CreateThread(NULL, 0, JobThread, pJob, 0, NULL);
   if (!hThread) {
      LocalFree(pJob);
      return FALSE;
   }
   CloseHandle(hThread);
   return TRUE;
}

BOOL
NetWebError(DWORD dwError, LPWSTR pszText, INT cch)
{
   WCHAR szFormat[256];
   UINT ids = IDS_NET_HTTPERROR;

   if (dwError >= E_WEB_FIRST && dwError <= E_WEB_LAST)
      return FormatMessage(FORMAT_MESSAGE_FROM_HMODULE | FORMAT_MESSAGE_IGNORE_INSERTS, GetModuleHandleW(L"winhttp.dll"),
         dwError, 0, pszText, cch, NULL) != 0;
   if (dwError == E_NOTALIST)
      ids = IDS_NET_NOTALIST;
   else if (!(dwError & E_STATUS))
      return FALSE;
   else if ((dwError & 0xFFFF) == 404)
      ids = IDS_NET_NOPAGE;
   else if ((dwError & 0xFFFF) == 401 || (dwError & 0xFFFF) == 403)
      ids = IDS_NET_NOTALLOWED;

   if (!LoadString(hAppInstance, ids, szFormat, COUNTOF(szFormat)))
      return FALSE;
   wnsprintfW(pszText, cch, szFormat, dwError & 0xFFFF);
   return TRUE;
}

/* ---- Opening a file ---- */

static BOOL
IsPlayed(LPCWSTR pszUrl)
{
   static const WCHAR szTypes[] = L".mp3.ogg.oga.opus.flac.wav.m4a.m4b.aac.ac3.wma.aif.aiff.ape.mka.mid.midi.spx.mod.xm"
      L".it.s3m.m3u.m3u8.pls.asx.mp4.m4v.mkv.avi.webm.ogv.mov.wmv.mpg.mpeg.ts.";
   WCHAR szType[12];
   LPCWSTR psz = StrRChrW(pszUrl, NULL, L'.');

   if (!psz || lstrlenW(psz) > 8)
      return FALSE;
   wnsprintfW(szType, COUNTOF(szType), L"%s.", psz);
   return StrStrIW(szTypes, szType) != NULL;
}

/* The program itself, and not one that only asks which program it shall be. Apps of the Store have none. */
static BOOL
PlayIt(LPCWSTR pszUrl)
{
   WCHAR szExe[MAX_PATH], szCommand[MAX_PATH + NETPATH_CCH + 8];
   DWORD cch = COUNTOF(szExe);
   STARTUPINFO si;
   PROCESS_INFORMATION pi;

   if (FAILED(AssocQueryStringW(0, ASSOCSTR_EXECUTABLE, StrRChrW(pszUrl, NULL, L'.'), L"open", szExe, &cch)) ||
      !PathFileExistsW(szExe) || lstrcmpiW(PathFindFileNameW(szExe), L"OpenWith.exe") == 0 ||
      lstrcmpiW(PathFindFileNameW(szExe), L"rundll32.exe") == 0)
      return FALSE;

   /* No address has a quotation mark in it: see WriteLink in wfnetindex.c. */
   lstrcpynW(szCommand, L"\"", COUNTOF(szCommand));
   StrCatBuffW(szCommand, szExe, COUNTOF(szCommand));
   StrCatBuffW(szCommand, L"\" \"", COUNTOF(szCommand));
   StrCatBuffW(szCommand, pszUrl, COUNTOF(szCommand));
   StrCatBuffW(szCommand, L"\"", COUNTOF(szCommand));
   ZeroMemory(&si, sizeof(si));
   si.cb = sizeof(si);
   if (!CreateProcess(szExe, szCommand, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
      return FALSE;
   CloseHandle(pi.hThread);
   CloseHandle(pi.hProcess);
   return TRUE;
}

BOOL
NetWebOpen(HWND hwnd, LPCWSTR pszUrl)
{
   if (!NetWebIs(pszUrl))
      return FALSE;
   FrontPass_Give();
   return (IsPlayed(pszUrl) && PlayIt(pszUrl)) ||
      (INT_PTR)ShellExecuteW(hwnd, NULL, pszUrl, NULL, NULL, SW_SHOWNORMAL) > 32;
}
