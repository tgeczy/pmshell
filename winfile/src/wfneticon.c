/********************************************************************

   wfneticon.c

   The icon beside the clock: see wfneticon.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfneticon.h"

#include <shellapi.h>

#define ICON_ID         1
#ifndef NIN_BALLOONUSERCLICK
#define NIN_BALLOONUSERCLICK  (WM_USER + 5)
#endif

static NOTIFYICONDATAW s_nid;             /* hWnd is NULL while there is none */

static VOID
Tell(DWORD dwMessage, UINT uFlags)
{
   s_nid.uFlags = uFlags;
   Shell_NotifyIconW(dwMessage, &s_nid);
}

VOID
NetIconShow(HWND hwnd, UINT uMsg, LPCWSTR pszWords)
{
   BOOL bNew = !s_nid.hWnd;

   if (!bNew && lstrcmpW(pszWords, s_nid.szTip) == 0)
      return;
   s_nid.cbSize = NOTIFYICONDATAW_V2_SIZE;            /* what Windows 2000 knows */
   s_nid.hWnd = hwnd;
   s_nid.uID = ICON_ID;
   s_nid.uCallbackMessage = uMsg;
   if (!s_nid.hIcon)
      s_nid.hIcon = LoadImage(hAppInstance, L"TRANSFERICON", IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
         GetSystemMetrics(SM_CYSMICON), 0);
   lstrcpynW(s_nid.szTip, pszWords, COUNTOF(s_nid.szTip));
   if (bNew)
      Tell(NIM_ADD, NIF_MESSAGE | NIF_ICON | NIF_TIP);
   else
      Tell(NIM_MODIFY, NIF_TIP);
}

BOOL
NetIconIsClick(LPARAM lParam)
{
   return lParam == WM_LBUTTONUP || lParam == WM_RBUTTONUP || lParam == NIN_BALLOONUSERCLICK;
}

VOID
NetIconTell(LPCWSTR pszTitle, LPCWSTR pszText, BOOL bError)
{
   if (!s_nid.hWnd)
      return;
   lstrcpynW(s_nid.szInfoTitle, pszTitle, COUNTOF(s_nid.szInfoTitle));
   lstrcpynW(s_nid.szInfo, pszText, COUNTOF(s_nid.szInfo));
   s_nid.dwInfoFlags = bError ? NIIF_ERROR : NIIF_INFO;
   Tell(NIM_MODIFY, NIF_INFO);
}

VOID
NetIconHide(VOID)
{
   if (!s_nid.hWnd)
      return;
   Tell(NIM_DELETE, 0);
   DestroyIcon(s_nid.hIcon);
   ZeroMemory(&s_nid, sizeof(s_nid));
}

BOOL
NetIconIsNewBar(UINT uMsg)
{
   static UINT s_uMsg;

   if (!s_uMsg)
      s_uMsg = RegisterWindowMessage(L"TaskbarCreated");
   if (uMsg != s_uMsg)
      return FALSE;
   if (s_nid.hWnd)
      Tell(NIM_ADD, NIF_MESSAGE | NIF_ICON | NIF_TIP);
   return TRUE;
}
