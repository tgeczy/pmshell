/********************************************************************

   wfa11y.c

   What a screen reader needs from File Manager: see wfa11y.h.

   An object of ours answers every question. The system asks it for a
   property of a window or of one line in it, and it looks the answer up
   in the same data the painting code uses. Each window has one of its
   own: when a window is forgotten, the system cuts off the object it
   had, and with one for all of them every window was silent from then on.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#define COBJMACROS

#include "winfile.h"
#include "treectl.h"
#include "wfa11y.h"
#include "wflabels.h"
#include "wfcolumns.h"
#include "wfmark.h"

#include <initguid.h>
#include <oleacc.h>

/* Newer than some toolchains' headers. */
#ifndef EVENT_OBJECT_LIVEREGIONCHANGED
#define EVENT_OBJECT_LIVEREGIONCHANGED 0x8019
#endif

#define NAME_CCH     (MAXPATHLEN + 256)
#define PART_CCH     128

typedef enum { DESCRIBED_NOT, DESCRIBED_TREE, DESCRIBED_FILES, DESCRIBED_DRIVES } DESCRIBED;

static IAccPropServices *s_pServices;
static BOOL s_bPlaces = TRUE;

static const WCHAR s_szTellPlaces[] = L"TellPlaces";

/* ---- Words ---- */

static VOID
Append(LPWSTR pszText, LPCWSTR pszMore)
{
   INT cch = lstrlen(pszText);

   lstrcpyn(pszText + cch, pszMore, NAME_CCH - cch);
}

/* Parts are set apart by a comma: a pause, where a dash or bracket is read out. */
static VOID
AppendPart(LPWSTR pszText, LPCWSTR pszPart)
{
   if (!pszPart[0])
      return;

   if (pszText[0])
      Append(pszText, L", ");

   Append(pszText, pszPart);
}

static VOID
AppendWord(LPWSTR pszText, UINT ids)
{
   WCHAR szWord[PART_CCH];

   if (LoadString(hAppInstance, ids, szWord, COUNTOF(szWord)))
      AppendPart(pszText, szWord);
}

/*
 * "3 of 20" at the end. Screen readers count by themselves only in the
 * lists they know, and this window has a class of its own.
 */
static VOID
AppendPlace(LPWSTR pszText, INT iPlace, INT cPlaces)
{
   WCHAR szFormat[PART_CCH];
   WCHAR szPlace[PART_CCH + 32];

   if (s_bPlaces && LoadString(hAppInstance, IDS_A11Y_PLACE, szFormat, COUNTOF(szFormat))) {
      wsprintf(szPlace, szFormat, iPlace, cPlaces);
      AppendPart(pszText, szPlace);
   }
}

/* ---- A line of a list of files ---- */

static UINT
KindOfFile(DWORD dwAttrs)
{
   if (dwAttrs & (ATTR_JUNCTION | ATTR_SYMBOLIC))
      return (dwAttrs & ATTR_DIR) ? IDS_A11Y_FOLDERLINK : IDS_A11Y_LINK;

   return (dwAttrs & ATTR_DIR) ? IDS_A11Y_FOLDER : 0;
}

