/********************************************************************

   wfnetvault.c

   Name and password on Windows 2000: see wfnetvault.h.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetvault.h"
#include "wfnetwho.h"
#include "../../src/dialogs/editkeys.h"

#include <shlwapi.h>
#include <wincrypt.h>

#define SECTION         L"NetworkPasswords"
#define BOTH_CCH        1024                       /* name and password, each with a zero at its end */
#define BLOB_CB         4096

typedef struct {
   LPCWSTR pszText, pszCaption;
   LPWSTR pszUser, pszPassword;
   INT cchUser, cchPassword;
} WHOBOX;

static enum { KEEP_ASITIS, KEEP_YES, KEEP_NO } s_nKeep;      /* what the user wanted the last time */

/* ---- What is kept ---- */

/* The server is part of the key: moved to the line of another server, the password cannot be read. */
static VOID
ServerBlob(LPCWSTR pszOrigin, LPWSTR pszLower, DATA_BLOB *pBlob)
{
   lstrcpynW(pszLower, pszOrigin, NETORIGIN_CCH);
   CharLowerW(pszLower);
   pBlob->pbData = (BYTE *)pszLower;
   pBlob->cbData = lstrlenW(pszLower) * sizeof(WCHAR);
}

static VOID
Forget(LPCWSTR pszOrigin)
{
   WritePrivateProfileStringW(SECTION, pszOrigin, NULL, szTheINIFile);
}

