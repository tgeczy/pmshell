/********************************************************************

   wfnetplace.c

   The places on the network that the user has added: see wfnetplace.h.

   Each is a line "1=\\nas\music|Music". Neither a path nor a name has
   a "|" in it.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetplace.h"

#include <shlwapi.h>

#define SECTION   L"Network"

/* An address of the web, without what belongs to one page only. A password in it would lie open in the settings. For FTP
   the name in front of it stays: with one, a server can show other files than it shows to everyone. */
static BOOL
ReadWeb(LPWSTR psz, LPWSTR pszPath, INT cchPath)
{
   LPWSTR pszHost = StrStrW(psz, L"//") + 2, pszAt, pszSlash, pszColon;
   DWORD cch = cchPath;

   if ((pszAt = StrPBrkW(pszHost, L"?#")) != NULL)
      *pszAt = CHAR_NULL;
   pszSlash = StrChrW(pszHost, L'/');
   pszAt = StrRChrW(pszHost, pszSlash, L'@');
   if (pszAt && StrCmpNIW(psz, L"ftp:", 4) == 0 && pszAt > pszHost && *pszHost != L':') {
      pszColon = StrChrW(pszHost, L':');
      if (pszColon && pszColon < pszAt)
         MoveMemory(pszColon, pszAt, (lstrlen(pszAt) + 1) * sizeof(WCHAR));
   }
   else if (pszAt)
      MoveMemory(pszHost, pszAt + 1, (lstrlen(pszAt + 1) + 1) * sizeof(WCHAR));
   if (!*pszHost || *pszHost == L'/' || StrPBrkW(psz, L"\"<>|\\"))
      return FALSE;
   return SUCCEEDED(UrlEscapeW(psz, pszPath, &cch, URL_ESCAPE_SPACES_ONLY));
}

BOOL
NetPlaceRead(LPCWSTR pszTyped, LPWSTR pszPath, INT cchPath)
{
   WCHAR sz[NETPATH_CCH];
   LPWSTR psz = sz, pszEach;
   INT cch;

   lstrcpyn(sz, pszTyped, COUNTOF(sz));
   StrTrimW(sz, L" \t\"");
   if (StrCmpNIW(sz, L"ftp.", 4) == 0 && lstrlen(sz) + 6 < NETPATH_CCH) {     /* that is how these servers are called */
      MoveMemory(sz + 6, sz, (lstrlen(sz) + 1) * sizeof(WCHAR));
      CopyMemory(sz, L"ftp://", 6 * sizeof(WCHAR));
   }
   if (StrCmpNIW(sz, L"http://", 7) == 0 || StrCmpNIW(sz, L"https://", 8) == 0 || StrCmpNIW(sz, L"ftp://", 6) == 0)
      return ReadWeb(sz, pszPath, cchPath);
   if (StrCmpNIW(psz, L"smb://", 6) == 0)
      psz += 6;
   else if (StrCmpNIW(psz, L"file://", 7) == 0)
      psz += 7;

   for (pszEach = psz; *pszEach; pszEach++)
      if (*pszEach == L'/')
         *pszEach = L'\\';
   StrTrimW(psz, L"\\");

   /* A drive, a web address, or a sign that no path has. */
   cch = lstrlen(psz);
   if (!cch || cch + 3 > cchPath || StrPBrkW(psz, L":*?\"<>|") || StrStrW(psz, L"\\\\"))
      return FALSE;
   wnsprintfW(pszPath, cchPath, L"\\\\%s", psz);
   return TRUE;
}

INT
NetPlacesLoad(NETPLACE *pPlaces, INT cMax)
{
   WCHAR szKey[8], szLine[NETPATH_CCH + NETTITLE_CCH];
   LPWSTR psz;
   INT i, c = 0;

   for (i = 1; i <= cMax; i++) {
      wnsprintfW(szKey, COUNTOF(szKey), L"%d", i);
      if (!GetPrivateProfileString(SECTION, szKey, L"", szLine, COUNTOF(szLine), szTheINIFile))
         break;
      psz = StrChrW(szLine, L'|');
      if (psz)
         *psz++ = CHAR_NULL;
      if (!NetPlaceRead(szLine, pPlaces[c].szPath, NETPATH_CCH))
         continue;
      lstrcpyn(pPlaces[c].szName, psz && *psz ? psz : pPlaces[c].szPath, NETTITLE_CCH);
      c++;
   }
   return c;
}

static BOOL
Save(const NETPLACE *pPlaces, INT c)
{
   WCHAR szKey[8], szLine[NETPATH_CCH + NETTITLE_CCH];
   BOOL bSaved = TRUE;
   INT i;

   WritePrivateProfileString(SECTION, NULL, NULL, szTheINIFile);
   for (i = 0; i < c; i++) {
      wnsprintfW(szKey, COUNTOF(szKey), L"%d", i + 1);
      wnsprintfW(szLine, COUNTOF(szLine), L"%s|%s", pPlaces[i].szPath, pPlaces[i].szName);
      if (!WritePrivateProfileString(SECTION, szKey, szLine, szTheINIFile))
         bSaved = FALSE;
   }
   return bSaved;
}

/* The list without this path, and with it at the end if there is a name for it. */
static BOOL
Change(LPCWSTR pszPath, LPCWSTR pszName)
{
   NETPLACE *pPlaces = LocalAlloc(LPTR, (NETPLACES_MAX + 1) * sizeof(NETPLACE));
   BOOL bDone = FALSE;
   INT i, c, cKept = 0;

   if (!pPlaces)
      return FALSE;
   c = NetPlacesLoad(pPlaces, NETPLACES_MAX);
   for (i = 0; i < c; i++)
      if (lstrcmpi(pPlaces[i].szPath, pszPath) != 0)
         MoveMemory(&pPlaces[cKept++], &pPlaces[i], sizeof(NETPLACE));
   if (pszName && cKept < NETPLACES_MAX) {
      LPWSTR psz;

      lstrcpyn(pPlaces[cKept].szPath, pszPath, NETPATH_CCH);
      lstrcpyn(pPlaces[cKept].szName, pszName[0] ? pszName : pszPath, NETTITLE_CCH);
      while ((psz = StrChrW(pPlaces[cKept].szName, L'|')) != NULL)
         *psz = L' ';
      cKept++;
      bDone = TRUE;
   }
   else if (!pszName)
      bDone = cKept < c;
   if (bDone)
      bDone = Save(pPlaces, cKept);
   LocalFree(pPlaces);
   return bDone;
}

BOOL
NetPlaceAdd(LPCWSTR pszName, LPCWSTR pszPath)
{
   return Change(pszPath, pszName);
}

BOOL
NetPlaceRemove(LPCWSTR pszPath)
{
   return Change(pszPath, NULL);
}