/* What one column has for a file. Nothing for the size of a folder, or a file without attributes. */
static VOID
AppendColumn(LPWSTR pszName, LPXDTA lpxdta, DWORD dwColumn)
{
   static const struct { DWORD dwAttr; UINT ids; } aAttributes[] = {
      { ATTR_READONLY,   IDS_A11Y_READONLY },
      { ATTR_HIDDEN,     IDS_A11Y_HIDDEN },
      { ATTR_SYSTEM,     IDS_A11Y_SYSTEM },
      { ATTR_ARCHIVE,    IDS_A11Y_ARCHIVE },
      { ATTR_COMPRESSED, IDS_A11Y_COMPRESSED },
      { ATTR_ENCRYPTED,  IDS_A11Y_ENCRYPTED },
      { ATTR_HARDLINK,   IDS_A11Y_HARDLINK },
   };
   WCHAR szPart[MAXFILENAMELEN];
   WCHAR szFormat[PART_CCH];
   WCHAR szSizeText[MAXFILENAMELEN + PART_CCH];
   UINT i;

   if (lpxdta->byBitmap == BM_IND_DIRUP)
      return;

   switch (dwColumn) {
   case VIEW_DOSNAMES:
      AppendPart(pszName, MemGetAlternateFileName(lpxdta));
      break;

   case VIEW_SIZE:
      if (lpxdta->dwAttrs & (ATTR_DIR | ATTR_SYMBOLIC))
         break;
      PutSize(&lpxdta->qFileSize, szPart);
      if (LoadString(hAppInstance, IDS_A11Y_BYTES, szFormat, COUNTOF(szFormat))) {
         wsprintf(szSizeText, szFormat, szPart);
         AppendPart(pszName, szSizeText);
      }
      break;

   case VIEW_DATE:
      PutDate(&lpxdta->ftLastWriteTime, szPart);
      AppendPart(pszName, szPart);
      break;

   case VIEW_TIME:
      PutTime(&lpxdta->ftLastWriteTime, szPart);
      AppendPart(pszName, szPart);
      break;

   case VIEW_FLAGS:
      for (i = 0; i < COUNTOF(aAttributes); i++) {
         if (lpxdta->dwAttrs & aAttributes[i].dwAttr)
            AppendWord(pszName, aAttributes[i].ids);
      }
      break;
   }
}

/* The name, and in the case of a folder that it is one. */
static VOID
AppendFile(LPWSTR pszName, LPXDTA lpxdta)
{
   if (lpxdta->byBitmap == BM_IND_DIRUP) {
      AppendWord(pszName, IDS_A11Y_UP);
      return;
   }

   AppendPart(pszName, MemGetFileName(lpxdta));
   if (KindOfFile(lpxdta->dwAttrs))
      AppendWord(pszName, KindOfFile(lpxdta->dwAttrs));
}

/* "Size, 20,480 bytes": the column that Left or Right went to. */
static VOID
AppendCell(LPWSTR pszName, LPXDTA lpxdta, DWORD dwColumn)
{
   WCHAR szWord[PART_CCH];
   INT cch;

   ColumnsWord(dwColumn, szWord, COUNTOF(szWord));
   AppendPart(pszName, szWord);

   cch = lstrlen(pszName);
   if (dwColumn == COLUMN_NAME)
      AppendFile(pszName, lpxdta);
   else
      AppendColumn(pszName, lpxdta, dwColumn);

   /* A folder has no size, but it is not nothing. */
   if (pszName[cch] == CHAR_NULL)
      AppendWord(pszName, dwColumn == VIEW_SIZE && KindOfFile(lpxdta->dwAttrs) && lpxdta->byBitmap != BM_IND_DIRUP ?
         KindOfFile(lpxdta->dwAttrs) : IDS_A11Y_NOTHING);
}

/* "Size, column 2 of 5". */
static VOID
AppendColumnPlace(LPWSTR pszName, DWORD dwColumn, DWORD dwView)
{
   DWORD adwColumns[COLUMNS_MAX];
   INT cColumns = ColumnsShown(dwView, adwColumns);
   WCHAR szFormat[PART_CCH];
   WCHAR szWord[PART_CCH];
   WCHAR szPlace[2 * PART_CCH + 32];
   INT i;

   for (i = 0; i < cColumns - 1 && adwColumns[i] != dwColumn; i++)
      ;
   ColumnsWord(dwColumn, szWord, COUNTOF(szWord));
   if (LoadString(hAppInstance, IDS_A11Y_COLUMNPLACE, szFormat, COUNTOF(szFormat))) {
      wsprintf(szPlace, szFormat, szWord, i + 1, cColumns);
      AppendPart(pszName, szPlace);
   }
}

/*
 * The line as the keyboard goes through its columns. FALSE if it is to be
 * told whole: that is so for all lines until Right Arrow is pressed.
 */
