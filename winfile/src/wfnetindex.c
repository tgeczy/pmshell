/********************************************************************

   wfnetindex.c

   Reads the "Index of" page of a web server: see wfnetindex.h.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "wfnetindex.h"

#include <shlwapi.h>
#include <stdlib.h>

#define ENTRIES_MAX     10000
#define ENTRIES_FIRST   128
#define TEXT_CB         512

/* ---- Letters ---- */

static BOOL
IsBlank(CHAR ch)
{
   return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
}

static BOOL
IsDigit(WCHAR ch)
{
   return ch >= L'0' && ch <= L'9';
}

static INT
HexOf(WCHAR ch)
{
   if (IsDigit(ch))
      return ch - L'0';
   ch |= 0x20;
   return ch >= L'a' && ch <= L'f' ? ch - L'a' + 10 : -1;
}

/* One sign of the page, with "&amp;" and its like taken as what they stand for. Moves past it. */
static CHAR
NextSign(LPCSTR *ppsz)
{
   static const struct { LPCSTR psz; CHAR ch; } aSigns[] = {
      { "&amp;", '&' }, { "&lt;", '<' }, { "&gt;", '>' }, { "&quot;", '"' }, { "&apos;", '\'' }, { "&nbsp;", ' ' }
   };
   LPCSTR psz = *ppsz;
   INT i, n = 0, nBase = 10;

   for (i = 0; *psz == '&' && i < (INT)ARRAYSIZE(aSigns); i++)
      if (StrCmpNIA(psz, aSigns[i].psz, lstrlenA(aSigns[i].psz)) == 0) {
         *ppsz += lstrlenA(aSigns[i].psz);
         return aSigns[i].ch;
      }
   if (psz[0] == '&' && psz[1] == '#') {
      psz += 2;
      if ((*psz | 0x20) == 'x') {
         nBase = 16;
         psz++;
      }
      for (; HexOf(*psz) >= 0 && HexOf(*psz) < nBase && n < 256; psz++)
         n = n * nBase + HexOf(*psz);
      if (*psz == ';' && n > 0 && n < 128) {
         *ppsz = psz + 1;
         return (CHAR)n;
      }
   }
   return *(*ppsz)++;
}

/* ---- Addresses ---- */

/* What an address cannot have in it is written as %20 and so on: the page may have left it as it is. A quotation mark
   in particular would end the address in the command line of a player. */
VOID
NetIndexLink(LPCSTR psz, LPCSTR pszEnd, LPWSTR pszOut, INT cch)
{
   INT i = 0;

   while (psz < pszEnd && i < cch - 4) {
      BYTE b = (BYTE)NextSign(&psz);

      if (b <= ' ' || b >= 127 || StrChrA("\"<>\\^`{|}", b)) {
         wnsprintfW(pszOut + i, 4, L"%%%02X", b);
         i += 3;
      }
      else
         pszOut[i++] = b;
   }
   pszOut[i] = L'\0';
}

VOID
NetIndexName(LPCWSTR pszUrl, LPWSTR pszName, INT cch)
{
   CHAR sz[NETPATH_CCH * 3];
   INT i, c = 0, cEnd = lstrlenW(pszUrl), iBegin;

   if (cEnd && pszUrl[cEnd - 1] == L'/')
      cEnd--;
   for (iBegin = cEnd; iBegin > 0 && pszUrl[iBegin - 1] != L'/'; iBegin--)
      ;
   for (i = iBegin; i < cEnd && c < (INT)sizeof(sz) - 1; i++) {
      if (pszUrl[i] == L'%' && i + 2 < cEnd && HexOf(pszUrl[i + 1]) >= 0 && HexOf(pszUrl[i + 2]) >= 0) {
         sz[c++] = (CHAR)(HexOf(pszUrl[i + 1]) * 16 + HexOf(pszUrl[i + 2]));
         i += 2;
      }
      else
         sz[c++] = (CHAR)pszUrl[i];
   }
   sz[c] = '\0';

   pszName[0] = L'\0';
   if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, sz, -1, pszName, cch) &&
      !MultiByteToWideChar(1252, 0, sz, -1, pszName, cch))
      pszName[cch - 1] = L'\0';
   for (i = 0; pszName[i]; i++)
      if (pszName[i] < L' ')
         pszName[i] = L'_';
}

