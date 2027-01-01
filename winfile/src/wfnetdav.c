/********************************************************************

   wfnetdav.c

   WebDAV: see wfnetdav.h.

   The answer is XML, with one "response" for the folder itself and one for
   each thing in it. Of the address in it only the last step is taken: the
   rest may name another server, if there is one in between.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetdav.h"

#include <shlwapi.h>

#define BLANKS    " \t\r\n"

typedef struct {
   WCHAR szHref[NETPATH_CCH];
   BOOL bFolder;
   LONGLONG cb;                  /* -1 if it is not told */
   FILETIME ft;                  /* 0 if it is not told */
} RESPONSE;

VOID
NetDavAsk(HTTPGET *pGet)
{
   pGet->pszMethod = L"PROPFIND";
   pGet->pszHeaders = L"Depth: 1\r\nContent-Type: application/xml; charset=\"utf-8\"\r\n";
   pGet->pszBody = "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n<propfind xmlns=\"DAV:\"><prop><resourcetype/>"
      "<getcontentlength/><getlastmodified/></prop></propfind>";
}

/* "Wed, 30 Dec 2026 18:58:25 GMT", as the time here. */
static VOID
ReadDate(LPCSTR psz, FILETIME *pft)
{
   static const CHAR szMonths[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
   CHAR szMonth[4];
   SYSTEMTIME st;
   FILETIME ft;
   LPCSTR pszMonth;

   ZeroMemory(&st, sizeof(st));
   if ((psz = StrChrA(psz, ',')) == NULL)
      return;
   psz += 1 + StrSpnA(psz + 1, BLANKS);
   st.wDay = (WORD)StrToIntA(psz);
   if ((psz = StrChrA(psz, ' ')) == NULL)
      return;
   lstrcpynA(szMonth, ++psz, sizeof(szMonth));
   pszMonth = StrStrA(szMonths, szMonth);
   if (!pszMonth || (psz = StrChrA(psz, ' ')) == NULL)
      return;
   st.wMonth = (WORD)((pszMonth - szMonths) / 3 + 1);
   st.wYear = (WORD)StrToIntA(++psz);
   if ((psz = StrChrA(psz, ' ')) != NULL) {
      st.wHour = (WORD)StrToIntA(++psz);
      if ((psz = StrChrA(psz, ':')) != NULL)
         st.wMinute = (WORD)StrToIntA(psz + 1);
   }
   if (SystemTimeToFileTime(&st, &ft))
      FileTimeToLocalFileTime(&ft, pft);
}

/* What stands in front of the path goes, and the slashes at the end. */
static LPWSTR
PathOf(LPWSTR pszUrl)
{
   LPWSTR psz = StrStrW(pszUrl, L"://");
   INT cch;

   if (psz) {
      psz = StrChrW(psz + 3, L'/');
      if (!psz)
         return pszUrl + lstrlenW(pszUrl);
   }
   else
      psz = pszUrl;
   for (cch = lstrlenW(psz); cch && psz[cch - 1] == L'/'; cch--)
      psz[cch - 1] = CHAR_NULL;
   return psz;
}

/* One line of the list, out of the last step of its address. */
static BOOL
MakeEntry(LPCWSTR pszFolder, LPCWSTR pszPath, const RESPONSE *pResponse, NETENTRY *pEntry)
{
   LPCWSTR pszLast = StrRChrW(pszPath, NULL, L'/');

   pszLast = pszLast ? pszLast + 1 : pszPath;
   ZeroMemory(pEntry, sizeof(*pEntry));
   if (!*pszLast || StrPBrkW(pszLast, L"?#") || lstrlenW(pszFolder) + lstrlenW(pszLast) + 2 > NETPATH_CCH)
      return FALSE;
   pEntry->bFolder = pResponse->bFolder;
   wnsprintfW(pEntry->szUrl, NETPATH_CCH, L"%s%s%s", pszFolder, pszLast, pResponse->bFolder ? L"/" : L"");
   NetIndexName(pEntry->szUrl, pEntry->szName, NETTITLE_CCH);
   NetIndexAbout(pEntry, pResponse->cb, &pResponse->ft);
   return pEntry->szName[0] && lstrcmpW(pEntry->szName, L".") != 0 && lstrcmpW(pEntry->szName, L"..") != 0;
}

/* The next tag: its name without what stands before the colon, and the text behind it. FALSE at the end. */
static BOOL
NextTag(LPCSTR *ppsz, LPSTR pszName, INT cchName, LPCSTR *ppszText)
{
   LPCSTR psz = StrChrA(*ppsz, '<'), pszEnd, pszColon;
   INT cch;

   if (!psz || (pszEnd = StrChrA(++psz, '>')) == NULL)
      return FALSE;
   *ppsz = *ppszText = pszEnd + 1;
   cch = StrCSpnA(psz, " \t\r\n>");
   if (cch && *psz != '/' && psz[cch - 1] == '/')        /* "<collection/>" */
      cch--;
   pszColon = StrRChrA(psz, psz + cch, ':');
   pszName[0] = CHAR_NULL;
   if (*psz == '/')
      lstrcpynA(pszName, "/", cchName);
   if (pszColon)
      cch -= (INT)(pszColon + 1 - psz);
   else if (*psz == '/')
      cch--;
   psz = pszColon ? pszColon + 1 : *psz == '/' ? psz + 1 : psz;
   StrCatBuffA(pszName, psz, min(cchName, lstrlenA(pszName) + cch + 1));
   return TRUE;
}

BOOL
NetDavIsFolder(LPCSTR pszAnswer)
{
   CHAR szName[32];
   LPCSTR pszText;

   while (NextTag(&pszAnswer, szName, sizeof(szName), &pszText))
      if (lstrcmpiA(szName, "collection") == 0)
         return TRUE;
   return FALSE;
}

NETENTRY *
NetDavRead(LPCSTR pszAnswer, LPCWSTR pszUrl, INT *pc, BOOL *pbFolder)
{
   WCHAR szSelf[NETPATH_CCH], szFirst[NETPATH_CCH] = L"", szPath[NETPATH_CCH];
   LPCWSTR pszSelf, pszPath;
   CHAR szName[32], szText[64];
   NETENTRY *pEntries = NULL;
   RESPONSE response;
   LPCSTR psz = pszAnswer, pszText;
   INT c = 0, cRoom = 0, cchFirst;

   *pbFolder = FALSE;
   lstrcpynW(szSelf, pszUrl, COUNTOF(szSelf));
   UrlUnescapeInPlace(szSelf, 0);
   pszSelf = PathOf(szSelf);
   ZeroMemory(&response, sizeof(response));

   while (NextTag(&psz, szName, sizeof(szName), &pszText)) {
      pszText += StrSpnA(pszText, BLANKS);
      lstrcpynA(szText, pszText, sizeof(szText));
      if (lstrcmpiA(szName, "response") == 0) {
         ZeroMemory(&response, sizeof(response));
         response.cb = -1;
      }
      else if (lstrcmpiA(szName, "href") == 0 && !response.szHref[0]) {
         INT cch = StrCSpnA(pszText, "< \t\r\n");

         NetIndexLink(pszText, pszText + cch, response.szHref, NETPATH_CCH);
      }
      else if (lstrcmpiA(szName, "collection") == 0)
         response.bFolder = TRUE;
      else if (lstrcmpiA(szName, "getcontentlength") == 0 && szText[0] >= '0' && szText[0] <= '9')
         StrToInt64ExA(szText, STIF_DEFAULT, &response.cb);
      else if (lstrcmpiA(szName, "getlastmodified") == 0 && szText[0] != '<')
         ReadDate(szText, &response.ft);
      else if (lstrcmpiA(szName, "/response") == 0 && response.szHref[0]) {
         lstrcpynW(szPath, response.szHref, COUNTOF(szPath));
         UrlUnescapeInPlace(szPath, 0);
         pszPath = PathOf(szPath);
         if (!*pszPath || lstrcmpW(pszPath, pszSelf) == 0) {
            *pbFolder = response.bFolder;
            continue;
         }
         /* A server in between can give the folder another path. Then it is the first one, and the others are in it. */
         cchFirst = lstrlenW(szFirst);
         if (cchFirst && StrCmpNW(pszPath, szFirst, cchFirst) == 0 && pszPath[cchFirst] == L'/') {
            c = 0;
            szFirst[0] = CHAR_NULL;
         }
         else if (!c && response.bFolder)
            lstrcpynW(szFirst, pszPath, COUNTOF(szFirst));
         else
            szFirst[0] = CHAR_NULL;
         if (!NetIndexRoom(&pEntries, c, &cRoom))
            break;
         if (MakeEntry(pszUrl, PathOf(response.szHref), &response, &pEntries[c]))
            c++;
      }
   }
   if (c) {
      *pbFolder = TRUE;
      NetIndexSort(pEntries, c);
   }
   else {
      LocalFree(pEntries);
      pEntries = NULL;
   }
   *pc = c;
   return pEntries;
}