static BOOL
NameByColumn(HWND hwndLB, INT iItem, LPXDTA lpxdta, DWORD dwView, LPWSTR pszName, BOOL *pbPlace)
{
   DWORD dwColumn;
   COLUMNTELL tell = ColumnsTell(hwndLB, iItem, &dwColumn);

   *pbPlace = tell == TELL_LINE || tell == TELL_DOWN;
   switch (tell) {
   case TELL_LINE:
      return FALSE;

   case TELL_DOWN:
      AppendColumn(pszName, lpxdta, dwColumn);
      AppendFile(pszName, lpxdta);
      return TRUE;

   case TELL_CELL:
   case TELL_EDGE:
      AppendCell(pszName, lpxdta, dwColumn);
      if (tell == TELL_EDGE)
         AppendWord(pszName, dwColumn == COLUMN_NAME ? IDS_A11Y_FIRSTCOLUMN : IDS_A11Y_LASTCOLUMN);
      return TRUE;

   case TELL_BEGIN:
      AppendWord(pszName, IDS_A11Y_ARRANGING);
      /* fall through */
   case TELL_PLACE:
      AppendColumnPlace(pszName, dwColumn, dwView);
      return TRUE;

   case TELL_NAMEFIRST:
      ColumnsWord(dwColumn, pszName, PART_CCH);
      AppendWord(pszName, IDS_A11Y_NAMEFIRST);
      return TRUE;

   case TELL_DONE:
      AppendWord(pszName, IDS_A11Y_ARRANGED);
      AppendCell(pszName, lpxdta, dwColumn);
      return TRUE;
   }
   return FALSE;
}

static BOOL
NameOfFileLine(HWND hwndLB, INT iItem, LPWSTR pszName, BOOL *pbPlace)
{
   HWND hwndDir = GetParent(hwndLB);
   HWND hwndListParms = (HWND)GetWindowLongPtr(hwndDir, GWL_LISTPARMS);
   INT iError = (INT)GetWindowLongPtr(hwndDir, GWL_IERROR);
   LPXDTA lpxdta = NULL;
   DWORD adwColumns[COLUMNS_MAX];
   DWORD dwView;
   UINT aids[2];
   INT cColumns, i;

   *pbPlace = TRUE;

   if (SendMessage(hwndLB, LB_GETTEXT, iItem, (LPARAM)&lpxdta) == LB_ERR)
      return FALSE;

   /* One line stands for "no files" and for errors; the painting writes the message there. */
   if (iError) {
      WCHAR szFormat[NAME_CCH / 2];

      if (!LoadString(hAppInstance, iError, szFormat, COUNTOF(szFormat)))
         return FALSE;

      wsprintf(pszName, szFormat, (WCHAR)SendMessage(hwndDir, FS_GETDRIVE, 0, 0L));
      return TRUE;
   }

   /* The folder is slow, and still being read. */
   if (!lpxdta)
      return LoadString(hAppInstance, IDS_READING, pszName, NAME_CCH / 2) != 0;

   dwView = (DWORD)GetWindowLongPtr(hwndListParms, GWL_VIEW);
   if (NameByColumn(hwndLB, iItem, lpxdta, dwView, pszName, pbPlace))
      return TRUE;

   MarkWords(hwndLB, iItem, aids);
   for (i = 0; i < 2; i++) {
      if (aids[i])
         AppendWord(pszName, aids[i]);
   }

   AppendFile(pszName, lpxdta);
   cColumns = ColumnsShown(dwView, adwColumns);
   for (i = 1; i < cColumns; i++)
      AppendColumn(pszName, lpxdta, adwColumns[i]);
   return TRUE;
}

/* ---- A line of the tree ---- */

static PDNODE
NodeOfTreeLine(HWND hwndLB, INT iItem)
{
   PDNODE pNode = NULL;

   if (SendMessage(hwndLB, LB_GETTEXT, iItem, (LPARAM)&pNode) == LB_ERR)
      return NULL;

   return pNode;
}

/*
 * Where a folder stands among those in the same folder. The lines go
 * down into each folder before the next one, so the others are up and
 * down from here, until a line that is less deep.
 */