/* The folder that the links of a page start from, with the slash at its end. */
static VOID
GetBase(LPCWSTR pszUrl, LPWSTR pszBase, INT cch)
{
   LPWSTR psz;

   lstrcpynW(pszBase, pszUrl, cch);
   if ((psz = StrPBrkW(pszBase, L"?#")) != NULL)
      *psz = L'\0';
   psz = StrRChrW(pszBase, NULL, L'/');
   if (psz && psz > pszBase && psz[-1] == L'/')          /* "https://host" */
      StrCatBuffW(pszBase, L"/", cch);
   else if (psz)
      psz[1] = L'\0';
}

/* Whether the link leads one step down from the base, and to what. */
static BOOL
ReadLink(LPCWSTR pszBase, LPCWSTR pszLink, NETENTRY *pEntry)
{
   DWORD cch = NETPATH_CCH;
   INT cchBase = lstrlenW(pszBase), cchRest;
   LPCWSTR pszRest, pszSlash;

   if (FAILED(UrlCombineW(pszBase, pszLink, pEntry->szUrl, &cch, 0)) || StrCmpNIW(pEntry->szUrl, pszBase, cchBase) != 0)
      return FALSE;
   pszRest = pEntry->szUrl + cchBase;
   cchRest = lstrlenW(pszRest);
   pszSlash = StrChrW(pszRest, L'/');
   if (!cchRest || pszRest[0] == L'/' || StrPBrkW(pszRest, L"?#") || (pszSlash && pszSlash[1]))
      return FALSE;
   pEntry->bFolder = pszSlash != NULL;
   NetIndexName(pEntry->szUrl, pEntry->szName, NETTITLE_CCH);
   return pEntry->szName[0] != L'\0';
}

/* ---- Size and date ---- */

/* The text behind a link, up to the end of its line, without the tags. */
static VOID
ReadBehind(LPCSTR psz, LPSTR pszText)
{
   static const LPCSTR apszEnds[] = { "<a ", "<br", "</tr", "</li", "<hr" };
   INT i, c = 0;

   while (*psz && *psz != '\n' && c < TEXT_CB - 1) {
      CHAR ch;

      if (*psz == '<') {
         for (i = 0; i < (INT)ARRAYSIZE(apszEnds); i++)
            if (StrCmpNIA(psz, apszEnds[i], lstrlenA(apszEnds[i])) == 0)
               goto Done;
         while (*psz && *psz != '>')
            psz++;
         if (*psz)
            psz++;
         ch = ' ';
      }
      else
         ch = NextSign(&psz);
      if (IsBlank(ch) && (!c || pszText[c - 1] == ' '))
         continue;
      pszText[c++] = IsBlank(ch) ? ' ' : ch;
   }
Done:
   pszText[c] = '\0';
   StrTrimA(pszText, " -");
}

/* The servers of Microsoft write it in front: "12/30/2026  1:10 PM   9250 <A HREF=...". */
static VOID
ReadBefore(LPCSTR pszPage, LPCSTR pszTag, LPSTR pszText)
{
   LPCSTR psz = pszTag;
   LPSTR pszFolder;
   INT c = 0;

   while (psz > pszPage && psz[-1] != '>' && psz[-1] != '\n' && pszTag - psz < TEXT_CB)
      psz--;
   while (psz < pszTag && c < TEXT_CB - 1) {
      CHAR ch = NextSign(&psz);

      if (!IsBlank(ch) || (c && pszText[c - 1] != ' '))
         pszText[c++] = IsBlank(ch) ? ' ' : ch;
   }
   pszText[c] = '\0';
   if ((pszFolder = StrStrIA(pszText, "<dir>")) != NULL)
      *pszFolder = '\0';
   StrTrimA(pszText, " ");
   if (!StrChrA(pszText, ':'))         /* no time in it: that is something else */
      pszText[0] = '\0';
}

/* "401K", "2.6M", "833B", "12 KiB" without its blank, or bytes: "38139003". */
static BOOL
IsSize(LPCWSTR psz)
{
   BOOL bDigit = FALSE;

   for (; IsDigit(*psz) || (bDigit && (*psz == L'.' || *psz == L',')); psz++)
      bDigit = TRUE;
   if (!bDigit)
      return FALSE;
   if (*psz && StrChrIW(L"KMGT", *psz)) {
      psz++;
      if (*psz == L'i')
         psz++;
   }
   if (*psz == L'B' || *psz == L'b')
      psz++;
   return !*psz;
}

