/********************************************************************

   wfnetclip.c

   Copy and paste for files on servers: see wfnetclip.h.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetclip.h"
#include "wfnetplace.h"
#include "wfnetsave.h"
#include "wfnetweb.h"
#include "wfnetwork.h"

#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>

/* The address and the name, each with a zero at its end. */
static UINT
ServerFormat(VOID)
{
   return RegisterClipboardFormatW(L"PMShell file on a server");
}

/* Another program may have it open just now, as those do that keep what is copied. */
static BOOL
Open(HWND hwnd)
{
   INT i;

   for (i = 0; !OpenClipboard(hwnd); i++) {
      if (i == 10)
         return FALSE;
      Sleep(50);
   }
   return TRUE;
}

static BOOL
Put(UINT uFormat, LPCWSTR pszAddress, LPCWSTR pszName)
{
   SIZE_T cch = lstrlenW(pszAddress) + 1, cchName = pszName ? lstrlenW(pszName) + 1 : 0;
   HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, (cch + cchName) * sizeof(WCHAR));
   LPWSTR psz = hMem ? GlobalLock(hMem) : NULL;

   if (psz) {
      CopyMemory(psz, pszAddress, cch * sizeof(WCHAR));
      if (pszName)
         CopyMemory(psz + cch, pszName, cchName * sizeof(WCHAR));
      GlobalUnlock(hMem);
      if (SetClipboardData(uFormat, hMem))
         return TRUE;
   }
   if (hMem)
      GlobalFree(hMem);
   return FALSE;
}

BOOL
NetClipCopy(HWND hwnd, LPCWSTR pszAddress, LPCWSTR pszName)
{
   BOOL bDone;

   if (!Open(hwnd))
      return FALSE;
   EmptyClipboard();
   bDone = Put(CF_UNICODETEXT, pszAddress, NULL) && (!pszName || Put(ServerFormat(), pszAddress, pszName));
   CloseClipboard();
   return bDone;
}

BOOL
NetClipIs(VOID)
{
   return IsClipboardFormatAvailable(ServerFormat());
}

/* Any program can have put it there, so nothing is taken for granted. */
static BOOL
Read(LPCWSTR psz, SIZE_T cch, LPWSTR pszAddress, LPWSTR pszName)
{
   SIZE_T i, cchAddress = 0;

   for (i = 0; i < cch && psz[i]; i++)
      ;
   cchAddress = i;
   for (i++; i < cch && psz[i]; i++)
      ;
   if (i >= cch || cchAddress >= NETPATH_CCH || i - cchAddress > NETTITLE_CCH)
      return FALSE;
   lstrcpynW(pszAddress, psz, NETPATH_CCH);
   lstrcpynW(pszName, psz + cchAddress + 1, NETTITLE_CCH);
   return pszName[0] && NetWebIs(pszAddress);
}

BOOL
NetClipGet(HWND hwnd, LPWSTR pszAddress, LPWSTR pszName)
{
   HGLOBAL hMem;
   LPCWSTR psz;
   BOOL bRead = FALSE;

   if (!Open(hwnd))
      return FALSE;
   hMem = GetClipboardData(ServerFormat());
   psz = hMem ? GlobalLock(hMem) : NULL;
   if (psz) {
      bRead = Read(psz, GlobalSize(hMem) / sizeof(WCHAR), pszAddress, pszName);
      GlobalUnlock(hMem);
   }
   CloseClipboard();
   return bRead;
}

VOID
NetClipPaste(HWND hwnd, LPCWSTR pszFolder)
{
   WCHAR szAddress[NETPATH_CCH], szName[NETTITLE_CCH];
   DWORD dwError;

   if (!NetClipGet(hwnd, szAddress, szName))
      return;
   dwError = NetSave(hwnd, szAddress, szName, pszFolder);
   if (dwError)
      NetworkShowError(hwnd, IDS_NET_CANNOTSAVE, dwError, szName);
}

LPWSTR
NetClipFiles(HWND hwnd)
{
   LPWSTR pszPaths = NULL, psz;
   HDROP hDrop;
   UINT i, c, cch = 1;

   if (!Open(hwnd))
      return NULL;
   hDrop = GetClipboardData(CF_HDROP);
   c = hDrop ? DragQueryFileW(hDrop, 0xFFFFFFFF, NULL, 0) : 0;
   for (i = 0; i < c; i++)
      cch += DragQueryFileW(hDrop, i, NULL, 0) + 1;
   if (c)
      pszPaths = LocalAlloc(LPTR, cch * sizeof(WCHAR));
   for (i = 0, psz = pszPaths; pszPaths && i < c; i++)
      psz += DragQueryFileW(hDrop, i, psz, (UINT)(cch - (psz - pszPaths))) + 1;
   CloseClipboard();
   return pszPaths;
}

BOOL
NetClipCopyFiles(HWND hwnd, LPCWSTR pszPaths)
{
   LPCWSTR psz;
   HGLOBAL hMem;
   DROPFILES *pDrop;
   BOOL bDone = FALSE;
   SIZE_T cb;

   for (psz = pszPaths; *psz; psz += lstrlenW(psz) + 1)
      ;
   cb = (psz + 1 - pszPaths) * sizeof(WCHAR);
   hMem = GlobalAlloc(GHND, sizeof(DROPFILES) + cb);
   pDrop = hMem ? GlobalLock(hMem) : NULL;
   if (pDrop) {
      pDrop->pFiles = sizeof(DROPFILES);
      pDrop->fWide = TRUE;
      CopyMemory(pDrop + 1, pszPaths, cb);
      GlobalUnlock(hMem);
      if (Open(hwnd)) {
         EmptyClipboard();
         bDone = SetClipboardData(CF_HDROP, hMem) != NULL;
         CloseClipboard();
      }
   }
   if (hMem && !bDone)
      GlobalFree(hMem);
   return bDone;
}