static VOID
AppendTreePlace(HWND hwndLB, INT iItem, PDNODE pNode, LPWSTR pszName)
{
   INT iPlace = 1, cPlaces = 1, i;
   PDNODE pOther;

   if (!pNode->nLevels)
      return;

   for (i = iItem - 1; i >= 0 && (pOther = NodeOfTreeLine(hwndLB, i)) != NULL && pOther->nLevels >= pNode->nLevels; i--)
      iPlace += pOther->nLevels == pNode->nLevels;

   cPlaces = iPlace;
   for (i = iItem + 1; (pOther = NodeOfTreeLine(hwndLB, i)) != NULL && pOther->nLevels >= pNode->nLevels; i++)
      cPlaces += pOther->nLevels == pNode->nLevels;

   AppendPlace(pszName, iPlace, cPlaces);
}

static BOOL
NameOfTreeLine(HWND hwndLB, INT iItem, LPWSTR pszName)
{
   PDNODE pNode = NodeOfTreeLine(hwndLB, iItem);

   if (!pNode)
      return FALSE;

   Append(pszName, pNode->szName);
   if (pNode->dwAttribs & (ATTR_JUNCTION | ATTR_SYMBOLIC))
      AppendWord(pszName, IDS_A11Y_LINK);

   AppendTreePlace(hwndLB, iItem, pNode, pszName);
   return TRUE;
}

/*
 * Does this closed folder hold others? The tree itself only knows after
 * a scan of every folder in it, which is slow and switched off. So one
 * folder is looked into, the one the keyboard is on, when it is asked
 * about. Never for long, and not on a drive that may be slow to wake.
 */
#define LOOK_MS       30
#define REMEMBER_MS   1000
#define ID_FILESTIMER 0x4157
#define FILES_WAIT_MS 330

static BOOL
HoldsFolders(HWND hwndLB, PDNODE pNode)
{
   static PDNODE s_pNode;
   static DWORD s_dwAsked;
   static BOOL s_bHolds;

   DWORD dwShown = (DWORD)GetWindowLongPtr(GetParent(GetParent(hwndLB)), GWL_ATTRIBS);
   DWORD dwStart = GetTickCount();
   WCHAR szPath[2 * MAXPATHLEN];
   WIN32_FIND_DATA fd;
   HANDLE hFind;

   /* The same line is asked about several times over as it is read out. */
   if (pNode == s_pNode && dwStart - s_dwAsked < REMEMBER_MS)
      return s_bHolds;

   s_pNode = pNode;
   s_dwAsked = dwStart;
   s_bHolds = FALSE;

   GetTreePath(pNode, szPath);
   if (szPath[1] != CHAR_COLON ||
      aDriveInfo[DRIVEID(szPath)].uType != DRIVE_FIXED)
      return FALSE;

   AddBackslash(szPath);
   lstrcat(szPath, L"*");
   hFind = FindFirstFile(szPath, &fd);
   if (hFind == INVALID_HANDLE_VALUE)
      return FALSE;

   do {
      if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || ISDOTDIR(fd.cFileName))
         continue;

      /* Only what the tree would show counts. */
      if (fd.dwFileAttributes & ATTR_HS & ~dwShown)
         continue;
      if ((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
         fd.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT && !(dwShown & ATTR_JUNCTION))
         continue;

      s_bHolds = TRUE;
   } while (!s_bHolds && GetTickCount() - dwStart < LOOK_MS && FindNextFile(hFind, &fd));

   FindClose(hFind);
   return s_bHolds;
}

/*
 * The state of a line of the tree is given whole: what the list box
 * would say, and whether the folder is open.
 */
static DWORD
StateOfTreeLine(HWND hwndLB, INT iItem)
{
   DWORD dwState = STATE_SYSTEM_SELECTABLE | STATE_SYSTEM_FOCUSABLE;
   PDNODE pNode = NodeOfTreeLine(hwndLB, iItem);
   RECT rcItem, rcList, rcShown;

   if (SendMessage(hwndLB, LB_GETCURSEL, 0, 0L) == iItem) {
      dwState |= STATE_SYSTEM_SELECTED;
      if (GetFocus() == hwndLB)
         dwState |= STATE_SYSTEM_FOCUSED;
   }

   GetClientRect(hwndLB, &rcList);
   if (SendMessage(hwndLB, LB_GETITEMRECT, iItem, (LPARAM)&rcItem) == LB_ERR ||
      !IntersectRect(&rcShown, &rcItem, &rcList))
      dwState |= STATE_SYSTEM_OFFSCREEN | STATE_SYSTEM_INVISIBLE;

   if (pNode) {
      if (pNode->wFlags & TF_EXPANDED)
         dwState |= STATE_SYSTEM_EXPANDED;
      else if ((pNode->wFlags & TF_HASCHILDREN) ||
         ((dwState & STATE_SYSTEM_SELECTED) && HoldsFolders(hwndLB, pNode)))
         dwState |= STATE_SYSTEM_COLLAPSED;
   }

   return dwState;
}