/* "2026-12-29 16:54 401K" as "401K, 2026-12-29 16:54": what is asked for most comes first. */
static VOID
ReadAbout(LPCSTR pszBehind, LPWSTR pszAbout)
{
   WCHAR szText[TEXT_CB], szDate[TEXT_CB] = L"", szSize[32] = L"";
   LPWSTR psz = szText, pszNext;
   BOOL bTime = FALSE;

   if (!MultiByteToWideChar(CP_UTF8, 0, pszBehind, -1, szText, ARRAYSIZE(szText)))
      return;
   for (; psz && !szSize[0]; psz = pszNext) {
      pszNext = StrChrW(psz, L' ');
      if (pszNext)
         *pszNext++ = L'\0';
      if (bTime && IsSize(psz)) {
         INT cDigits;

         for (cDigits = 0; IsDigit(psz[cDigits]); cDigits++)
            ;
         if (psz[cDigits] || !StrFormatByteSizeW(StrToIntW(psz), szSize, ARRAYSIZE(szSize)) || cDigits > 9)
            lstrcpynW(szSize, psz, ARRAYSIZE(szSize));
         break;
      }
      if (StrChrW(psz, L':'))
         bTime = TRUE;
      if (szDate[0])
         StrCatBuffW(szDate, L" ", ARRAYSIZE(szDate));
      StrCatBuffW(szDate, psz, ARRAYSIZE(szDate));
   }
   wnsprintfW(pszAbout, NETABOUT_CCH, szSize[0] && szDate[0] ? L"%s, %s" : L"%s%s", szSize, szDate);
}

/* ---- The page ---- */

/* Where the value of href begins and ends in a tag. */
static BOOL
FindHref(LPCSTR pszTag, LPCSTR pszEnd, LPCSTR *ppszFrom, LPCSTR *ppszTo)
{
   LPCSTR psz = pszTag;
   CHAR ch;

   while (psz < pszEnd && StrCmpNIA(psz, "href", 4) != 0)
      psz++;
   if (psz >= pszEnd)
      return FALSE;
   for (psz += 4; IsBlank(*psz); psz++)
      ;
   if (*psz++ != '=')
      return FALSE;
   while (IsBlank(*psz))
      psz++;
   ch = *psz;
   if (ch == '"' || ch == '\'') {
      *ppszFrom = ++psz;
      *ppszTo = StrChrA(psz, ch);
      return *ppszTo != NULL;
   }
   *ppszFrom = psz;
   while (*psz && !IsBlank(*psz) && *psz != '>')
      psz++;
   *ppszTo = psz;
   return TRUE;
}

static INT __cdecl
Compare(const VOID *pv1, const VOID *pv2)
{
   const NETENTRY *p1 = pv1, *p2 = pv2;
   INT n;

   if (p1->bFolder != p2->bFolder)
      return p1->bFolder ? -1 : 1;
   n = lstrcmpiW(p1->szName, p2->szName);
   if (!n)
      n = StrCmpW(p1->szUrl, p2->szUrl);
   /* Of two links to the same, the one that tells more: the first is often only a picture. */
   return n ? n : lstrlenW(p2->szAbout) - lstrlenW(p1->szAbout);
}

BOOL
NetIndexAddress(LPCWSTR pszFolder, LPCSTR pszName, LPWSTR pszOut)
{
   INT i = lstrlenW(pszFolder);

   lstrcpynW(pszOut, pszFolder, NETPATH_CCH);
   for (; *pszName; pszName++) {
      if (i >= NETPATH_CCH - 5)
         return FALSE;
      if (IsCharAlphaNumericA(*pszName) && (BYTE)*pszName < 128)
         pszOut[i++] = *pszName;
      else if (StrChrA("-_.~!$'()+,;=@", *pszName))
         pszOut[i++] = *pszName;
      else {
         wnsprintfW(pszOut + i, 4, L"%%%02X", (BYTE)*pszName);
         i += 3;
      }
   }
   pszOut[i] = L'\0';
   return TRUE;
}

BOOL
NetIndexBelow(LPCWSTR pszFolder, LPCWSTR pszName, LPWSTR pszOut)
{
   CHAR sz[NETTITLE_CCH * 3];
   LPCWSTR pszEnd;
   INT cb;

   lstrcpynW(pszOut, pszFolder, NETPATH_CCH);
   for (; *pszName; pszName = pszEnd) {
      pszEnd = StrChrW(pszName, L'/');
      if (!pszEnd)
         pszEnd = pszName + lstrlenW(pszName);
      cb = pszEnd == pszName ? 0 :
         WideCharToMultiByte(CP_UTF8, 0, pszName, (INT)(pszEnd - pszName), sz, sizeof(sz) - 1, NULL, NULL);
      sz[cb] = '\0';
      if (!cb || !NetIndexAddress(pszOut, sz, pszOut))
         return FALSE;
      if (*pszEnd) {
         StrCatBuffW(pszOut, L"/", NETPATH_CCH);
         pszEnd++;
      }
   }
   return TRUE;
}

