/********************************************************************

   wfnetwork.c

   The Network window: see wfnetwork.h.

   A list with two levels: computers, drives and places, and the shared
   folders of one computer. A place on the web has as many levels as it has
   folders. The list is never empty, so there is always a line for the keyboard
   to rest on. Everything that waits for the network does so in
   a thread, and an answer that nobody waits for any more is dropped.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetdevice.h"
#include "wfnetdeviceput.h"
#include "wfnetupnp.h"
#include "wfnetwork.h"
#include "wfnetfind.h"
#include "wfnetshare.h"
#include "wfnetplace.h"
#include "wfnetdrive.h"
#include "wfnetweb.h"
#include "wfnetsave.h"
#include "wfnetclip.h"
#include "wfnetsend.h"
#include "wfnetprogress.h"
#include "wfnetjobs.h"
#include "wfnetlocal.h"
#include "wfnetmenu.h"
#include "wfnetview.h"
#include "wfnetwho.h"
#include "wfshow.h"
#include "wfa11y.h"
#include "wfnetftp.h"
#include "../../src/apps/frontpass.h"
#include "../../src/parcel.h"

#include <commctrl.h>
#include <shlwapi.h>

#define UM_FOUND        (WM_APP + 1)
#define UM_LISTED       (WM_APP + 2)
#define UM_ENTERED      (WM_APP + 3)
#define UM_PAGED        (WM_APP + 4)
#define UM_PASTE        (WM_APP + 5)
#define UM_SHOWN        (WM_APP + 6)
#define UM_COMEBACK     (WM_APP + 7)
#define UM_DEVICES      (WM_APP + 8)
#define UM_PROPERTIES   (WM_APP + 9)
#define UM_UPNP         (WM_APP + 10)

#define COMPUTERS_MAX   256
#define UPNP_MAX        64
#define ID_WAITTIMER    1
#define ID_FORGETTIMER     2
#define FORGET_MS          15000
#define ID_DEVICETIMER     3
#define DEVICE_MS          1500        /* Windows tells of a new device several times, and is not ready at the first */
#define WAIT_LINE_MS    500
#define COMEBACK_MS     3000
#define TEXT_CCH        (NETPATH_CCH + 256)

enum { KIND_COMPUTER, KIND_DRIVE, KIND_PLACE, KIND_ADD, KIND_SHARE, KIND_NONE, KIND_WAIT, KIND_WEBFOLDER,
   KIND_WEBFILE, KIND_DEVICE, KIND_UPNP };

typedef struct {
   INT nKind;
   WCHAR szName[NETTITLE_CCH];
   WCHAR szPath[NETPATH_CCH];
} ITEM;

static HWND s_hwndNetwork, s_hwndList;
static NETCOMPUTER s_aComputers[COMPUTERS_MAX];    /* by name */
static INT s_cComputers;
static NETDEVICES s_devices;
static NETUPNP s_aUpnp[UPNP_MAX];
static INT s_cUpnp;
static WPARAM s_nSearch, s_nJob, s_nDevices, s_nProperties;
static BOOL s_bSearching, s_bEntering;
static BOOL s_bStale;                              /* devices came or went while a place was being opened */
static WCHAR s_szWanted[NETPATH_CCH];              /* F5: the line to go back to as soon as it has been found again */
static WCHAR s_szAsked[NETTITLE_CCH];              /* whose properties have been asked for */
static BOOL s_bAsking;                             /* a computer has been asked for its folders */
static BOOL s_bTouched;                            /* the user has begun: the line does not move by itself any more */
static WCHAR s_szServer[NETPATH_CCH];              /* whose folders are shown; empty for the computers */
static WCHAR s_szServerName[NETTITLE_CCH];
static WCHAR s_szPlace[NETPATH_CCH];               /* the line it was opened from */
static WCHAR s_szPlaceName[NETTITLE_CCH];
static WCHAR s_szRoot[NETPATH_CCH];                /* on the web: where the place begins, */
static WCHAR s_szBefore[NETPATH_CCH];              /* the folder that is shown until the next one has come, */
static WCHAR s_szCameFrom[NETPATH_CCH];            /* and the line for the keyboard, if it is on the way back */
static BOOL s_bLocal;                              /* the keyboard was last in the folder of this PC */
static BOOL s_bTellDone;                           /* an upload is over, and the list is read again for it */
static BOOL s_bCleared;                            /* the list has given way to "Looking at..." */
static ITEM s_entering;                            /* what is being opened; the line may be on another one by then */

/* ---- Words ---- */

static VOID
Say(LPWSTR pszOut, INT cch, UINT ids, LPCWSTR psz)
{
   WCHAR szFormat[256];

   if (!LoadString(hAppInstance, ids, szFormat, COUNTOF(szFormat)))
      szFormat[0] = CHAR_NULL;
   wnsprintfW(pszOut, cch, szFormat, psz);
}

static VOID
SayCount(LPWSTR pszOut, INT cch, UINT idsNone, UINT idsOne, UINT idsMany, INT c)
{
   WCHAR szCount[16];

   wnsprintfW(szCount, COUNTOF(szCount), L"%d", c);
   Say(pszOut, cch, c == 0 ? idsNone : c == 1 ? idsOne : idsMany, szCount);
}

static VOID
ShowWords(HWND hwnd)
{
   WCHAR sz[TEXT_CCH];

   Say(sz, COUNTOF(sz), s_szServer[0] ? IDS_NET_TITLEOF : IDS_NET_TITLE, s_szServerName);
   SetWindowText(hwnd, sz);
   Say(sz, COUNTOF(sz), NetWebIs(s_szServer) ? IDS_NET_FILESIN : s_szServer[0] ? IDS_NET_FOLDERSOF : IDS_NET_PLACES,
      s_szServerName);
   SetDlgItemText(hwnd, IDC_NET_LABEL, sz);

   if (s_szServer[0])
      sz[0] = CHAR_NULL;
   else if (s_bSearching)
      Say(sz, COUNTOF(sz), IDS_NET_LOOKING, NULL);
   else
      SayCount(sz, COUNTOF(sz), IDS_NET_NOCOMPUTER, IDS_NET_ONECOMPUTER, IDS_NET_COMPUTERS, s_cComputers);
   SetDlgItemText(hwnd, IDC_NET_STATUS, sz);
}

VOID
NetworkErrorText(UINT ids, DWORD dwError, LPCWSTR pszName, LPCWSTR pszBetween, LPWSTR pszText, INT cch)
{
   WCHAR szWhy[TEXT_CCH];

   szWhy[0] = CHAR_NULL;
   if (dwError == ERROR_SMB_GUEST_LOGON_BLOCKED)
      Say(szWhy, COUNTOF(szWhy), IDS_NET_GUESTBLOCKED, NULL);
   else if (dwError == ERROR_SMB1_NOT_AVAILABLE)
      Say(szWhy, COUNTOF(szWhy), IDS_NET_SMB1OFF, NULL);
   else if (dwError == ERROR_ACCESS_DENIED && ids == IDS_NET_CANNOTSAVE)
      Say(szWhy, COUNTOF(szWhy), IDS_NET_NOTTAKEN, NULL);
   /* Not that it cannot be saved: most of it is there. */
   else if ((dwError & 0xFFFF0000) == NETERROR_LEFT) {
      if (!LoadString(hAppInstance, IDS_NET_LEFT, szWhy, COUNTOF(szWhy)))
         szWhy[0] = CHAR_NULL;
      wnsprintfW(pszText, cch, szWhy, pszName, dwError & 0xFFFF);
      return;
   }
   else if (NetWebError(dwError, szWhy, COUNTOF(szWhy)))
      ;
   else if (!FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, dwError, 0, szWhy,
      COUNTOF(szWhy), NULL))
      wnsprintfW(szWhy, COUNTOF(szWhy), L"%lu", dwError);

   Say(pszText, cch, ids, pszName);
   StrCatBuffW(pszText, pszBetween, cch);
   StrCatBuffW(pszText, szWhy, cch);
}

VOID
NetworkShowError(HWND hwnd, UINT ids, DWORD dwError, LPCWSTR pszName)
{
   WCHAR szText[2 * TEXT_CCH], szCaption[64];

   if (dwError == ERROR_CANCELLED)
      return;
   NetworkErrorText(ids, dwError, pszName, L"\n\n", szText, COUNTOF(szText));
   Say(szCaption, COUNTOF(szCaption), IDS_NET_TITLE, NULL);
   MessageBox(hwnd, szText, szCaption, MB_OK | MB_ICONEXCLAMATION);
}

static VOID
ShowError(HWND hwnd, DWORD dwError, LPCWSTR pszPath)
{
   NetworkShowError(hwnd, IDS_NET_CANNOTOPEN, dwError, pszPath);
}

static BOOL
IsHere(VOID)
{
   return GetActiveWindow() == s_hwndNetwork;
}

static VOID
SayAloud(UINT ids, LPCWSTR pszName)
{
   HWND hwndWords = GetDlgItem(s_hwndNetwork, IDC_NET_STATUS);
   WCHAR sz[TEXT_CCH];

   Say(sz, COUNTOF(sz), ids, pszName);
   SetWindowText(hwndWords, sz);
   if (IsHere())
      A11yTell(hwndWords);
}

/* ---- The list ---- */

static ITEM *
ItemAt(INT i)
{
   LVITEM lvi;

   ZeroMemory(&lvi, sizeof(lvi));
   lvi.mask = LVIF_PARAM;
   lvi.iItem = i;
   return i >= 0 && ListView_GetItem(s_hwndList, &lvi) ? (ITEM *)lvi.lParam : NULL;
}

static INT
Selected(VOID)
{
   return ListView_GetNextItem(s_hwndList, -1, LVNI_SELECTED);
}

static VOID
Select(INT i)
{
   ListView_SetItemState(s_hwndList, i, LVIS_FOCUSED | LVIS_SELECTED, LVIS_FOCUSED | LVIS_SELECTED);
   ListView_EnsureVisible(s_hwndList, i, FALSE);
}