/* A file that is not chosen, when its name says so already: as if it could not be, or it would be read twice. */
static DWORD
StateOfFileLine(HWND hwndLB, INT iItem)
{
   DWORD dwState = STATE_SYSTEM_FOCUSABLE;
   RECT rcItem, rcList, rcShown;

   if (SendMessage(hwndLB, LB_GETCARETINDEX, 0, 0L) == iItem && GetFocus() == hwndLB)
      dwState |= STATE_SYSTEM_FOCUSED;

   GetClientRect(hwndLB, &rcList);
   if (SendMessage(hwndLB, LB_GETITEMRECT, iItem, (LPARAM)&rcItem) == LB_ERR ||
      !IntersectRect(&rcShown, &rcItem, &rcList))
      dwState |= STATE_SYSTEM_OFFSCREEN | STATE_SYSTEM_INVISIBLE;
   return dwState;
}

/* ---- The drive bar ---- */

static UINT
KindOfDrive(DRIVE drive)
{
   switch (aDriveInfo[drive].uType) {
   case DRIVE_REMOVABLE:
      return IDS_A11Y_REMOVABLE;
   case DRIVE_REMOTE:
      return IDS_A11Y_NETWORK;
   case DRIVE_CDROM:
      return IDS_A11Y_CDROM;
   case DRIVE_RAMDISK:
      return IDS_A11Y_RAMDISK;
   }

   return 0;
}

/* The window is one control to the system, so it bears the name of the drive the keyboard is on. */
static BOOL
NameOfDriveBar(HWND hwndDrives, LPWSTR pszName)
{
   INT iFocus = (INT)GetWindowLongPtr(hwndDrives, GWL_CURDRIVEFOCUS);
   DRIVE drive;
   UINT ids;

   if (iFocus < 0 || iFocus >= cDrives)
      return FALSE;

   drive = rgiDrive[iFocus];

   if (drive >= OFFSET_UNC) {
      Append(pszName, aDriveInfo[drive].szRoot);
   } else {
      WCHAR szFormat[PART_CCH];
      WCHAR szLabel[MAXPATHLEN];
      BOOL bKnown = LabelsGet(drive, szLabel, COUNTOF(szLabel));

      if (!LoadString(hAppInstance, bKnown && !szLabel[0] ? IDS_A11Y_UNLABELED : IDS_A11Y_DRIVE,
         szFormat, COUNTOF(szFormat)))
         return FALSE;
      wsprintf(pszName, szFormat, (WCHAR)DRIVESET_UC(drive));
      AppendPart(pszName, szLabel);
   }

   ids = KindOfDrive(drive);
   if (ids)
      AppendWord(pszName, ids);

   if (iFocus == (INT)GetWindowLongPtr(hwndDrives, GWL_CURDRIVEIND))
      AppendWord(pszName, IDS_A11Y_CURRENT);

   AppendPlace(pszName, iFocus + 1, cDrives);
   return TRUE;
}

/* ---- The one who answers ---- */

static DESCRIBED
WhatIs(HWND hwnd)
{
   if (hwnd == hwndDriveBar)
      return DESCRIBED_DRIVES;

   switch (GetDlgCtrlID(hwnd)) {
   case IDCW_TREELISTBOX:
      return DESCRIBED_TREE;
   case IDCW_LISTBOX:
      return DESCRIBED_FILES;
   }

   return DESCRIBED_NOT;
}