static VOID
Keep(LPCWSTR pszOrigin, LPCWSTR pszUser, LPCWSTR pszPassword)
{
   static const WCHAR szDigits[] = L"0123456789ABCDEF";
   WCHAR szLower[NETORIGIN_CCH], szBoth[BOTH_CCH];
   DATA_BLOB in, out, server;
   INT cchUser = lstrlenW(pszUser) + 1, cchPassword = lstrlenW(pszPassword) + 1;
   LPWSTR pszHex;
   DWORD i;

   Forget(pszOrigin);
   if (cchUser + cchPassword > BOTH_CCH)
      return;
   CopyMemory(szBoth, pszUser, cchUser * sizeof(WCHAR));
   CopyMemory(szBoth + cchUser, pszPassword, cchPassword * sizeof(WCHAR));
   in.pbData = (BYTE *)szBoth;
   in.cbData = (cchUser + cchPassword) * sizeof(WCHAR);
   ServerBlob(pszOrigin, szLower, &server);
   if (CryptProtectData(&in, L"PMShell", &server, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
      pszHex = out.cbData <= BLOB_CB ? LocalAlloc(LPTR, (out.cbData * 2 + 1) * sizeof(WCHAR)) : NULL;
      if (pszHex) {
         for (i = 0; i < out.cbData; i++) {
            pszHex[i * 2] = szDigits[out.pbData[i] >> 4];
            pszHex[i * 2 + 1] = szDigits[out.pbData[i] & 15];
         }
         WritePrivateProfileStringW(SECTION, pszOrigin, pszHex, szTheINIFile);
         LocalFree(pszHex);
      }
      LocalFree(out.pbData);
   }
   SecureZeroMemory(szBoth, sizeof(szBoth));
}

static INT
Digit(WCHAR ch)
{
   return ch >= L'0' && ch <= L'9' ? ch - L'0' : ch >= L'A' && ch <= L'F' ? ch - L'A' + 10 : -1;
}

/* Both out of what was decrypted, which is taken for nothing more than some bytes. */
static BOOL
Split(const DATA_BLOB *pBlob, LPWSTR pszUser, INT cchUser, LPWSTR pszPassword, INT cchPassword)
{
   LPCWSTR psz = (LPCWSTR)pBlob->pbData;
   INT i, cch = pBlob->cbData / sizeof(WCHAR), cchFirst;

   for (i = 0; i < cch && psz[i]; i++)
      ;
   cchFirst = i + 1;
   if (cchFirst >= cch || cchFirst > cchUser || cch - cchFirst > cchPassword || psz[cch - 1])
      return FALSE;
   lstrcpynW(pszUser, psz, cchUser);
   lstrcpynW(pszPassword, psz + cchFirst, cchPassword);
   return TRUE;
}

static BOOL
Recall(LPCWSTR pszOrigin, LPWSTR pszUser, INT cchUser, LPWSTR pszPassword, INT cchPassword)
{
   LPWSTR pszHex = LocalAlloc(LPTR, (BLOB_CB * 2 + 2) * sizeof(WCHAR));
   WCHAR szLower[NETORIGIN_CCH];
   DATA_BLOB in, out, server;
   BOOL bDone = FALSE;
   INT nHigh, nLow;
   DWORD i, cch;

   if (!pszHex)
      return FALSE;
   cch = GetPrivateProfileStringW(SECTION, pszOrigin, L"", pszHex, BLOB_CB * 2 + 2, szTheINIFile);
   in.pbData = (BYTE *)pszHex;                     /* half as long, so it fits in front of what is still to be read */
   in.cbData = cch / 2;
   for (i = 0; i < in.cbData; i++) {
      nHigh = Digit(pszHex[i * 2]);
      nLow = Digit(pszHex[i * 2 + 1]);
      if (nHigh < 0 || nLow < 0)
         break;
      in.pbData[i] = (BYTE)(nHigh << 4 | nLow);
   }
   ServerBlob(pszOrigin, szLower, &server);
   if (i && i == in.cbData && CryptUnprotectData(&in, NULL, &server, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
      bDone = Split(&out, pszUser, cchUser, pszPassword, cchPassword);
      SecureZeroMemory(out.pbData, out.cbData);
      LocalFree(out.pbData);
   }
   LocalFree(pszHex);
   return bDone;
}

/* ---- The question ---- */

static INT_PTR CALLBACK
WhoDlgProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
   WHOBOX *pBox = (WHOBOX *)GetWindowLongPtr(hwnd, DWLP_USER);

   switch (uMsg) {
   case WM_INITDIALOG:
      if (pBox)
         return TRUE;            /* not from Windows */
      pBox = (WHOBOX *)lParam;
      SetWindowLongPtr(hwnd, DWLP_USER, lParam);
      SetWindowText(hwnd, pBox->pszCaption);
      SetDlgItemText(hwnd, IDC_NET_STATUS, pBox->pszText);
      SendDlgItemMessage(hwnd, IDC_NET_USER, EM_LIMITTEXT, pBox->cchUser - 1, 0);
      SendDlgItemMessage(hwnd, IDC_NET_PASSWORD, EM_LIMITTEXT, pBox->cchPassword - 1, 0);
      SetDlgItemText(hwnd, IDC_NET_USER, pBox->pszUser);
      CheckDlgButton(hwnd, IDC_NET_REMEMBER, s_nKeep == KEEP_YES ? BST_CHECKED : BST_UNCHECKED);
      SetForegroundWindow(hwnd);
      if (!pBox->pszUser[0])
         return TRUE;
      SetFocus(GetDlgItem(hwnd, IDC_NET_PASSWORD));
      return FALSE;

   case WM_COMMAND:
      if (LOWORD(wParam) == IDCANCEL)
         EndDialog(hwnd, IDCANCEL);
      else if (LOWORD(wParam) == IDOK) {
         GetDlgItemText(hwnd, IDC_NET_USER, pBox->pszUser, pBox->cchUser);
         GetDlgItemText(hwnd, IDC_NET_PASSWORD, pBox->pszPassword, pBox->cchPassword);
         s_nKeep = IsDlgButtonChecked(hwnd, IDC_NET_REMEMBER) == BST_CHECKED ? KEEP_YES : KEEP_NO;
         EndDialog(hwnd, IDOK);
      }
      return TRUE;
   }
   return FALSE;
}

DWORD
NetVaultAsk(HWND hwnd, LPCWSTR pszOrigin, LPCWSTR pszText, LPCWSTR pszCaption, BOOL bAgain, LPWSTR pszUser,
   INT cchUser, LPWSTR pszPassword, INT cchPassword)
{
   WHOBOX box;

   if (!bAgain && Recall(pszOrigin, pszUser, cchUser, pszPassword, cchPassword)) {
      s_nKeep = KEEP_ASITIS;
      return NO_ERROR;
   }
   box.pszText = pszText;
   box.pszCaption = pszCaption;
   box.pszUser = pszUser;
   box.cchUser = cchUser;
   box.pszPassword = pszPassword;
   box.cchPassword = cchPassword;
   EditKeys_Start();                               /* this may be a thread of its own */
   return DialogBoxParam(hAppInstance, L"NETWHODLG", hwnd, WhoDlgProc, (LPARAM)&box) == IDOK ? NO_ERROR :
      ERROR_CANCELLED;
}

VOID
NetVaultConfirm(LPCWSTR pszOrigin, LPCWSTR pszUser, LPCWSTR pszPassword, BOOL bRight)
{
   if (bRight && s_nKeep == KEEP_YES)
      Keep(pszOrigin, pszUser, pszPassword);
   else if (!bRight || s_nKeep == KEEP_NO)
      Forget(pszOrigin);
}