BOOL
NetIndexRoom(NETENTRY **ppEntries, INT c, INT *pcRoom)
{
   INT cNew = *pcRoom ? 2 * *pcRoom : ENTRIES_FIRST;
   NETENTRY *pNew;

   if (c >= ENTRIES_MAX)
      return FALSE;
   if (c < *pcRoom)
      return TRUE;
   pNew = *ppEntries ? LocalReAlloc(*ppEntries, cNew * sizeof(NETENTRY), LMEM_MOVEABLE) :
      LocalAlloc(LMEM_FIXED, cNew * sizeof(NETENTRY));
   if (!pNew)
      return FALSE;
   *ppEntries = pNew;
   *pcRoom = cNew;
   return TRUE;
}

VOID
NetIndexAbout(NETENTRY *pEntry, LONGLONG cb, const FILETIME *pft)
{
   WCHAR szDate[40] = L"";
   SYSTEMTIME st;

   pEntry->cb = cb;
   if (!pEntry->bFolder && cb >= 0)
      StrFormatByteSizeW(cb, pEntry->szAbout, ARRAYSIZE(pEntry->szAbout));
   if (pft && (pft->dwLowDateTime || pft->dwHighDateTime) && FileTimeToSystemTime(pft, &st) &&
      GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, szDate, ARRAYSIZE(szDate))) {
      if (pEntry->szAbout[0])
         StrCatBuffW(pEntry->szAbout, L", ", ARRAYSIZE(pEntry->szAbout));
      StrCatBuffW(pEntry->szAbout, szDate, ARRAYSIZE(pEntry->szAbout));
   }
}

VOID
NetIndexSort(NETENTRY *pEntries, INT c)
{
   if (c > 1)
      qsort(pEntries, c, sizeof(NETENTRY), Compare);
}

NETENTRY *
NetIndexRead(LPCSTR pszPage, LPCWSTR pszUrl, INT *pc, BOOL *pbList)
{
   WCHAR szBase[NETPATH_CCH], szLink[NETPATH_CCH];
   CHAR szBehind[TEXT_CB];
   NETENTRY *pEntries = NULL;
   INT i, c = 0, cRoom = 0, cKept = 0;
   LPCSTR psz, pszTag, pszClose, pszFrom, pszTo, pszEnd = NULL;

   GetBase(pszUrl, szBase, ARRAYSIZE(szBase));
   for (psz = pszPage; (psz = StrStrIA(psz, "<a")) != NULL;) {
      pszTag = psz;
      psz += 2;
      if (!IsBlank(*psz))
         continue;
      /* Nothing is gone through twice: a page may have a million of these, and no end to any. */
      if (!pszEnd || pszEnd < psz)
         pszEnd = StrStrIA(psz, "</a");
      pszClose = StrChrA(psz, '>');
      if (!pszEnd || !pszClose)
         break;
      if (!FindHref(psz, pszClose, &pszFrom, &pszTo) || pszTo - pszFrom >= NETPATH_CCH) {
         psz = pszClose;
         continue;
      }
      NetIndexLink(pszFrom, pszTo, szLink, ARRAYSIZE(szLink));
      if (!NetIndexRoom(&pEntries, c, &cRoom))
         break;
      if (!ReadLink(szBase, szLink, &pEntries[c])) {
         psz = pszTo;
         continue;
      }
      pEntries[c].cb = -1;             /* "12K" is not exact */
      psz = StrChrA(pszEnd, '>');
      if (!psz)
         break;
      ReadBehind(++psz, szBehind);
      if (!szBehind[0])
         ReadBefore(pszPage, pszTag, szBehind);
      pEntries[c].szAbout[0] = L'\0';
      ReadAbout(szBehind, pEntries[c].szAbout);
      c++;
   }

   NetIndexSort(pEntries, c);
   for (i = 0; i < c; i++)
      if (!cKept || StrCmpW(pEntries[i].szUrl, pEntries[cKept - 1].szUrl) != 0)
         MoveMemory(&pEntries[cKept++], &pEntries[i], sizeof(NETENTRY));

   *pc = cKept;
   *pbList = cKept || StrStrIA(pszPage, "<title>Index of") || StrStrIA(pszPage, "<title>Directory listing");
   if (!cKept) {
      LocalFree(pEntries);
      pEntries = NULL;
   }
   return pEntries;
}