static BOOL
NameOf(HWND hwnd, DWORD idChild, LPWSTR pszName)
{
   BOOL bPlace;

   pszName[0] = CHAR_NULL;

   switch (WhatIs(hwnd)) {
   case DESCRIBED_TREE:
      if (idChild != CHILDID_SELF)
         return NameOfTreeLine(hwnd, (INT)idChild - 1, pszName);
      AppendWord(pszName, IDS_A11Y_TREE);
      return TRUE;

   case DESCRIBED_FILES:
      if (idChild != CHILDID_SELF) {
         if (!NameOfFileLine(hwnd, (INT)idChild - 1, pszName, &bPlace))
            return FALSE;
         if (bPlace)
            AppendPlace(pszName, (INT)idChild, (INT)SendMessage(hwnd, LB_GETCOUNT, 0, 0L));
         return TRUE;
      }
      AppendWord(pszName, GetParent(hwnd) == hwndSearch ? IDS_A11Y_RESULTS : IDS_A11Y_FILES);
      return TRUE;

   case DESCRIBED_DRIVES:
      return idChild == CHILDID_SELF && NameOfDriveBar(hwnd, pszName);

   default:
      return FALSE;
   }
}

static BOOL
RoleOf(HWND hwnd, DWORD idChild, LONG *plRole)
{
   switch (WhatIs(hwnd)) {
   case DESCRIBED_TREE:
      *plRole = (idChild == CHILDID_SELF) ? ROLE_SYSTEM_OUTLINE : ROLE_SYSTEM_OUTLINEITEM;
      return TRUE;

   case DESCRIBED_DRIVES:
      *plRole = ROLE_SYSTEM_PUSHBUTTON;
      return idChild == CHILDID_SELF;

   default:
      return FALSE;
   }
}

/* The value of a line in a tree is how deep it lies, the root being 0. */
static BOOL
LevelOf(HWND hwnd, DWORD idChild, LPWSTR pszLevel)
{
   PDNODE pNode;

   if (idChild == CHILDID_SELF || WhatIs(hwnd) != DESCRIBED_TREE)
      return FALSE;

   pNode = NodeOfTreeLine(hwnd, (INT)idChild - 1);
   if (!pNode)
      return FALSE;

   wsprintf(pszLevel, L"%d", pNode->nLevels);
   return TRUE;
}

static BOOL
SetString(VARIANT *pvarValue, LPCWSTR pszText)
{
   pvarValue->bstrVal = SysAllocString(pszText);
   if (!pvarValue->bstrVal)
      return FALSE;

   pvarValue->vt = VT_BSTR;
   return TRUE;
}

static HRESULT STDMETHODCALLTYPE
Server_GetPropValue(IAccPropServer *pThis, const BYTE *pIDString, DWORD dwIDStringLen,
   MSAAPROPID idProp, VARIANT *pvarValue, BOOL *pfHasProp)
{
   WCHAR szText[NAME_CCH];
   HWND hwnd;
   DWORD idObject, idChild;
   LONG lRole;

   (void)pThis;
   pvarValue->vt = VT_EMPTY;
   *pfHasProp = FALSE;

   if (FAILED(IAccPropServices_DecomposeHwndIdentityString(s_pServices,
      pIDString, dwIDStringLen, &hwnd, &idObject, &idChild)) || idObject != (DWORD)OBJID_CLIENT)
      return S_OK;

   if (IsEqualGUID(&idProp, &PROPID_ACC_NAME)) {

      *pfHasProp = NameOf(hwnd, idChild, szText) && SetString(pvarValue, szText);

   } else if (IsEqualGUID(&idProp, &PROPID_ACC_VALUE)) {

      *pfHasProp = LevelOf(hwnd, idChild, szText) && SetString(pvarValue, szText);

   } else if (IsEqualGUID(&idProp, &PROPID_ACC_ROLE)) {

      if (RoleOf(hwnd, idChild, &lRole)) {
         pvarValue->vt = VT_I4;
         pvarValue->lVal = lRole;
         *pfHasProp = TRUE;
      }

   } else if (IsEqualGUID(&idProp, &PROPID_ACC_STATE)) {

      if (idChild != CHILDID_SELF && WhatIs(hwnd) == DESCRIBED_TREE) {
         pvarValue->vt = VT_I4;
         pvarValue->lVal = (LONG)StateOfTreeLine(hwnd, (INT)idChild - 1);
         *pfHasProp = TRUE;
      } else if (idChild != CHILDID_SELF && WhatIs(hwnd) == DESCRIBED_FILES && MarkTellsState(hwnd, (INT)idChild - 1)) {
         pvarValue->vt = VT_I4;
         pvarValue->lVal = (LONG)StateOfFileLine(hwnd, (INT)idChild - 1);
         *pfHasProp = TRUE;
      }
   }

   return S_OK;
}