static VOID
Add(INT i, INT nKind, LPCWSTR pszName, LPCWSTR pszPath, LPCWSTR pszAbout)
{
   ITEM *pItem = LocalAlloc(LPTR, sizeof(*pItem));
   LVITEM lvi;

   if (!pItem)
      return;
   pItem->nKind = nKind;
   lstrcpyn(pItem->szName, pszName, COUNTOF(pItem->szName));
   lstrcpyn(pItem->szPath, pszPath, COUNTOF(pItem->szPath));

   ZeroMemory(&lvi, sizeof(lvi));
   lvi.mask = LVIF_TEXT | LVIF_PARAM;
   lvi.iItem = i;
   lvi.pszText = pItem->szName;
   lvi.lParam = (LPARAM)pItem;
   i = ListView_InsertItem(s_hwndList, &lvi);
   if (i < 0)
      LocalFree(pItem);
   else
      ListView_SetItemText(s_hwndList, i, 1, (LPWSTR)pszAbout);
}

/* Those that are connected here come first, before all that is on the network. Returns how many. */
static INT
AddDevices(INT iAt, BOOL bMedia)
{
   WCHAR szAbout[64];
   INT i, c = 0;

   Say(szAbout, COUNTOF(szAbout), bMedia ? IDS_NET_MEDIASERVER : IDS_NET_DEVICE, NULL);
   for (i = 0; i < s_devices.c; i++)
      if (s_devices.a[i].bMedia == bMedia)
         Add(iAt + c++, KIND_DEVICE, s_devices.a[i].szName, s_devices.a[i].szUrl, szAbout);
   return c;
}

static INT
CountDevices(VOID)
{
   INT i, c = 0;

   for (i = 0; i < s_devices.c; i++)
      c += !s_devices.a[i].bMedia;
   return c;
}

static VOID
AddComputer(INT i)
{
   const NETCOMPUTER *pComputer = &s_aComputers[i];
   WCHAR szPath[NETPATH_CCH], szAbout[NETTITLE_CCH];

   wnsprintfW(szPath, COUNTOF(szPath), L"\\\\%s", pComputer->szAddress);
   /* Nearly every home is in "WORKGROUP": that tells nobody anything. */
   Say(szAbout, COUNTOF(szAbout), pComputer->szGroup[0] && lstrcmpi(pComputer->szGroup, L"WORKGROUP") ?
      IDS_NET_COMPUTERIN : IDS_NET_COMPUTER, pComputer->szGroup);
   Add(CountDevices() + i, KIND_COMPUTER, pComputer->szName, szPath, szAbout);
}

/* One that Windows can go through is in the list as such, and only has its page from here. */
static BOOL
IsMediaServer(const NETUPNP *pUpnp)
{
   INT i;

   for (i = 0; i < s_devices.c; i++)
      if (pUpnp->nKind == UPNP_SERVER && s_devices.a[i].bMedia && lstrcmpi(s_devices.a[i].szName, pUpnp->szName) == 0)
         return TRUE;
   return FALSE;
}

static BOOL
AddUpnp(INT iAt, const NETUPNP *pUpnp)
{
   static const UINT c_aids[] = { IDS_NET_OTHERDEVICE, IDS_NET_MEDIASERVER, IDS_NET_RECEIVER, IDS_NET_ROUTER };
   WCHAR szAbout[64];

   if (IsMediaServer(pUpnp))
      return FALSE;
   Say(szAbout, COUNTOF(szAbout), c_aids[pUpnp->nKind], NULL);
   Add(iAt, KIND_UPNP, pUpnp->szName, pUpnp->szId, szAbout);
   return TRUE;
}

/* The page of a device on the network, or NULL. */
static LPCWSTR
PageOf(const ITEM *pItem)
{
   INT i;

   if (!pItem || (pItem->nKind != KIND_UPNP && pItem->nKind != KIND_DEVICE))
      return NULL;
   for (i = 0; i < s_cUpnp; i++)
      if (s_aUpnp[i].szPage[0] && (pItem->nKind == KIND_UPNP ? lstrcmp(s_aUpnp[i].szId, pItem->szPath) == 0 :
         lstrcmpi(s_aUpnp[i].szName, pItem->szName) == 0 && IsMediaServer(&s_aUpnp[i])))
         return s_aUpnp[i].szPage;
   return NULL;
}

/* The drives that are shared folders: "Z: music". Returns how many. */
static INT
AddDrives(INT iAt)
{
   NETDRIVE *pDrives = LocalAlloc(LPTR, NETDRIVES_MAX * sizeof(NETDRIVE));
   INT i, c = pDrives ? NetDrivesLoad(pDrives, NETDRIVES_MAX) : 0;
   WCHAR szName[NETTITLE_CCH], szAbout[TEXT_CCH];

   for (i = 0; i < c; i++) {
      wnsprintfW(szName, COUNTOF(szName), L"%c: %s", pDrives[i].chDrive, PathFindFileName(pDrives[i].szPath));
      if (pDrives[i].bConnected)
         lstrcpyn(szAbout, pDrives[i].szPath, COUNTOF(szAbout));
      else
         Say(szAbout, COUNTOF(szAbout), IDS_NET_NOTCONNECTED, pDrives[i].szPath);
      Add(iAt + i, KIND_DRIVE, szName, pDrives[i].szPath, szAbout);
   }
   LocalFree(pDrives);
   return c;
}

/* The computers, drives and places, with the line on the one with this path. */
static VOID
ShowTop(HWND hwnd, LPCWSTR pszPath)
{
   NETPLACE *pPlaces = LocalAlloc(LPTR, NETPLACES_MAX * sizeof(NETPLACE));
   WCHAR sz[NETTITLE_CCH];
   INT i, c, cAbove, iSelect = 0;

   s_nJob++;
   NetWebForget();
   s_bEntering = s_bAsking = s_bStale = FALSE;
   KillTimer(hwnd, ID_WAITTIMER);
   s_szServer[0] = s_szServerName[0] = CHAR_NULL;
   ShowWords(hwnd);

   SendMessage(s_hwndList, WM_SETREDRAW, FALSE, 0);
   ListView_DeleteAllItems(s_hwndList);
   cAbove = AddDevices(0, FALSE);
   for (i = 0; i < s_cComputers; i++)
      AddComputer(i);
   cAbove += s_cComputers;
   cAbove += AddDevices(cAbove, TRUE);
   for (i = 0; i < s_cUpnp; i++)
      cAbove += AddUpnp(cAbove, &s_aUpnp[i]);
   cAbove += AddDrives(cAbove);
   c = pPlaces ? NetPlacesLoad(pPlaces, NETPLACES_MAX) : 0;
   for (i = 0; i < c; i++) {
      Say(sz, COUNTOF(sz), IDS_NET_ADDED, NULL);
      Add(cAbove + i, KIND_PLACE, pPlaces[i].szName, pPlaces[i].szPath,
         lstrcmpi(pPlaces[i].szName, pPlaces[i].szPath) ? pPlaces[i].szPath : sz);
   }
   LocalFree(pPlaces);
   Say(sz, COUNTOF(sz), IDS_NET_ADD, NULL);
   Add(cAbove + c, KIND_ADD, sz, L"", L"");

   for (i = 0; pszPath && i < cAbove + c; i++)
      if (ItemAt(i) && lstrcmpi(ItemAt(i)->szPath, pszPath) == 0)
         iSelect = i;
   SendMessage(s_hwndList, WM_SETREDRAW, TRUE, 0);
   Select(iSelect);
}

static VOID
Search(HWND hwnd)
{
   const ITEM *pItem = s_szServer[0] || Selected() <= 0 ? NULL : ItemAt(Selected());

   lstrcpyn(s_szWanted, pItem ? pItem->szPath : L"", COUNTOF(s_szWanted));
   s_cComputers = 0;
   s_bTouched = FALSE;
   s_bSearching = NetFindBegin(hwnd, UM_FOUND, ++s_nSearch);
   NetDeviceFind(hwnd, UM_DEVICES, ++s_nDevices);
   s_cUpnp = 0;
   NetUpnpBegin(hwnd, UM_UPNP, s_nSearch);
   ShowTop(hwnd, s_szWanted);
}

/* This line is new. */
static VOID
GoBackTo(INT i)
{
   const ITEM *pItem = ItemAt(i);

   if (!s_bTouched && s_szWanted[0] && pItem && !lstrcmpi(pItem->szPath, s_szWanted))
      Select(i);
}

/* A folder is shown of a device that was connected here and is not any more. */
static BOOL
IsUnplugged(const NETDEVICES *pNow)
{
   INT i, k;

   for (i = 0; i < s_devices.c; i++)
      if (!s_devices.a[i].bMedia && !StrCmpNW(s_devices.a[i].szUrl, s_szServer, lstrlen(s_devices.a[i].szUrl))) {
         for (k = 0; k < pNow->c && lstrcmp(pNow->a[k].szUrl, s_devices.a[i].szUrl); k++)
            ;
         return k == pNow->c;
      }
   return FALSE;
}

/* The list of the top once more, with the line where it was. */
static VOID
ShowTopAgain(HWND hwnd)
{
   const ITEM *pItem = ItemAt(Selected());
   WCHAR szPath[NETPATH_CCH] = L"";
   BOOL bLast = pItem && pItem->nKind == KIND_ADD;       /* this one has no path to know it by */

   if (s_szServer[0])
      return;
   if (pItem)
      lstrcpyn(szPath, pItem->szPath, COUNTOF(szPath));
   ShowTop(hwnd, szPath);
   if (bLast)
      Select(ListView_GetItemCount(s_hwndList) - 1);
}

/* The devices there are now. What the user is on stays where it is, unless it is gone. */
static VOID
OnDevices(HWND hwnd, NETDEVICES *pDevices)
{
   BOOL bFirst = !s_bTouched && !s_szWanted[0] && !CountDevices(), bUnplugged;
   INT i, c = 0;

   if (pDevices->c < 0)
      return;                          /* Windows did not say */

   /* Media servers are on the network, and shown only if the user wants to see what is there. */
   pDevices->c = min(max(pDevices->c, 0), NETDEVICES_MAX);
   for (i = 0; i < pDevices->c; i++)
      if (!pDevices->a[i].bMedia || NetUpnpIsOn())
         pDevices->a[c++] = pDevices->a[i];
   ZeroMemory(&pDevices->a[c], (NETDEVICES_MAX - c) * sizeof(NETDEVICE));
   pDevices->c = c;
   if (!memcmp(pDevices, &s_devices, sizeof(s_devices)))
      return;
   bUnplugged = s_szServer[0] && IsUnplugged(pDevices);
   s_devices = *pDevices;
   NetDeviceForget();
   if (s_bEntering)
      s_bStale = TRUE;                 /* a new list would end that */
   else if (bUnplugged)
      ShowTop(hwnd, NULL);
   else if (bFirst && CountDevices() && !s_szServer[0])
      ShowTop(hwnd, NULL);
   else
      ShowTopAgain(hwnd);
}

