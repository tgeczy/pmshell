/********************************************************************

   wfnetftplist.c

   The lists of FTP servers: see wfnetftplist.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetftplist.h"

#include <shlwapi.h>

#define WORDS_MAX       12

/* Where a link leads is not told. Folders seldom have a dot in their names. */
static BOOL
LooksLikeFolder(LPCSTR pszName)
{
   return !StrChrA(pszName, '.');
}

static VOID
SetDate(NETFTPLINE *pLine, INT nYear, INT nMonth, INT nDay)
{
   SYSTEMTIME st;

   ZeroMemory(&st, sizeof(st));
   st.wYear = (WORD)nYear;
   st.wMonth = (WORD)nMonth;
   st.wDay = (WORD)nDay;
   st.wHour = 12;
   if (!SystemTimeToFileTime(&st, &pLine->ft))
      ZeroMemory(&pLine->ft, sizeof(pLine->ft));
}

/* ---- "type=file;size=12;modify=20251206120000; name" ---- */

BOOL
NetFtpReadFacts(LPSTR psz, NETFTPLINE *pLine)
{
   LPSTR pszName = StrChrA(psz, ' '), pszValue, pszEnd;
   BOOL bKnown = FALSE;
   INT n;

   ZeroMemory(pLine, sizeof(*pLine));
   pLine->cb = -1;
   if (!pszName)
      return FALSE;
   *pszName++ = '\0';
   pLine->pszName = pszName;
   for (; *psz; psz = pszEnd) {
      pszEnd = StrChrA(psz, ';');
      if (pszEnd)
         *pszEnd++ = '\0';
      else
         pszEnd = psz + lstrlenA(psz);
      pszValue = StrChrA(psz, '=');
      if (!pszValue)
         continue;
      *pszValue++ = '\0';
      if (!lstrcmpiA(psz, "type")) {
         if (!lstrcmpiA(pszValue, "cdir") || !lstrcmpiA(pszValue, "pdir"))
            return FALSE;
         bKnown = TRUE;
         pLine->bFolder = !lstrcmpiA(pszValue, "dir") ||
            (lstrcmpiA(pszValue, "file") && LooksLikeFolder(pszName));
      }
      else if (!lstrcmpiA(psz, "size"))
         StrToInt64ExA(pszValue, STIF_DEFAULT, &pLine->cb);
      else if (!lstrcmpiA(psz, "modify") && lstrlenA(pszValue) >= 8) {
         pszValue[8] = '\0';
         n = StrToIntA(pszValue);
         SetDate(pLine, n / 10000, n / 100 % 100, n % 100);
      }
   }
   return bKnown && *pszName;
}

/* ---- "-rw-r--r-- 1 owner group 12 Dec 06 2025 name" ---- */