static HRESULT STDMETHODCALLTYPE
Server_QueryInterface(IAccPropServer *pThis, REFIID riid, void **ppv)
{
   if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IAccPropServer)) {
      IAccPropServer_AddRef(pThis);
      *ppv = pThis;
      return S_OK;
   }

   *ppv = NULL;
   return E_NOINTERFACE;
}

typedef struct _SERVER {
   IAccPropServer iface;      /* first: this is what the system has */
   LONG cRefs;
} SERVER;

static ULONG STDMETHODCALLTYPE
Server_AddRef(IAccPropServer *pThis)
{
   return (ULONG)InterlockedIncrement(&((SERVER *)pThis)->cRefs);
}

static ULONG STDMETHODCALLTYPE
Server_Release(IAccPropServer *pThis)
{
   LONG cRefs = InterlockedDecrement(&((SERVER *)pThis)->cRefs);

   if (cRefs == 0)
      LocalFree(pThis);
   return (ULONG)cRefs;
}

static IAccPropServerVtbl s_ServerVtbl = {
   Server_QueryInterface,
   Server_AddRef,
   Server_Release,
   Server_GetPropValue
};

static IAccPropServer *
CreateServer(VOID)
{
   SERVER *pServer = (SERVER *)LocalAlloc(LPTR, sizeof(*pServer));

   if (!pServer)
      return NULL;

   pServer->iface.lpVtbl = &s_ServerVtbl;
   pServer->cRefs = 1;
   return &pServer->iface;
}

/* ---- For the rest of File Manager ---- */

/* What is asked of each kind of window; the name comes first. */
static const MSAAPROPID *
PropertiesOf(DESCRIBED what, INT *pcProps)
{
   static MSAAPROPID s_aidProps[4];

   s_aidProps[0] = PROPID_ACC_NAME;
   s_aidProps[1] = PROPID_ACC_ROLE;
   s_aidProps[2] = PROPID_ACC_STATE;
   s_aidProps[3] = PROPID_ACC_VALUE;

   *pcProps = (what == DESCRIBED_TREE) ? 4 : (what == DESCRIBED_DRIVES) ? 2 : 3;
   return s_aidProps;
}

static VOID
Describe(HWND hwnd, DESCRIBED what, AnnoScope scope)
{
   const MSAAPROPID *paidProps;
   IAccPropServer *pServer;
   INT cProps;

   if (!s_pServices &&
      FAILED(CoCreateInstance(&CLSID_AccPropServices, NULL, CLSCTX_INPROC_SERVER,
         &IID_IAccPropServices, (void **)&s_pServices))) {
      s_pServices = NULL;
      return;
   }

   pServer = CreateServer();
   if (!pServer)
      return;

   paidProps = PropertiesOf(what, &cProps);
   IAccPropServices_SetHwndPropServer(s_pServices, hwnd, (DWORD)OBJID_CLIENT, CHILDID_SELF,
      paidProps, cProps, pServer, scope);
   IAccPropServer_Release(pServer);
}

VOID
A11yReadSettings(VOID)
{
   s_bPlaces = GetPrivateProfileInt(szSettings, s_szTellPlaces, TRUE, szTheINIFile);
}

BOOL
A11yTellsPlaces(VOID)
{
   return s_bPlaces;
}

VOID
A11yTellPlaces(BOOL bTell)
{
   s_bPlaces = bTell;
   WritePrivateProfileString(szSettings, s_szTellPlaces, bTell ? L"1" : L"0", szTheINIFile);
}