static VOID
OnUpnp(const NETUPNP *pUpnp)
{
   const ITEM *pItem;
   INT i;

   if (s_cUpnp >= UPNP_MAX)
      return;
   for (i = 0; i < s_cUpnp; i++)
      if (pUpnp->szId[0] && !lstrcmp(s_aUpnp[i].szId, pUpnp->szId))
         return;
   s_aUpnp[s_cUpnp] = *pUpnp;
   if (!s_aUpnp[s_cUpnp].szId[0])
      lstrcpyn(s_aUpnp[s_cUpnp].szId, pUpnp->szName, COUNTOF(s_aUpnp[s_cUpnp].szId));
   s_cUpnp++;
   if (s_szServer[0])
      return;

   /* Behind those of its kind, and the other lines stay as they are: else the one with the keyboard is read again. */
   for (i = 0; (pItem = ItemAt(i)) != NULL && (pItem->nKind == KIND_DEVICE || pItem->nKind == KIND_COMPUTER ||
      pItem->nKind == KIND_UPNP); i++)
      ;
   if (AddUpnp(i, &s_aUpnp[s_cUpnp - 1]))
      GoBackTo(i);
}

static VOID
OnFound(HWND hwnd, NETCOMPUTER *pComputer)
{
   ITEM *pItem;
   INT i, iAt = 0;

   if (!pComputer)
      s_bSearching = FALSE;
   else if (s_cComputers < COMPUTERS_MAX) {
      for (i = 0; i < s_cComputers; i++) {
         if (!lstrcmpi(s_aComputers[i].szAddress, pComputer->szAddress))
            return;
         if (lstrcmpi(s_aComputers[i].szName, pComputer->szName) <= 0)
            iAt = i + 1;
      }
      MoveMemory(&s_aComputers[iAt + 1], &s_aComputers[iAt], (s_cComputers - iAt) * sizeof(NETCOMPUTER));
      s_aComputers[iAt] = *pComputer;
      s_cComputers++;
      if (!s_szServer[0]) {
         pItem = ItemAt(Selected());
         AddComputer(iAt);
         GoBackTo(CountDevices() + iAt);
         if (!s_bTouched && s_cComputers == 1 && pItem && pItem->nKind == KIND_ADD)
            Select(0);
      }
   }
   if (!s_szServer[0])
      ShowWords(hwnd);
}

/* ---- Going in ---- */

static VOID
OpenServer(HWND hwnd, LPCWSTR pszPath, LPCWSTR pszName)
{
   WCHAR szPath[NETPATH_CCH], szName[NETTITLE_CCH];

   if (s_bAsking)
      return;

   /* Both may be in the line that goes now. */
   lstrcpyn(szPath, pszPath, COUNTOF(szPath));
   lstrcpyn(szName, pszName, COUNTOF(szName));
   lstrcpyn(s_szServer, szPath, COUNTOF(s_szServer));
   lstrcpyn(s_szServerName, szName, COUNTOF(s_szServerName));
   s_bEntering = FALSE;
   s_bCleared = FALSE;
   ShowWords(hwnd);

   s_bAsking = NetWebIs(szPath) ? NetWebList(hwnd, UM_PAGED, ++s_nJob, szPath) :
      NetShareList(hwnd, UM_LISTED, ++s_nJob, szPath);
   if (s_bAsking)
      SetTimer(hwnd, ID_WAITTIMER, WAIT_LINE_MS, NULL);
   else
      ShowTop(hwnd, s_szPlace);
}

/* From the list of computers and places. */
static VOID
OpenPlace(HWND hwnd, const ITEM *pItem)
{
   if (s_bAsking)
      return;
   lstrcpyn(s_szPlace, pItem->szPath, COUNTOF(s_szPlace));
   lstrcpyn(s_szPlaceName, pItem->szName, COUNTOF(s_szPlaceName));
   s_szRoot[0] = s_szBefore[0] = s_szCameFrom[0] = CHAR_NULL;
   OpenServer(hwnd, s_szPlace, s_szPlaceName);
}

/* From one folder on the web to another. If that fails, the first one is still there. */
static VOID
OpenWebFolder(HWND hwnd, LPCWSTR pszUrl, LPCWSTR pszCameFrom)
{
   WCHAR szName[NETTITLE_CCH];

   if (s_bAsking)
      return;
   lstrcpyn(s_szCameFrom, pszCameFrom, COUNTOF(s_szCameFrom));
   lstrcpyn(s_szBefore, s_szServer, COUNTOF(s_szBefore));
   if (lstrcmp(pszUrl, s_szRoot) == 0)
      lstrcpyn(szName, s_szPlaceName, COUNTOF(szName));
   else
      NetIndexName(pszUrl, szName, COUNTOF(szName));
   OpenServer(hwnd, pszUrl, szName);
}

/* Only if it takes a moment: a line that is gone at once made the next one be read twice. */
static VOID
ShowWaiting(HWND hwnd)
{
   WCHAR sz[TEXT_CCH];

   KillTimer(hwnd, ID_WAITTIMER);
   if (!s_bAsking)
      return;
   s_bCleared = TRUE;
   ListView_DeleteAllItems(s_hwndList);
   Say(sz, COUNTOF(sz), IDS_NET_LOOKINGAT, s_szServerName);
   Add(0, KIND_WAIT, sz, L"", L"");
   Select(0);
}

static VOID
OnListed(HWND hwnd, const NETANSWER *pAnswer)
{
   WCHAR sz[NETTITLE_CCH], szPath[NETPATH_CCH], szDrive[2] = L"";
   INT i;

   s_bAsking = FALSE;
   KillTimer(hwnd, ID_WAITTIMER);
   if (pAnswer->dwError) {
      WCHAR szName[NETTITLE_CCH];

      lstrcpyn(szName, s_szServerName, COUNTOF(szName));
      ShowTop(hwnd, s_szPlace);
      ShowError(hwnd, pAnswer->dwError, szName);
      return;
   }

   ListView_DeleteAllItems(s_hwndList);
   for (i = 0; i < pAnswer->cShares; i++) {
      wnsprintfW(szPath, COUNTOF(szPath), L"%s\\%s", s_szServer, pAnswer->aShares[i].szName);
      if ((szDrive[0] = NetDriveOf(szPath)) != 0)
         Say(sz, COUNTOF(sz), IDS_NET_DRIVE, szDrive);
      else
         Say(sz, COUNTOF(sz), IDS_NET_SHARE, NULL);
      Add(i, KIND_SHARE, pAnswer->aShares[i].szName, szPath,
         pAnswer->aShares[i].szRemark[0] && !szDrive[0] ? pAnswer->aShares[i].szRemark : sz);
   }
   if (!pAnswer->cShares) {
      Say(sz, COUNTOF(sz), IDS_NET_NOSHARES, NULL);
      Add(0, KIND_NONE, sz, L"", L"");
   }
   Select(0);
   SayCount(sz, COUNTOF(sz), IDS_NET_NOSHARES, IDS_NET_ONESHARE, IDS_NET_SHARES, pAnswer->cShares);
   SetDlgItemText(hwnd, IDC_NET_STATUS, sz);
}

/* The page did not come: back to where we were. */
static VOID
OnNoPage(HWND hwnd, DWORD dwError)
{
   WCHAR szName[NETTITLE_CCH], szBefore[NETPATH_CCH];

   lstrcpyn(szName, s_szServerName, COUNTOF(szName));
   lstrcpyn(szBefore, s_szBefore, COUNTOF(szBefore));
   s_szBefore[0] = CHAR_NULL;
   if (!szBefore[0])
      ShowTop(hwnd, s_szPlace);
   else {
      /* If the list has to be read again, the line goes to what could not be opened. */
      lstrcpyn(s_szCameFrom, s_szServer, COUNTOF(s_szCameFrom));
      lstrcpyn(s_szServer, szBefore, COUNTOF(s_szServer));
      if (lstrcmp(szBefore, s_szRoot) == 0)
         lstrcpyn(s_szServerName, s_szPlaceName, COUNTOF(s_szServerName));
      else
         NetIndexName(szBefore, s_szServerName, COUNTOF(s_szServerName));
      if (s_bCleared)
         OpenServer(hwnd, s_szServer, s_szServerName);
      else
         ShowWords(hwnd);
   }
   ShowError(hwnd, dwError, szName);
}

static VOID
OnPaged(HWND hwnd, const NETPAGE *pPage)
{
   WCHAR sz[NETTITLE_CCH];
   INT i, iSelect = 0;

   s_bAsking = FALSE;
   KillTimer(hwnd, ID_WAITTIMER);
   if (pPage->dwError) {
      OnNoPage(hwnd, pPage->dwError);
      return;
   }

   lstrcpyn(s_szServer, pPage->szUrl, COUNTOF(s_szServer));
   if (!s_szRoot[0])
      lstrcpyn(s_szRoot, s_szServer, COUNTOF(s_szRoot));
   SendMessage(s_hwndList, WM_SETREDRAW, FALSE, 0);
   ListView_DeleteAllItems(s_hwndList);
   for (i = 0; i < pPage->cEntries; i++) {
      const NETENTRY *pEntry = &pPage->pEntries[i];

      if (pEntry->bFolder)
         Say(sz, COUNTOF(sz), pEntry->szAbout[0] ? IDS_NET_FOLDERABOUT : IDS_NET_FOLDER, pEntry->szAbout);
      else
         lstrcpyn(sz, pEntry->szAbout, COUNTOF(sz));
      Add(i, pEntry->bFolder ? KIND_WEBFOLDER : KIND_WEBFILE, pEntry->szName, pEntry->szUrl, sz);
      if (lstrcmp(pEntry->szUrl, s_szCameFrom) == 0)
         iSelect = i;
   }
   SayCount(sz, COUNTOF(sz), IDS_NET_NOFILES, IDS_NET_ONEFILE, IDS_NET_FILES, pPage->cEntries);
   if (!pPage->cEntries)
      Add(0, KIND_NONE, sz, L"", L"");
   SendMessage(s_hwndList, WM_SETREDRAW, TRUE, 0);
   Select(iSelect);
   SetDlgItemText(hwnd, IDC_NET_STATUS, sz);
   /* The line that has come is read by itself if the keyboard is there. */
   if (s_bTellDone && NetLocalHasKeyboard())
      SayAloud(IDS_JOB_HASCOMPLETED, NULL);
   s_bTellDone = FALSE;
}