static INT
MonthOf(LPCSTR psz)
{
   static const CHAR szMonths[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
   INT i;

   for (i = 0; i < 12; i++)
      if (StrCmpNIA(psz, szMonths + i * 3, 3) == 0 && (psz[3] == ' ' || psz[3] == '.'))
         return i + 1;
   return 0;
}

static BOOL
IsDigit(CHAR ch)
{
   return ch >= '0' && ch <= '9';
}

/* TRUE if the text begins like that, with any digit for a 0. Never looks behind the end of the text. */
static BOOL
IsLike(LPCSTR psz, LPCSTR pszForm)
{
   for (; *pszForm; psz++, pszForm++)
      if (*pszForm == '0' ? !IsDigit(*psz) : *psz != *pszForm)
         return FALSE;
   return TRUE;
}

/* "2025", or "14:05" of the last twelve months. 0 if it is neither. */
static INT
YearOf(LPCSTR psz, INT nMonth, INT nDay)
{
   SYSTEMTIME st;

   if (IsLike(psz, "0000"))
      return StrToIntA(psz);
   if (!IsLike(psz, "0:") && !IsLike(psz, "00:"))
      return 0;
   GetSystemTime(&st);
   /* One day ahead may be another time zone. */
   return nMonth * 31 + nDay > st.wMonth * 31 + st.wDay + 1 ? st.wYear - 1 : st.wYear;
}

/* A date at this word: "Dec 06 2025", "06 Dec 14:05" or "2025-12-06 14:05". Returns how many words it has. */
static INT
ReadDate(LPSTR *ppszWords, INT c, NETFTPLINE *pLine)
{
   LPCSTR psz = ppszWords[0];
   INT nYear, nMonth, nDay;

   if (c >= 2 && IsLike(psz, "0000-00-00") && StrChrA(ppszWords[1], ':')) {
      SetDate(pLine, StrToIntA(psz), StrToIntA(psz + 5), StrToIntA(psz + 8));
      return 2;
   }
   if (c < 3)
      return 0;
   nMonth = MonthOf(psz);
   nDay = StrToIntA(ppszWords[1]);
   if (!nMonth) {
      nMonth = MonthOf(ppszWords[1]);
      nDay = IsDigit(*psz) ? StrToIntA(psz) : 0;
   }
   nYear = YearOf(ppszWords[2], nMonth, nDay);
   if (!nMonth || nDay < 1 || nDay > 31 || !nYear)
      return 0;
   SetDate(pLine, nYear, nMonth, nDay);
   return 3;
}

static BOOL
ReadUnix(LPSTR psz, NETFTPLINE *pLine)
{
   LPSTR apszWords[WORDS_MAX + 1], pszArrow;
   BOOL bLink = *psz == 'l';
   INT i, c = 0, cDate;

   pLine->bFolder = *psz == 'd';
   while (*psz && c <= WORDS_MAX) {
      apszWords[c++] = psz;
      psz += StrCSpnA(psz, " ");
      psz += StrSpnA(psz, " ");
   }
   /* The size stands before the date, and the name one space behind it. */
   for (i = 2; i < c; i++) {
      if (!IsDigit(*apszWords[i - 1]) || (cDate = ReadDate(&apszWords[i], c - i, pLine)) == 0)
         continue;
      if (!StrToInt64ExA(apszWords[i - 1], STIF_DEFAULT, &pLine->cb))
         pLine->cb = -1;
      psz = apszWords[i + cDate - 1];
      psz += StrCSpnA(psz, " ");
      if (!*psz || !psz[1])
         return FALSE;
      pLine->pszName = psz + 1;
      if (bLink) {
         if ((pszArrow = StrStrA(psz + 1, " -> ")) != NULL)
            *pszArrow = '\0';
         pLine->bFolder = LooksLikeFolder(pLine->pszName);
         pLine->cb = -1;                  /* that of the link itself */
      }
      return TRUE;
   }
   return FALSE;
}

/* ---- "12-06-25  02:05PM       <DIR>          name" ---- */

static BOOL
ReadDos(LPSTR psz, NETFTPLINE *pLine)
{
   LPSTR pszTo, pszSize;
   INT nMonth = StrToIntA(psz), nDay = StrToIntA(psz + 3), nYear = StrToIntA(psz + 6);

   SetDate(pLine, nYear < 70 ? nYear + 2000 : nYear < 100 ? nYear + 1900 : nYear, nMonth, nDay);
   psz += StrCSpnA(psz, " ");
   psz += StrSpnA(psz, " ");
   psz += StrCSpnA(psz, " ");
   psz += StrSpnA(psz, " ");
   if (!StrCmpNIA(psz, "AM ", 3) || !StrCmpNIA(psz, "PM ", 3))
      psz += 2 + StrSpnA(psz + 2, " ");
   pLine->bFolder = StrCmpNIA(psz, "<DIR>", 5) == 0;
   if (!pLine->bFolder) {
      if (!IsDigit(*psz))
         return FALSE;
      for (pszTo = pszSize = psz; *psz && *psz != ' '; psz++)        /* "1,234" */
         if (IsDigit(*psz))
            *pszTo++ = *psz;
      if (*psz)
         *psz++ = '\0';
      if (pszTo < psz)
         *pszTo = '\0';
      StrToInt64ExA(pszSize, STIF_DEFAULT, &pLine->cb);
   }
   else
      psz += StrCSpnA(psz, " ");
   psz += StrSpnA(psz, " ");
   pLine->pszName = psz;
   return *psz != '\0';
}

BOOL
NetFtpReadLine(LPSTR psz, NETFTPLINE *pLine)
{
   ZeroMemory(pLine, sizeof(*pLine));
   pLine->cb = -1;
   if (IsDigit(psz[0]) && IsDigit(psz[1]) && (psz[2] == '-' || psz[2] == '/') && lstrlenA(psz) > 20)
      return ReadDos(psz, pLine);
   if (*psz && StrChrA("-dl", *psz) && lstrlenA(psz) > 20)
      return ReadUnix(psz, pLine);
   return FALSE;
}