BOOL
A11yRegisterListClass(HINSTANCE hInstance, LPCWSTR pszClass)
{
   WNDCLASSEX wc;

   wc.cbSize = sizeof(wc);
   if (!GetClassInfoEx(NULL, WC_LISTBOX, &wc))
      return FALSE;

   wc.style &= ~CS_GLOBALCLASS;
   wc.hInstance = hInstance;
   wc.lpszClassName = pszClass;
   return RegisterClassEx(&wc) != 0;
}

VOID
A11yDescribeList(HWND hwndLB)
{
   Describe(hwndLB, WhatIs(hwndLB), ANNO_CONTAINER);
}

VOID
A11yDescribeDriveBar(HWND hwndDrives)
{
   Describe(hwndDrives, DESCRIBED_DRIVES, ANNO_THIS);
}

VOID
A11yForget(HWND hwnd)
{
   const MSAAPROPID *paidProps;
   INT cProps;

   if (!s_pServices)
      return;

   paidProps = PropertiesOf(WhatIs(hwnd), &cProps);
   IAccPropServices_ClearHwndProps(s_pServices, hwnd, (DWORD)OBJID_CLIENT, CHILDID_SELF,
      paidProps, cProps);
}

VOID
A11yTreeItemChanged(HWND hwndLB, INT iItem)
{
   NotifyWinEvent(EVENT_OBJECT_STATECHANGE, hwndLB, OBJID_CLIENT, iItem + 1);
}

VOID
A11ySelectQuietly(HWND hwndLB, INT iItem)
{
   if (iItem <= 0xFFFF)
      SendMessage(hwndLB, LB_SELITEMRANGE, TRUE, MAKELPARAM(iItem, iItem));
   else
      SendMessage(hwndLB, LB_SETSEL, TRUE, iItem);
}

VOID
A11yChooseLine(HWND hwndLB, BOOL bComing)
{
   INT iItem = (INT)SendMessage(hwndLB, LB_GETCARETINDEX, 0, 0L);

   if (!bComing && GetFocus() != hwndLB)
      return;

   /* The mouse chooses by itself, and with Ctrl it would add to ours. */
   if (GetKeyState(VK_LBUTTON) < 0 || GetKeyState(VK_RBUTTON) < 0)
      return;

   if (iItem < 0 || SendMessage(hwndLB, LB_GETSELCOUNT, 0, 0L) != 0)
      return;
   A11ySelectQuietly(hwndLB, iItem);
}

static VOID
GoIntoList(HWND hwndDir)
{
   HWND hwndLB = GetDlgItem(hwndDir, IDCW_LISTBOX);

   KillTimer(hwndDir, ID_FILESTIMER);
   if (GetFocus() != hwndDir)
      return;
   A11yChooseLine(hwndLB, TRUE);
   SetFocus(hwndLB);
}

static VOID CALLBACK
FilesTimerProc(HWND hwndDir, UINT uMsg, UINT_PTR idTimer, DWORD dwTime)
{
   (void)uMsg, (void)idTimer, (void)dwTime;
   GoIntoList(hwndDir);
}

BOOL
A11yWaitForFiles(HWND hwndDir)
{
   if (GetWindowLongPtr(hwndDir, GWL_HDTA) || GetWindowLongPtr(hwndDir, GWL_IERROR))
      return FALSE;
   return SetTimer(hwndDir, ID_FILESTIMER, FILES_WAIT_MS, FilesTimerProc) != 0;
}

VOID
A11yFilesCame(HWND hwndDir)
{
   GoIntoList(hwndDir);
}

VOID
A11yLineChanged(HWND hwndLB, INT iItem)
{
   NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, hwndLB, OBJID_CLIENT, iItem + 1);
}

VOID
A11yDriveChanged(HWND hwndDrives)
{
   NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, hwndDrives, OBJID_CLIENT, CHILDID_SELF);
}

VOID
A11yTell(HWND hwndText)
{
   NotifyWinEvent(EVENT_OBJECT_LIVEREGIONCHANGED, hwndText, OBJID_CLIENT, CHILDID_SELF);
}