static BOOL
Start(LPCWSTR pszArgument)
{
   WCHAR szExe[MAX_PATH], szCommand[MAX_PATH + NETPATH_CCH + 8];
   STARTUPINFO si;
   PROCESS_INFORMATION pi;

   if (!GetModuleFileName(NULL, szExe, COUNTOF(szExe)))
      return FALSE;
   wnsprintfW(szCommand, COUNTOF(szCommand), L"\"%s\" %s", szExe, pszArgument);
   ZeroMemory(&si, sizeof(si));
   si.cb = sizeof(si);
   FrontPass_Give();
   if (!CreateProcess(szExe, szCommand, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
      return FALSE;
   CloseHandle(pi.hThread);
   CloseHandle(pi.hProcess);
   return TRUE;
}

VOID
NetworkShowFile(HWND hwnd, LPCWSTR pszPath)
{
   WCHAR sz[NETPATH_CCH + 16];

   wnsprintfW(sz, COUNTOF(sz), L"%s \"%s\"", SELECT_SWITCH, pszPath);
   if (!Start(sz))
      ShowError(hwnd, GetLastError(), PathFindFileName(pszPath));
}

static VOID
Enter(HWND hwnd, const ITEM *pItem)
{
   if (s_bEntering)
      return;
   s_entering = *pItem;
   s_bEntering = NetShareEnter(hwnd, UM_ENTERED, ++s_nJob, s_entering.szPath);
   if (s_bEntering)
      SetCursor(LoadCursor(NULL, IDC_WAIT));
}

static VOID
OnEntered(HWND hwnd, const NETANSWER *pAnswer)
{
   WCHAR szQuoted[NETPATH_CCH + 4], szRoot[] = L"?:\\";

   s_bEntering = FALSE;
   SetCursor(LoadCursor(NULL, IDC_ARROW));
   if (pAnswer->dwError)
      ShowError(hwnd, pAnswer->dwError, s_entering.szName);
   else if (StrChrW(s_entering.szPath, L'"'))
      ShowError(hwnd, ERROR_INVALID_NAME, s_entering.szName);
   else {
      /* A drive opens as the drive it is. */
      szRoot[0] = s_entering.szName[0];
      wnsprintfW(szQuoted, COUNTOF(szQuoted), L"\"%s\"",
         s_entering.nKind == KIND_DRIVE && GetDriveType(szRoot) == DRIVE_REMOTE ? szRoot : s_entering.szPath);
      if (!Start(szQuoted))
         ShowError(hwnd, GetLastError(), s_entering.szName);
   }
   if (s_bStale)
      ShowTopAgain(hwnd);
}

/* The name goes with the address, until the user has written another one. */
static VOID
SuggestName(HWND hwnd)
{
   HWND hwndName = GetDlgItem(hwnd, IDC_NET_NAME);
   WCHAR szTyped[NETPATH_CCH], szPath[NETPATH_CCH], szName[NETTITLE_CCH] = L"";

   if (SendMessage(hwndName, EM_GETMODIFY, 0, 0) && GetWindowTextLength(hwndName))
      return;
   GetDlgItemText(hwnd, IDC_NET_PATH, szTyped, COUNTOF(szTyped));
   if (NetPlaceRead(szTyped, szPath, COUNTOF(szPath)))
      NetPlaceName(szPath, szName, COUNTOF(szName));
   SetWindowText(hwndName, szName);
}

/* What the box about a place begins with, and what comes of it. */
typedef struct {
   BOOL bChange;                          /* there is this one already */
   WCHAR szPath[NETPATH_CCH];
   WCHAR szName[NETTITLE_CCH];
} PLACEBOX;

static INT_PTR CALLBACK
PlaceDlgProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
   WCHAR szTyped[NETPATH_CCH], szPath[NETPATH_CCH], szName[NETTITLE_CCH], sz[256];
   PLACEBOX *pBox = (PLACEBOX *)GetWindowLongPtr(hwnd, DWLP_USER);
   BOOL bRead;

   switch (uMsg) {
   case WM_INITDIALOG:
      if (pBox)
         return TRUE;            /* not from Windows */
      pBox = (PLACEBOX *)lParam;
      SetWindowLongPtr(hwnd, DWLP_USER, lParam);
      SendDlgItemMessage(hwnd, IDC_NET_PATH, EM_LIMITTEXT, NETPATH_CCH - 4, 0);
      SendDlgItemMessage(hwnd, IDC_NET_NAME, EM_LIMITTEXT, NETTITLE_CCH - 1, 0);
      if (!pBox->bChange)
         return TRUE;
      Say(sz, COUNTOF(sz), IDS_NET_RENAME, NULL);
      SetWindowText(hwnd, sz);
      SetDlgItemText(hwnd, IDC_NET_NAME, pBox->szName);
      SendDlgItemMessage(hwnd, IDC_NET_NAME, EM_SETMODIFY, TRUE, 0);       /* it stays if the address changes */
      SetDlgItemText(hwnd, IDC_NET_PATH, pBox->szPath);
      SendDlgItemMessage(hwnd, IDC_NET_NAME, EM_SETSEL, 0, -1);
      SetFocus(GetDlgItem(hwnd, IDC_NET_NAME));
      return FALSE;

   case WM_COMMAND:
      if (LOWORD(wParam) == IDCANCEL)
         EndDialog(hwnd, FALSE);
      if (LOWORD(wParam) == IDC_NET_PATH && HIWORD(wParam) == EN_CHANGE)
         SuggestName(hwnd);
      if (LOWORD(wParam) != IDOK)
         break;
      GetDlgItemText(hwnd, IDC_NET_PATH, szTyped, COUNTOF(szTyped));
      GetDlgItemText(hwnd, IDC_NET_NAME, szName, COUNTOF(szName));
      StrTrimW(szName, L" \t");
      bRead = NetPlaceRead(szTyped, szPath, COUNTOF(szPath));
      if (bRead && !szName[0])
         NetPlaceName(szPath, szName, COUNTOF(szName));
      if (bRead && (pBox->bChange ? NetPlaceChange(pBox->szPath, szName, szPath) : NetPlaceAdd(szName, szPath))) {
         lstrcpyn(pBox->szPath, szPath, COUNTOF(pBox->szPath));
         EndDialog(hwnd, TRUE);
      }
      else {
         Say(sz, COUNTOF(sz), IDS_NET_NOTAPLACE, NULL);
         GetWindowText(hwnd, szName, COUNTOF(szName));
         MessageBox(hwnd, sz, szName, MB_OK | MB_ICONEXCLAMATION);
         SendMessage(hwnd, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(hwnd, IDC_NET_PATH), TRUE);
      }
      return TRUE;
   }
   return FALSE;
}

/* On the web one folder up, but not further than the place begins. */
static VOID
GoUp(HWND hwnd)
{
   WCHAR szUp[NETPATH_CCH], szFrom[NETPATH_CCH];
   INT cch;

   if (!s_szServer[0])
      MessageBeep(MB_OK);
   else if (!s_bAsking && s_szRoot[0] && lstrlen(s_szServer) > lstrlen(s_szRoot) &&
      StrCmpNW(s_szServer, s_szRoot, lstrlen(s_szRoot)) == 0) {
      lstrcpyn(szFrom, s_szServer, COUNTOF(szFrom));
      lstrcpyn(szUp, s_szServer, COUNTOF(szUp));
      for (cch = lstrlen(szUp) - 1; cch > 0 && szUp[cch - 1] != L'/'; cch--)
         ;
      szUp[cch] = CHAR_NULL;
      OpenWebFolder(hwnd, szUp, szFrom);
   }
   else
      ShowTop(hwnd, s_szPlace);
}

/* ---- Uploads and downloads ---- */

static BOOL
IsOnServer(const ITEM *pItem)
{
   return pItem && (pItem->nKind == KIND_WEBFILE || pItem->nKind == KIND_WEBFOLDER);
}

/* The keyboard goes to what has come, unless the user has gone on meanwhile. */
static BOOL
OnJobOver(const NETJOB *pJob)
{
   HWND hwnd = s_hwndNetwork;
   const ITEM *pItem = ItemAt(Selected());
   WCHAR szFolder[NETPATH_CCH], szLine[NETPATH_CCH];
   BOOL bFolder = IsWindowVisible(hwnd) && !s_bAsking && lstrcmp(s_szServer, pJob->szFolder) == 0;
   BOOL bHere = IsHere(), bStill, bDone = pJob->nState == JOB_DONE;

   if (!pJob->bUpload) {
      NetLocalCame(pJob->szFolder);
      if (pJob->nState == JOB_DONE && pJob->nView && GetActiveWindow())        /* this one or the transfers */
         NetViewOpen(hwnd, pJob->szFolder, (NETVIEW)pJob->nView);
      else if (pJob->nState == JOB_DONE && !pJob->dwError && IsWindowVisible(hwnd))
         SayAloud(IDS_NET_ISSAVED, pJob->szName);
      else if (pJob->nState != JOB_STOPPED && bHere)
         NetworkShowError(hwnd, IDS_NET_CANNOTSAVE, pJob->dwError, pJob->szName);
      return bHere;
   }

   if (!bFolder)
      return FALSE;
   /* The job may be gone when the box closes. */
   bStill = !pItem || lstrcmp(pItem->szPath, pJob->szFrom) == 0;
   lstrcpyn(szFolder, pJob->szFolder, COUNTOF(szFolder));
   lstrcpyn(szLine, bStill || !pItem ? pJob->szLast : pItem->szPath, COUNTOF(szLine));
   if (pJob->nState == JOB_FAILED && bHere) {
      bStill = TRUE;
      NetworkShowError(hwnd, IDS_NET_CANNOTSEND, pJob->dwError, pJob->szEnd);
   }
   if (szLine[0] && lstrcmp(s_szServer, szFolder) == 0) {
      s_bTellDone = bDone;
      OpenWebFolder(hwnd, szFolder, szLine);
   }
   return bHere && bStill;
}

static VOID
Show(VOID)
{
   if (IsIconic(s_hwndNetwork))
      ShowWindow(s_hwndNetwork, SW_RESTORE);
   ShowWindow(s_hwndNetwork, SW_SHOW);
   SetForegroundWindow(GetLastActivePopup(s_hwndNetwork));
}

static VOID
GoToFolder(LPCWSTR pszFolder)
{
   Show();
   if (lstrcmp(s_szServer, pszFolder))
      OpenWebFolder(s_hwndNetwork, pszFolder, L"");
}

/* Nobody is here, and nothing is left to do: the servers are not open any more, either. */
static VOID
OnAllOver(BOOL bCanceled)
{
   if (IsWindowVisible(s_hwndNetwork))
      return;

   /* What was canceled may still have to take its half away again, and the server wants to know who it is. */
   if (bCanceled)
      SetTimer(s_hwndNetwork, ID_FORGETTIMER, FORGET_MS, NULL);
   else
      NetWhoForget();
   ShowTop(s_hwndNetwork, s_szPlace);
}

static VOID
OnPutAway(VOID)
{
   if (!IsWindowVisible(s_hwndNetwork))
      PostQuitMessage(0);
}

static const NETJOBSOWNER c_owner = { OnJobOver, GoToFolder, OnAllOver, OnPutAway };

/* As long as something goes to or from a server, the window is only hidden, and can be opened again. */
static VOID
CloseIt(VOID)
{
   if (NetQueueBusy() || NetJobsIsShown()) {
      ShowWindow(s_hwndNetwork, SW_HIDE);
      if (!NetQueueBusy())
         OnAllOver(FALSE);
   }
   else
      PostQuitMessage(0);
}

static VOID
QueueIt(NETJOB *pJob, UINT ids)
{
   const ITEM *pItem = ItemAt(Selected());
   WCHAR szName[NETTITLE_CCH];
   BOOL bUpload = pJob->bUpload;        /* if it is not taken, it is gone afterwards */

   lstrcpyn(szName, pJob->szName, COUNTOF(szName));
   if (pItem)
      lstrcpyn(pJob->szFrom, pItem->szPath, COUNTOF(pJob->szFrom));
   pJob->pWork->hwnd = s_hwndNetwork;
   if (NetJobsAdd(&c_owner, pJob))
      SayAloud(ids, szName);
   else
      NetworkShowError(s_hwndNetwork, bUpload ? IDS_NET_CANNOTSEND : IDS_NET_CANNOTSAVE, ERROR_BUSY, szName);
}

/* A file or a folder of a web or FTP server, into the folder of this PC that is shown, or where the user says. nView: a
   copy of a file, to be looked at. */
static VOID
SaveIt(HWND hwnd, LPCWSTR pszUrl, LPCWSTR pszName, NETVIEW nView)
{
   NETJOB *pJob;
   WCHAR szName[NETTITLE_CCH], szFolder[MAX_PATH];
   LPCWSTR pszFolder = nView ? szFolder : NetLocalIsOn() && NetLocalFolder()[0] ? NetLocalFolder() : NULL;
   DWORD dwError = nView ? NetViewFolder(szFolder) : NO_ERROR;

   lstrcpyn(szName, pszName, COUNTOF(szName));
   pJob = dwError ? NULL : NetQueueNew();
   if (!dwError)
      dwError = pJob ? NetSaveNew(hwnd, pszUrl, szName, pszFolder, &pJob->pWork) : ERROR_NOT_ENOUGH_MEMORY;
   if (dwError) {
      LocalFree(pJob);
      NetworkShowError(hwnd, IDS_NET_CANNOTSAVE, dwError, szName);
      return;
   }
   pJob->nView = nView;
   lstrcpyn(pJob->szName, szName, COUNTOF(pJob->szName));
   lstrcpyn(pJob->szFolder, NetSavePath(pJob->pWork), COUNTOF(pJob->szFolder));
   lstrcpyn(pJob->szWhere, pJob->szFolder, COUNTOF(pJob->szWhere));
   PathRemoveFileSpec(pJob->szWhere);
   PathStripPath(pJob->szWhere);
   QueueIt(pJob, IDS_NET_SAVING);
}

static VOID
SaveFile(HWND hwnd, NETVIEW nView)
{
   const ITEM *pItem = ItemAt(Selected());
   ITEM item;

   if (!IsOnServer(pItem)) {
      MessageBeep(MB_OK);
      return;
   }
   /* The list may change while the user is asked. */
   item = *pItem;
   SaveIt(hwnd, item.szPath, item.szName, nView);
}

/* The folder of a device is shown that nothing can be put into: a media server only plays, and the first level of a device
   are its disks. */
static BOOL
IsOnlyRead(VOID)
{
   INT i;

   if (!NetDeviceIs(s_szServer))
      return FALSE;
   for (i = 0; i < s_devices.c; i++)
      if (!s_devices.a[i].bMedia && lstrcmp(s_devices.a[i].szUrl, s_szServer) != 0 &&
         StrCmpNW(s_devices.a[i].szUrl, s_szServer, lstrlen(s_devices.a[i].szUrl)) == 0)
         return !NetDevicePutIs();
   return TRUE;
}

/* The folder of a server is shown, and not only one file of it. Whether it takes files is seen when one is sent. */
static BOOL
CanUpload(VOID)
{
   return NetWebIs(s_szServer) && !IsOnlyRead() && !s_bAsking &&
      s_szServer[lstrlen(s_szServer) - 1] == L'/';
}

/* "Report.txt" and "report.txt" are the same file on many servers. */
static NETTHERE
IsInList(LPCWSTR pszName)
{
   const ITEM *pItem;
   INT i;

   for (i = 0; (pItem = ItemAt(i)) != NULL; i++)
      if ((pItem->nKind == KIND_WEBFILE || pItem->nKind == KIND_WEBFOLDER) && lstrcmpi(pItem->szName, pszName) == 0)
         return pItem->nKind == KIND_WEBFILE ? NETTHERE_FILE : NETTHERE_FOLDER;
   return NETTHERE_NOTHING;
}

static VOID
TellOnlyRead(HWND hwnd)
{
   WCHAR sz[256], szCaption[64];

   Say(sz, COUNTOF(sz), IDS_NET_ONLYREAD, NULL);
   Say(szCaption, COUNTOF(szCaption), IDS_NET_TITLE, NULL);
   MessageBox(hwnd, sz, szCaption, MB_OK | MB_ICONINFORMATION);
}

/* Files and folders of this PC, into the folder that is shown. pszPaths as for NetSendNew. */
static VOID
Upload(HWND hwnd, LPCWSTR pszPaths)
{
   WCHAR szFolder[NETPATH_CCH], szWhere[NETTITLE_CCH];
   NETJOB *pJob;
   DWORD dwError;

   if (IsOnlyRead()) {
      TellOnlyRead(hwnd);
      return;
   }
   if (!CanUpload()) {
      MessageBeep(MB_OK);
      return;
   }
   lstrcpyn(szFolder, s_szServer, COUNTOF(szFolder));
   lstrcpyn(szWhere, s_szServerName, COUNTOF(szWhere));
   pJob = NetQueueNew();
   dwError = pJob ? NetSendNew(hwnd, szFolder, pszPaths, IsInList, &pJob->pWork) : ERROR_NOT_ENOUGH_MEMORY;
   if (dwError) {
      LocalFree(pJob);
      NetworkShowError(hwnd, IDS_NET_CANNOTSEND, dwError, szWhere);
      return;
   }
   pJob->bUpload = TRUE;
   NetSendName(pJob->pWork, pJob->szName, COUNTOF(pJob->szName));
   lstrcpyn(pJob->szFolder, szFolder, COUNTOF(pJob->szFolder));
   lstrcpyn(pJob->szWhere, szWhere, COUNTOF(pJob->szWhere));
   QueueIt(pJob, IDS_NET_SENDING);
}

/* What is selected in the folder of this PC, or what the user says. */
static VOID
UploadChosen(HWND hwnd)
{
   LPWSTR pszPaths = NetLocalChosen();

   if (pszPaths || !NetLocalIsOn())
      Upload(hwnd, pszPaths);
   else
      MessageBeep(MB_OK);
   LocalFree(pszPaths);
}

/* ---- Copy and paste ---- */

static VOID
Copy(HWND hwnd)
{
   const ITEM *pItem = ItemAt(Selected());

   if (NetLocalHasKeyboard()) {
      LPWSTR pszPaths = NetLocalChosen();

      if (!pszPaths || !NetClipCopyFiles(hwnd, pszPaths))
         MessageBeep(MB_OK);
      LocalFree(pszPaths);
      return;
   }
   if (!pItem || !pItem->szPath[0] || pItem->nKind == KIND_UPNP ||
      !NetClipCopy(hwnd, pItem->szPath, IsOnServer(pItem) ? pItem->szName : NULL))
      MessageBeep(MB_OK);
}

static VOID
Paste(HWND hwnd)
{
   LPWSTR pszPaths;
   BOOL bServer = NetClipIs();
   WCHAR sz[256], szCaption[64], szUrl[NETPATH_CCH], szName[NETTITLE_CCH];

   if (NetLocalHasKeyboard()) {
      if (bServer && NetLocalFolder()[0] && NetClipGet(hwnd, szUrl, szName))
         SaveIt(hwnd, szUrl, szName, VIEW_NOT);
      else
         MessageBeep(MB_OK);
      return;
   }
   pszPaths = NetClipFiles(hwnd);

   if (bServer && CanUpload()) {
      Say(sz, COUNTOF(sz), IDS_NET_ONLYTOPC, NULL);
      Say(szCaption, COUNTOF(szCaption), IDS_NET_TITLE, NULL);
      MessageBox(hwnd, sz, szCaption, MB_OK | MB_ICONEXCLAMATION);
   }
   else if (pszPaths && (CanUpload() || IsOnlyRead()))
      Upload(hwnd, pszPaths);
   else
      MessageBeep(MB_OK);
   LocalFree(pszPaths);
}

/* A new place, or another name for this one. */
static VOID
AskPlace(HWND hwnd, const ITEM *pItem)
{
   PLACEBOX box;

   ZeroMemory(&box, sizeof(box));
   if (pItem) {
      box.bChange = TRUE;
      lstrcpyn(box.szPath, pItem->szPath, COUNTOF(box.szPath));
      lstrcpyn(box.szName, pItem->szName, COUNTOF(box.szName));
   }
   if (DialogBoxParam(hAppInstance, L"NETPLACEDLG", hwnd, PlaceDlgProc, (LPARAM)&box) == TRUE)
      ShowTop(hwnd, box.szPath);
}

static VOID
OpenPage(HWND hwnd, const ITEM *pItem)
{
   LPCWSTR pszPage = PageOf(pItem);
   WCHAR sz[TEXT_CCH], szCaption[64], szPage[NETUPNP_PAGE_CCH], szName[NETTITLE_CCH];

   /* A new list may come while the browser is started. */
   lstrcpyn(szPage, pszPage ? pszPage : L"", COUNTOF(szPage));
   lstrcpyn(szName, pItem->szName, COUNTOF(szName));
   if (szPage[0] && NetWebOpenPage(hwnd, szPage))
      return;
   Say(sz, COUNTOF(sz), IDS_NET_NOPAGEOFITS, szName);
   Say(szCaption, COUNTOF(szCaption), IDS_NET_TITLE, NULL);
   MessageBox(hwnd, sz, szCaption, MB_OK | MB_ICONINFORMATION);
}

/* What would run is not looked at: that is saved first. */
static BOOL
IsProgram(LPCWSTR pszName)
{
   static const WCHAR szTypes[] = L".exe.com.bat.cmd.msi.msp.mst.scr.pif.lnk.url.cpl.hta.reg.vbs.vbe.js.jse.wsf.wsh.wsc.sct"
      L".ps1.psm1.jar.msc.chm.hlp.inf.gadget.application.appref-ms.settingcontent-ms.library-ms.search-ms.msix.appx"
      L".appinstaller.py.pyw.rdp.iso.img.vhd.vhdx.";
   WCHAR szType[32];

   wnsprintfW(szType, COUNTOF(szType), L"%s.", PathFindExtension(pszName));
   return lstrlen(szType) > 2 && StrStrI(szTypes, szType) != NULL;
}

/* Enter on a file of a device opens it, as nobody thinks of a device as something to save from. What a media server has is
   somebody else's: only what such servers are for. */
static BOOL
IsOpened(const ITEM *pItem)
{
   static const WCHAR szPictures[] = L".jpg.jpeg.png.gif.bmp.tif.tiff.webp.";
   WCHAR szType[16];

   if (!NetDeviceIsMedia(pItem->szPath))
      return !IsProgram(pItem->szName);
   wnsprintfW(szType, COUNTOF(szType), L"%s.", PathFindExtension(pItem->szName));
   return NetWebIsPlayed(pItem->szName) || (lstrlen(szType) > 2 && StrStrI(szPictures, szType));
}

static VOID
Choose(HWND hwnd)
{
   const ITEM *pItem = ItemAt(Selected());
   ITEM item;

   if (!pItem)
      return;
   /* A new list may come while a program is started. */
   item = *pItem;
   pItem = &item;
   s_bTouched = TRUE;
   switch (pItem->nKind) {
   case KIND_PLACE:
      if (!NetWebIs(pItem->szPath) && StrChrW(pItem->szPath + 2, L'\\')) {
         Enter(hwnd, pItem);
         break;
      }
      /* fall through */
   case KIND_COMPUTER:
   case KIND_DEVICE:
      OpenPlace(hwnd, pItem);
      break;

   case KIND_UPNP:
      OpenPage(hwnd, pItem);
      break;

   case KIND_WEBFOLDER:
      if (!pItem->szPath[0]) {
         ShowError(hwnd, ERROR_FILENAME_EXCED_RANGE, pItem->szName);
         break;
      }
      OpenWebFolder(hwnd, pItem->szPath, L"");
      break;

   case KIND_WEBFILE:
      if (!pItem->szPath[0])
         ShowError(hwnd, ERROR_FILENAME_EXCED_RANGE, pItem->szName);
      else if (NetDeviceIs(pItem->szPath) && IsOpened(pItem))
         SaveFile(hwnd, VIEW_OPEN);
      else if (NetWebOnlySaves(pItem->szPath))
         SaveFile(hwnd, VIEW_NOT);
      else if (!NetWebOpen(hwnd, pItem->szPath))
         ShowError(hwnd, GetLastError(), pItem->szName);
      break;

   case KIND_DRIVE:
   case KIND_SHARE:
      Enter(hwnd, pItem);
      break;

   case KIND_ADD:
      AskPlace(hwnd, NULL);
      break;

   case KIND_NONE:
      GoUp(hwnd);
      break;
   }
}

/* The computers have the names that they tell themselves. */
static VOID
Rename(HWND hwnd)
{
   const ITEM *pItem = ItemAt(Selected());

   if (pItem && pItem->nKind == KIND_PLACE)
      AskPlace(hwnd, pItem);
   else
      MessageBeep(MB_OK);
}

static VOID
Remove(VOID)
{
   INT i = Selected();
   const ITEM *pItem = ItemAt(i);

   if (pItem && pItem->nKind == KIND_PLACE && NetPlaceRemove(pItem->szPath)) {
      ListView_DeleteItem(s_hwndList, i);
      Select(i);
   }
   else
      MessageBeep(MB_OK);
}

/* A shared folder can have a drive letter; a computer cannot. */
static BOOL
IsFolder(const ITEM *pItem)
{
   return pItem && (pItem->nKind == KIND_SHARE || pItem->nKind == KIND_PLACE) &&
      StrChrW(pItem->szPath + 2, L'\\') != NULL;
}

/* The dialog of Windows, with the folder filled in: it asks for the letter, and whether to connect again at sign-in. */
static VOID
GiveDrive(HWND hwnd)
{
   const ITEM *pItem = ItemAt(Selected());
   CONNECTDLGSTRUCT cds;
   NETRESOURCE nr;
   WCHAR szPath[NETPATH_CCH], szName[NETTITLE_CCH], szText[NETTITLE_CCH], szProvider[128], szDrive[2] = L"";
   DWORD dwError;

   if (!IsFolder(pItem))
      return;
   lstrcpyn(szPath, pItem->szPath, COUNTOF(szPath));
   lstrcpyn(szName, pItem->szName, COUNTOF(szName));
   ZeroMemory(&nr, sizeof(nr));
   nr.dwType = RESOURCETYPE_DISK;
   nr.lpRemoteName = szPath;
   NetShareProvider(szProvider, COUNTOF(szProvider));
   nr.lpProvider = szProvider[0] ? szProvider : NULL;
   ZeroMemory(&cds, sizeof(cds));
   cds.cbStructure = sizeof(cds);
   cds.hwndOwner = hwnd;
   cds.lpConnRes = &nr;
   cds.dwFlags = CONNDLG_RO_PATH;
   dwError = WNetConnectionDialog1(&cds);
   if (dwError == NO_ERROR) {
      if (!s_szServer[0])
         ShowTop(hwnd, szPath);
      else if ((szDrive[0] = NetDriveOf(szPath)) != 0) {
         Say(szText, COUNTOF(szText), IDS_NET_DRIVE, szDrive);
         ListView_SetItemText(s_hwndList, Selected(), 1, szText);
      }
   }
   else if (dwError != (DWORD)-1)      /* -1: cancelled */
      ShowError(hwnd, dwError, szName);
}

/* Of the two folders, the one where the keyboard was last. */
static BOOL
IsLocal(VOID)
{
   return s_bLocal && NetLocalIsOn();
}

static VOID
Refresh(HWND hwnd)
{
   const ITEM *pItem = ItemAt(Selected());
   WCHAR szPath[NETPATH_CCH];

   if (NetWebIs(s_szServer) && !s_bAsking) {
      lstrcpyn(szPath, s_szServer, COUNTOF(szPath));
      OpenWebFolder(hwnd, szPath, pItem ? pItem->szPath : L"");
   }
   else if (s_szServer[0])
      OpenServer(hwnd, s_szServer, s_szServerName);
   else
      Search(hwnd);
}

/* ---- Properties ---- */

static BOOL
HasProperties(const ITEM *pItem)
{
   return pItem && pItem->nKind != KIND_UPNP && (NetDeviceIs(pItem->szPath) || pItem->nKind == KIND_SHARE || pItem->nKind == KIND_DRIVE);
}

static VOID
OnProperties(HWND hwnd, const VOID *pv)
{
   WCHAR sz[TEXT_CCH], szCaption[64];

   if (pv && NetDeviceShowProperties(hwnd, pv))
      return;
   Say(sz, COUNTOF(sz), IDS_NET_NOPROPERTIES, s_szAsked);
   Say(szCaption, COUNTOF(szCaption), IDS_NET_TITLE, NULL);
   MessageBox(hwnd, sz, szCaption, MB_OK | MB_ICONINFORMATION);
}

static VOID
ShowProperties(HWND hwnd)
{
   const ITEM *pItem = ItemAt(Selected());
   SHELLEXECUTEINFO sei;
   WCHAR szPath[NETPATH_CCH], szName[NETTITLE_CCH];

   if (!HasProperties(pItem)) {
      MessageBeep(MB_OK);
      return;
   }
   if (NetDeviceIs(pItem->szPath)) {
      lstrcpyn(s_szAsked, pItem->szName, COUNTOF(s_szAsked));
      if (!NetDeviceAskProperties(hwnd, UM_PROPERTIES, ++s_nProperties, pItem->szPath))
         OnProperties(hwnd, NULL);
      return;
   }
   lstrcpyn(szPath, pItem->szPath, COUNTOF(szPath));
   lstrcpyn(szName, pItem->szName, COUNTOF(szName));
   ZeroMemory(&sei, sizeof(sei));
   sei.cbSize = sizeof(sei);
   sei.fMask = SEE_MASK_INVOKEIDLIST | SEE_MASK_FLAG_NO_UI;
   sei.hwnd = hwnd;
   sei.lpVerb = L"properties";
   sei.lpFile = szPath;
   sei.nShow = SW_SHOWNORMAL;
   if (!ShellExecuteEx(&sei))
      ShowError(hwnd, GetLastError(), szName);
}

/* A button that goes off does not take the keyboard with it. */
static VOID
EnableButton(HWND hwnd, INT id, BOOL bOn)
{
   HWND hwndButton = GetDlgItem(hwnd, id);

   if (!bOn && GetFocus() == hwndButton)
      SendMessage(hwnd, WM_NEXTDLGCTL, (WPARAM)s_hwndList, TRUE);
   EnableWindow(hwndButton, bOn);
}

static VOID
ShowButtons(HWND hwnd)
{
   const ITEM *pItem = ItemAt(Selected());

   EnableButton(hwnd, IDC_NET_UP, IsLocal() ? NetLocalFolder()[0] != CHAR_NULL : s_szServer[0] != CHAR_NULL);
   EnableButton(hwnd, IDC_NET_SAVE, IsOnServer(pItem));
   EnableButton(hwnd, IDC_NET_UPLOAD, CanUpload() && (!NetLocalIsOn() || NetLocalIsChosen()));
   EnableButton(hwnd, IDC_NET_DRIVE, IsFolder(pItem));
   EnableButton(hwnd, IDC_NET_RENAME, pItem && pItem->nKind == KIND_PLACE);
   EnableButton(hwnd, IDC_NET_REMOVE, pItem && pItem->nKind == KIND_PLACE);
}

/* With the other folder there, nothing is asked any more: the points at the end go. */
static VOID
ShowTransferWords(HWND hwnd)
{
   WCHAR sz[64];

   Say(sz, COUNTOF(sz), NetLocalIsOn() ? IDS_LOCAL_SAVE : IDS_LOCAL_SAVEAS, NULL);
   SetDlgItemText(hwnd, IDC_NET_SAVE, sz);
   Say(sz, COUNTOF(sz), NetLocalIsOn() ? IDS_LOCAL_UPLOAD : IDS_LOCAL_UPLOADFILES, NULL);
   SetDlgItemText(hwnd, IDC_NET_UPLOAD, sz);
}

/* bKey: by Ctrl+2 and Ctrl+1, which say what they have done. */
static VOID
TurnLocal(HWND hwnd, BOOL bOn, BOOL bKey)
{
   BOOL bWas = NetLocalIsOn();

   NetLocalTurn(bOn);
   ShowTransferWords(hwnd);
   ShowButtons(hwnd);
   if (bKey && bOn) {
      SendMessage(hwnd, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(hwnd, IDC_LOCAL_LIST), TRUE);
      SayAloud(IDS_PAIR_TWO, NULL);
   }
   else if (bKey && bWas)
      SayAloud(IDS_PAIR_ONE, NULL);
   else if (bKey)
      MessageBeep(MB_OK);
}

static VOID
OnInit(HWND hwnd)
{
   HICON hicon = LoadIcon(hAppInstance, MAKEINTRESOURCE(APPICON));
   LVCOLUMN lvc;
   RECT rc;
   INT i;

   SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hicon);
   s_hwndNetwork = hwnd;
   s_hwndList = GetDlgItem(hwnd, IDC_NET_LIST);
   ListView_SetExtendedListViewStyle(s_hwndList, LVS_EX_FULLROWSELECT);
   GetClientRect(s_hwndList, &rc);
   ZeroMemory(&lvc, sizeof(lvc));
   /* The columns have no names: they would be read on every line, and say nothing that the lines do not. */
   lvc.mask = LVCF_WIDTH | LVCF_SUBITEM;
   for (i = 0; i < 2; i++) {
      lvc.iSubItem = i;
      lvc.cx = (rc.right - GetSystemMetrics(SM_CXVSCROLL)) / 2;
      ListView_InsertColumn(s_hwndList, i, &lvc);
   }
   NetLocalInit(hwnd);
   ShowTransferWords(hwnd);
   Search(hwnd);
   ShowButtons(hwnd);
}

static VOID
ShowLocalMenu(HWND hwnd, LPARAM lPoint)
{
   UINT auFits[8], uId;
   INT c = 0;

   auFits[c++] = IDOK;
   if (NetLocalIsChosen()) {
      auFits[c++] = IDC_NET_COPY;
      if (CanUpload())
         auFits[c++] = IDC_NET_UPLOAD;
   }
   if (NetClipIs() && NetLocalFolder()[0])
      auFits[c++] = IDC_NET_PASTE;
   auFits[c++] = IDC_NET_REFRESH;
   uId = NetMenuAsk(hwnd, GetDlgItem(hwnd, IDC_LOCAL_LIST), lPoint, auFits, c);
   if (uId)
      PostMessage(hwnd, WM_COMMAND, uId, 0);
}

static VOID
ShowMenu(HWND hwnd, LPARAM lPoint)
{
   const ITEM *pItem = ItemAt(Selected());
   BOOL bFile = pItem && pItem->nKind == KIND_WEBFILE, bKept = bFile && NetWebOnlySaves(pItem->szPath);
   UINT auFits[16], uId;
   WCHAR szPath[NETPATH_CCH];
   INT i, c = 0;

   if (!pItem || pItem->nKind == KIND_WAIT)
      return;
   s_bTouched = TRUE;
   /* What neither a player nor the browser gets is looked at in a copy. */
   if (pItem->nKind != KIND_NONE)
      auFits[c++] = bKept && !IsProgram(pItem->szName) ? IDC_NET_VIEW : IDOK;
   if (bFile)
      auFits[c++] = IDC_NET_VIEWWITH;
   if (PageOf(pItem) && pItem->nKind == KIND_DEVICE)
      auFits[c++] = IDC_NET_PAGE;
   if (IsOnServer(pItem))
      auFits[c++] = IDC_NET_SAVE;
   if (pItem->szPath[0] && pItem->nKind != KIND_UPNP)
      auFits[c++] = IDC_NET_COPY;
   if (CanUpload()) {
      if (IsClipboardFormatAvailable(CF_HDROP))
         auFits[c++] = IDC_NET_PASTE;
      auFits[c++] = IDC_NET_UPLOAD;
   }
   if (pItem->nKind == KIND_PLACE) {
      auFits[c++] = IDC_NET_RENAME;
      auFits[c++] = IDC_NET_REMOVE;
   }
   if (IsFolder(pItem))
      auFits[c++] = IDC_NET_DRIVE;
   auFits[c++] = IDC_NET_REFRESH;
   if (HasProperties(pItem))
      auFits[c++] = IDC_NET_PROPERTIES;
   lstrcpyn(szPath, pItem->szPath, COUNTOF(szPath));
   uId = NetMenuAsk(hwnd, s_hwndList, lPoint, auFits, c);
   if (!uId)
      return;
   /* The list may have been read again meanwhile. It is for the line that the menu was for. */
   pItem = ItemAt(Selected());
   if (!pItem || lstrcmp(pItem->szPath, szPath)) {
      for (i = 0; (pItem = ItemAt(i)) != NULL && lstrcmp(pItem->szPath, szPath); i++)
         ;
      if (!pItem)
         return;
      Select(i);
   }
   SendMessage(hwnd, WM_COMMAND, uId, 0);
}

/* The keys that both lists have. */
static VOID
OnCtrlKey(HWND hwnd, WORD vkKey)
{
   if (GetKeyState(VK_CONTROL) >= 0)
      return;
   if (vkKey == 'C')
      Copy(hwnd);
   else if (vkKey == 'V')
      PostMessage(hwnd, UM_PASTE, 0, 0);
   else if (vkKey == 'S')
      PostMessage(hwnd, WM_COMMAND, IDC_NET_SAVE, 0);
   else if (vkKey == 'U')
      PostMessage(hwnd, WM_COMMAND, IDC_NET_UPLOAD, 0);
}

static VOID
OnLocalNotify(HWND hwnd, const NMHDR *pnm)
{
   WORD vkKey;

   switch (pnm->code) {
   case NM_SETFOCUS:
      s_bLocal = TRUE;
      /* fall through */
   case LVN_ITEMCHANGED:
      ShowButtons(hwnd);
      break;

   case NM_CLICK:
   case NM_RCLICK:
      NetLocalKeepLine();
      break;

   case NM_DBLCLK:
      NetLocalKeepLine();
      NetLocalEnter();
      break;

   case LVN_KEYDOWN:
      vkKey = ((const NMLVKEYDOWN *)pnm)->wVKey;
      if (vkKey == VK_BACK)
         NetLocalUp();
      else if (vkKey == VK_F5)
         NetLocalRefresh();
      else if (vkKey == 'A' && GetKeyState(VK_CONTROL) < 0)
         NetLocalSelectAll();
      else if (vkKey == VK_DELETE || vkKey == VK_F2)
         MessageBeep(MB_OK);        /* that is for File Manager */
      else
         OnCtrlKey(hwnd, vkKey);
      break;
   }
}

static INT_PTR
OnNotify(HWND hwnd, const NMHDR *pnm)
{
   if (pnm->idFrom == IDC_LOCAL_LIST)
      OnLocalNotify(hwnd, pnm);
   if (pnm->idFrom != IDC_NET_LIST)
      return FALSE;
   if (pnm->code == NM_SETFOCUS) {
      s_bLocal = FALSE;
      ShowButtons(hwnd);
   }

   switch (pnm->code) {
   case LVN_DELETEITEM:
      LocalFree((HLOCAL)((const NMLISTVIEW *)pnm)->lParam);
      break;

   case LVN_ITEMCHANGED:
      ShowButtons(hwnd);
      break;

   case NM_CLICK:
   case NM_RCLICK:
      s_bTouched = TRUE;
      if (Selected() < 0)              /* a click beside the lines takes the selection away */
         Select(max(0, ListView_GetNextItem(s_hwndList, -1, LVNI_FOCUSED)));
      break;

   case NM_DBLCLK:
      Choose(hwnd);
      break;

   case LVN_KEYDOWN:
      s_bTouched = TRUE;
      switch (((const NMLVKEYDOWN *)pnm)->wVKey) {
      case VK_BACK:
         GoUp(hwnd);
         break;
      case VK_DELETE:
         Remove();
         break;
      case VK_F2:
         PostMessage(hwnd, WM_COMMAND, IDC_NET_RENAME, 0);
         break;
      case VK_F5:
         Refresh(hwnd);
         break;
      default:
         OnCtrlKey(hwnd, ((const NMLVKEYDOWN *)pnm)->wVKey);
         break;
      }
      break;
   }
   return FALSE;
}

static INT_PTR CALLBACK
NetworkDlgProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
   VOID *pv;

   switch (uMsg) {
   case WM_INITDIALOG:
      OnInit(hwnd);
      SetFocus(s_hwndList);
      return FALSE;

   case WM_NOTIFY:
      return OnNotify(hwnd, (const NMHDR *)lParam);

   case WM_SETCURSOR:
      if (!s_bEntering)
         return FALSE;
      SetCursor(LoadCursor(NULL, IDC_WAIT));
      SetWindowLongPtr(hwnd, DWLP_MSGRESULT, TRUE);
      return TRUE;

   case WM_TIMER:
      if (wParam == ID_FORGETTIMER) {
         KillTimer(hwnd, ID_FORGETTIMER);
         if (!IsWindowVisible(hwnd) && !NetQueueBusy())
            NetWhoForget();
         return TRUE;
      }
      if (wParam == ID_DEVICETIMER) {
         KillTimer(hwnd, ID_DEVICETIMER);
         NetDeviceFind(hwnd, UM_DEVICES, ++s_nDevices);
         return TRUE;
      }
      ShowWaiting(hwnd);
      return TRUE;

   /* Something has been connected, or is gone. */
   case WM_DEVICECHANGE:
      SetTimer(hwnd, ID_DEVICETIMER, DEVICE_MS, NULL);
      return TRUE;

   /* Windows ends. What is half there on a server goes, if there is still time. */
   case WM_ENDSESSION:
      if (wParam) {
         NetQueueStopAll();
         NetProgressWait();
      }
      return TRUE;

   /* After it was hidden, the keyboard may be nowhere. */
   case WM_SHOWWINDOW:
      if (wParam)
         PostMessage(hwnd, UM_SHOWN, 0, 0);
      return FALSE;

   case UM_COMEBACK:
      Show();
      return TRUE;

   case UM_SHOWN:
      if (!IsChild(hwnd, GetFocus()) && GetActiveWindow() == hwnd)
         SendMessage(hwnd, WM_NEXTDLGCTL, (WPARAM)s_hwndList, TRUE);
      return TRUE;

   case WM_CONTEXTMENU:
      if ((HWND)wParam == s_hwndList)
         ShowMenu(hwnd, lParam);
      else if ((HWND)wParam == GetDlgItem(hwnd, IDC_LOCAL_LIST))
         ShowLocalMenu(hwnd, lParam);
      else
         return FALSE;
      return TRUE;

   case UM_PASTE:
      Paste(hwnd);
      return TRUE;

   case UM_FOUND:
      pv = Parcel_Take(hwnd, uMsg, lParam);
      if (wParam == s_nSearch && (pv || !lParam))         /* 0: that was all */
         OnFound(hwnd, (NETCOMPUTER *)pv);
      LocalFree(pv);
      return TRUE;

   case UM_DEVICES:
      pv = Parcel_Take(hwnd, uMsg, lParam);
      if (wParam == s_nDevices && pv)
         OnDevices(hwnd, (NETDEVICES *)pv);
      LocalFree(pv);
      return TRUE;

   case UM_UPNP:
      pv = Parcel_Take(hwnd, uMsg, lParam);
      if (wParam == s_nSearch && pv)
         OnUpnp((const NETUPNP *)pv);
      LocalFree(pv);
      return TRUE;

   case UM_PROPERTIES:
      pv = Parcel_Take(hwnd, uMsg, lParam);
      if (wParam == s_nProperties && (pv || !lParam))
         OnProperties(hwnd, pv);
      LocalFree(pv);
      return TRUE;

   case UM_LISTED:
   case UM_ENTERED:
      pv = Parcel_Take(hwnd, uMsg, lParam);
      if (wParam == s_nJob && pv) {
         if (uMsg == UM_LISTED)
            OnListed(hwnd, (const NETANSWER *)pv);
         else
            OnEntered(hwnd, (const NETANSWER *)pv);
      }
      LocalFree(pv);
      return TRUE;

   case UM_PAGED:
      pv = Parcel_Take(hwnd, uMsg, lParam);
      if (!pv)
         return TRUE;
      if (wParam == s_nJob)
         OnPaged(hwnd, (const NETPAGE *)pv);
      NetWebFree((NETPAGE *)pv);
      return TRUE;

   case WM_COMMAND:
      switch (LOWORD(wParam)) {
      case IDCANCEL:
         CloseIt();
         return TRUE;
      case IDC_NET_JOBS:
         NetJobsShow(&c_owner);
         return TRUE;
      case IDOK:
         if (IsLocal())
            NetLocalEnter();
         else
            Choose(hwnd);
         break;
      case IDC_NET_LOCAL:
         TurnLocal(hwnd, !NetLocalIsOn(), FALSE);
         return TRUE;
      case IDC_NET_VIEW:
         SaveFile(hwnd, VIEW_OPEN);
         break;
      case IDC_NET_VIEWWITH:
         SaveFile(hwnd, VIEW_ASKWITH);
         break;
      case IDC_NET_COPY:
         Copy(hwnd);
         break;
      case IDC_NET_PASTE:
         Paste(hwnd);
         break;
      case IDC_NET_UP:
         if (IsLocal())
            NetLocalUp();
         else
            GoUp(hwnd);
         break;
      case IDC_NET_SAVE:
         SaveFile(hwnd, VIEW_NOT);
         break;
      case IDC_NET_UPLOAD:
         UploadChosen(hwnd);
         break;
      case IDC_NET_DRIVE:
         GiveDrive(hwnd);
         break;
      case IDC_NET_RENAME:
         Rename(hwnd);
         break;
      case IDC_NET_REMOVE:
         Remove();
         break;
      case IDC_NET_PAGE:
         if (ItemAt(Selected()))
            OpenPage(hwnd, ItemAt(Selected()));
         return TRUE;
      case IDC_NET_PROPERTIES:
         ShowProperties(hwnd);
         return TRUE;
      case IDC_NET_REFRESH:
         if (IsLocal())
            NetLocalRefresh();
         else
            Refresh(hwnd);
         break;
      default:
         return FALSE;
      }
      /* The button may be off now, and what was chosen is in the list. */
      SendMessage(hwnd, WM_NEXTDLGCTL, (WPARAM)(IsLocal() ? GetDlgItem(hwnd, IDC_LOCAL_LIST) : s_hwndList), TRUE);
      return TRUE;
   }
   return FALSE;
}

/* ---- For the rest of File Manager ---- */

static BOOL
ShowOpenOne(VOID)
{
   HWND hwnd = FindWindow(NETWORK_CLASS, NULL);
   DWORD_PTR dwResult;
   DWORD dwProcess;

   if (!hwnd)
      return FALSE;
   if (IsIconic(hwnd))
      ShowWindow(hwnd, SW_RESTORE);
   else if (!IsWindowVisible(hwnd)) {
      /* Closed, but something still goes to a server. It has to come by itself: shown from here it would not get the
         keyboard. */
      GetWindowThreadProcessId(hwnd, &dwProcess);
      AllowSetForegroundWindow(dwProcess);
      SendMessageTimeout(hwnd, UM_COMEBACK, 0, 0, SMTO_ABORTIFHUNG, COMEBACK_MS, &dwResult);
   }
   SetForegroundWindow(GetLastActivePopup(hwnd));
   return TRUE;
}

VOID
NetworkOpen(HWND hwnd)
{
   if (!ShowOpenOne() && !Start(NETWORK_SWITCH))
      ShowError(hwnd, GetLastError(), NETWORK_SWITCH);
}

/* Ctrl+J, from wherever the keyboard is in the window: as browsers show their downloads. */
static BOOL
IsKeyForJobs(const MSG *pMsg)
{
   return pMsg->message == WM_KEYDOWN && pMsg->wParam == 'J' && GetKeyState(VK_CONTROL) < 0 &&
      GetKeyState(VK_MENU) >= 0 && IsHere();
}

/* Alt+Enter on a line of the list. */
static BOOL
IsKeyForProperties(const MSG *pMsg)
{
   return pMsg->message == WM_SYSKEYDOWN && pMsg->wParam == VK_RETURN && pMsg->hwnd == s_hwndList;
}

/* Ctrl+2, Ctrl+1 and F6, as in File Manager: two folders, one, and from one to the other. */
static BOOL
IsKeyForTwo(const MSG *pMsg)
{
   HWND hwndLocal = GetDlgItem(s_hwndNetwork, IDC_LOCAL_LIST);
   BOOL bCtrl = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0;

   if (pMsg->message != WM_KEYDOWN || !IsHere())
      return FALSE;
   if (pMsg->wParam == VK_F6 && !NetLocalIsOn()) {
      /* There is only this one. */
      if (GetFocus() == s_hwndList)
         MessageBeep(MB_OK);
      SendMessage(s_hwndNetwork, WM_NEXTDLGCTL, (WPARAM)s_hwndList, TRUE);
   }
   else if (pMsg->wParam == VK_F6)
      SendMessage(s_hwndNetwork, WM_NEXTDLGCTL, (WPARAM)(GetFocus() == hwndLocal ? s_hwndList : hwndLocal), TRUE);
   else if (bCtrl && pMsg->wParam == '2')
      TurnLocal(s_hwndNetwork, !NetLocalIsOn(), TRUE);
   else if (bCtrl && pMsg->wParam == '1')
      TurnLocal(s_hwndNetwork, FALSE, TRUE);
   else
      return FALSE;
   return TRUE;
}

VOID
NetworkRun(VOID)
{
   INITCOMMONCONTROLSEX icc;
   WNDCLASS wc;
   MSG msg;

   if (ShowOpenOne())
      return;

   /* The properties of Windows want it. */
   OleInitialize(NULL);
   icc.dwSize = sizeof(icc);
   icc.dwICC = ICC_LISTVIEW_CLASSES;
   InitCommonControlsEx(&icc);

   /* A dialog like any other, but one that can be found. */
   if (!GetClassInfo(NULL, WC_DIALOG, &wc))
      return;
   wc.style &= ~CS_GLOBALCLASS;
   wc.hInstance = hAppInstance;
   wc.lpszClassName = NETWORK_CLASS;
   if (!RegisterClass(&wc) || !CreateDialog(hAppInstance, L"NETWORKDLG", NULL, NetworkDlgProc))
      return;
   while (GetMessage(&msg, NULL, 0, 0) > 0) {
      /* Not every keyboard and every Windows makes a WM_CONTEXTMENU of the Applications key. */
      if (msg.message == WM_KEYUP && msg.wParam == VK_APPS &&
         (msg.hwnd == s_hwndList || msg.hwnd == GetDlgItem(s_hwndNetwork, IDC_LOCAL_LIST))) {
         SendMessage(s_hwndNetwork, WM_CONTEXTMENU, (WPARAM)msg.hwnd, -1);
         continue;
      }
      if (IsKeyForJobs(&msg)) {
         NetJobsShow(&c_owner);
         continue;
      }
      if (IsKeyForProperties(&msg)) {
         ShowProperties(s_hwndNetwork);
         continue;
      }
      if (IsKeyForTwo(&msg) || IsDialogMessage(s_hwndNetwork, &msg) || NetJobsKey(&msg))
         continue;
      TranslateMessage(&msg);
      DispatchMessage(&msg);
   }
   NetJobsEnd();
   DestroyWindow(s_hwndNetwork);
   NetProgressWait();
   OleUninitialize();
}
