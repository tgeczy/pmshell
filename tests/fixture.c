/*
 * FIXTURE.C
 *   What the tests stand on: a Start Menu of their own, PMShell on a
 *   desktop nobody sees, a keyboard, and stand-ins for the outside.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "fixture.h"
#include "a11y.h"
#include "desks.h"
#include "desktop.h"
#include "help.h"
#include "install.h"
#include "logon.h"
#include "place.h"
#include "app.h"
#include "actions.h"
#include "clock.h"
#include "backdrop.h"
#include "group.h"
#include "grouporder.h"
#include "search.h"
#include "setfind.h"
#include "settings.h"
#include "startmenu.h"
#include "shortcutkeys.h"
#include "sysint.h"
#include "appwindows.h"
#include "toastxml.h"
#include "wifi.h"
#include "util.h"
#include "winx.h"
#include "workspace.h"
#include "workspaces.h"
#include "volume.h"

#include <oleacc.h>

#define TEXT_BUFFERS        8
#define TEXT_BUFFER_CCH     1024
#define PUMP_LIMIT          100000
#define DIALOG_POLL_MS      20

OUTSIDE g_outside;

static WCHAR       s_szRoot[MAX_PATH];      /* the folder of this run */
static HDESK       s_hDesktop;
static const char *s_pszWhyNot = "";
static BOOL        s_fAppStarted;

static void (*s_pfnInDialog)(HWND hwndDlg);  /* what to do in the next dialog */
static BOOL s_fDialogCameUp;

/* ---- Small helpers ---- */

/* A buffer for a returned string; good until eight more strings are asked for. */
static WCHAR *NextBuffer(void)
{
    static WCHAR s_szBuffers[TEXT_BUFFERS][TEXT_BUFFER_CCH];
    static UINT  s_iNext;
    WCHAR *psz = s_szBuffers[s_iNext];

    s_iNext = (s_iNext + 1) % TEXT_BUFFERS;
    psz[0] = L'\0';
    return psz;
}

const WCHAR *Fixture_Path(const WCHAR *pszRelative)
{
    WCHAR *pszPath = NextBuffer();

    Path_Join(pszPath, MAX_PATH, s_szRoot, pszRelative);
    return pszPath;
}

BOOL Fixture_Exists(const WCHAR *pszRelative)
{
    return GetFileAttributesW(Fixture_Path(pszRelative)) != INVALID_FILE_ATTRIBUTES;
}

BOOL Fixture_MakeFile(const WCHAR *pszRelative)
{
    HANDLE hFile = CreateFileW(Fixture_Path(pszRelative), GENERIC_WRITE, 0, NULL,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

    if (hFile == INVALID_HANDLE_VALUE)
        return FALSE;

    CloseHandle(hFile);
    return TRUE;
}

static void MakeFolder(const WCHAR *pszRelative)
{
    SHCreateDirectoryExW(NULL, Fixture_Path(pszRelative), NULL);
}

/* Removes a folder and all that is in it. */
static void RemoveTree(const WCHAR *pszDir)
{
    WCHAR szPattern[MAX_PATH];
    WCHAR szPath[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;

    Path_Join(szPattern, ARRAYSIZE(szPattern), pszDir, L"*");
    hFind = FindFirstFileW(szPattern, &fd);

    if (hFind != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (lstrcmpW(fd.cFileName, L".") == 0 || lstrcmpW(fd.cFileName, L"..") == 0)
                continue;

            Path_Join(szPath, ARRAYSIZE(szPath), pszDir, fd.cFileName);

            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                RemoveTree(szPath);
            }
            else
            {
                SetFileAttributesW(szPath, FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(szPath);
            }
        } while (FindNextFileW(hFind, &fd));

        FindClose(hFind);
    }

    RemoveDirectoryW(pszDir);
}

/* ---- The Start Menu of the tests ---- */

void Fixture_BuildStartMenu(void)
{
    RemoveTree(Fixture_Path(L"user"));
    RemoveTree(Fixture_Path(L"common"));

    MakeFolder(L"user\\Accessories");
    MakeFolder(L"user\\Empty");
    MakeFolder(L"user\\Games");
    MakeFolder(L"user\\Tools\\Deep");
    MakeFolder(L"common\\Accessories");
    MakeFolder(L"common\\Shared");

    Fixture_MakeFile(L"user\\Calculator.lnk");
    Fixture_MakeFile(L"user\\Notepad.lnk");
    Fixture_MakeFile(L"user\\Paint.lnk");
    Fixture_MakeFile(L"user\\Accessories\\Character Map.lnk");
    Fixture_MakeFile(L"user\\Accessories\\Notes Helper.lnk");
    Fixture_MakeFile(L"user\\Accessories\\Snipping Tool.lnk");
    Fixture_MakeFile(L"user\\Games\\Minesweeper.lnk");
    Fixture_MakeFile(L"user\\Games\\Solitaire.lnk");
    Fixture_MakeFile(L"user\\Tools\\Deep\\Probe.lnk");
    Fixture_MakeFile(L"common\\Common Pad.lnk");
    Fixture_MakeFile(L"common\\Accessories\\Wordpad.lnk");
    Fixture_MakeFile(L"common\\Shared\\Shared Notes.lnk");

    /* A hidden file such as Windows keeps in its folders; it is not an item. */
    Fixture_MakeFile(L"user\\Accessories\\desktop.ini");
    SetFileAttributesW(Fixture_Path(L"user\\Accessories\\desktop.ini"),
        FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
}

/* ---- Stand-ins for the outside ---- */

static int StandInShowMessage(HWND hwndOwner, const WCHAR *pszText, const WCHAR *pszTitle, UINT uFlags)
{
    int nAnswer = g_outside.nAnswer;

    (void)hwndOwner;
    (void)pszTitle;
    (void)uFlags;

    g_outside.cMessages++;
    Str_Copy(g_outside.szMessage, ARRAYSIZE(g_outside.szMessage), pszText);
    g_outside.nAnswer = IDOK;
    if (g_outside.pfnOnMessage != NULL)
    {
        void (*pfn)(void) = g_outside.pfnOnMessage;

        g_outside.pfnOnMessage = NULL;
        pfn();
    }
    return nAnswer;
}

static BOOL StandInLaunch(HWND hwndOwner, const WCHAR *pszPath, UINT fHow)
{
    (void)hwndOwner;

    g_outside.cLaunches++;
    Str_Copy(g_outside.szLaunched, ARRAYSIZE(g_outside.szLaunched), pszPath);
    g_outside.fAsAdministrator = (fHow & LAUNCH_ADMIN) != 0;
    g_outside.fMinimized = (fHow & LAUNCH_MINIMIZED) != 0;
    return TRUE;
}

static BOOL StandInPickIcon(HWND hwndOwner, WCHAR *pszFile, int *piIcon)
{
    (void)hwndOwner;

    if (g_outside.pszIconPicked == NULL)
        return FALSE;
    Str_Copy(pszFile, MAX_PATH, g_outside.pszIconPicked);
    *piIcon = g_outside.iIconPicked;
    return TRUE;
}

static HKEY StandInOpenOldGroups(BOOL fShared)
{
    HKEY hKey;

    if (g_outside.pszOldGroups == NULL || fShared ||
        RegOpenKeyExW(HKEY_CURRENT_USER, g_outside.pszOldGroups, 0, KEY_READ, &hKey) != ERROR_SUCCESS)
        return NULL;
    return hKey;
}

static BOOL StandInDeleteOldGroup(const WCHAR *pszGroup, const BYTE *pb, UINT cb)
{
    (void)pb;
    (void)cb;
    g_outside.cOldGroupsDeleted++;
    Str_Copy(g_outside.szOldGroup, ARRAYSIZE(g_outside.szOldGroup), pszGroup);
    return TRUE;
}

static BOOL StandInPickGroupFiles(HWND hwndOwner, WCHAR *pszFiles, DWORD cch)
{
    (void)hwndOwner;

    if (g_outside.pszGroupsPicked == NULL)
        return FALSE;
    ZeroMemory(pszFiles, cch * sizeof(WCHAR));
    Str_Copy(pszFiles, cch, g_outside.pszGroupsPicked);
    return TRUE;
}

static BOOL StandInPickColor(HWND hwndOwner, COLORREF *pcr)
{
    (void)hwndOwner;

    if (g_outside.crPicked == CLR_DEFAULT)
        return FALSE;
    *pcr = g_outside.crPicked;
    return TRUE;
}

static BOOL StandInPickPicture(HWND hwndOwner, WCHAR *pszFile)
{
    (void)hwndOwner;

    if (g_outside.pszPicturePicked == NULL)
        return FALSE;
    Str_Copy(pszFile, MAX_PATH, g_outside.pszPicturePicked);
    return TRUE;
}

/* Each ends in a zero, and the list in another one. */
static WCHAR *StandInGetCopiedFiles(HWND hwnd)
{
    const WCHAR *psz = g_outside.pszCopied;
    WCHAR *pszAll;
    UINT cch = 1;

    (void)hwnd;
    if (psz == NULL)
        return NULL;
    while (*psz != L'\0')
    {
        cch += (UINT)lstrlenW(psz) + 1;
        psz += lstrlenW(psz) + 1;
    }
    pszAll = Mem_Alloc(cch * sizeof(WCHAR));
    if (pszAll != NULL)
        CopyMemory(pszAll, g_outside.pszCopied, cch * sizeof(WCHAR));
    return pszAll;
}

static UINT StandInArrangeWindows(const HWND *ahwnd, UINT cWindows, int nHow)
{
    g_outside.cArranged = (int)cWindows;
    g_outside.hwndArranged = cWindows > 0 ? ahwnd[0] : NULL;
    g_outside.nArranged = nHow;
    return cWindows;
}

/* On a thread: as many as the test wants, when it wants them. The first is of the Control Panel. */
static void StandInReadSettings(SETLIST *psl, BOOL fModern)
{
    static const USHORT c_nEmptyPlace = 0;
    WCHAR szName[32], szPath[64];
    int i;

    (void)fModern;
    if (g_outside.hSettingsGate != NULL)
        WaitForSingleObject(g_outside.hSettingsGate, 5000);

    for (i = 1; i <= g_outside.cSettings; i++)
    {
        wnsprintfW(szName, ARRAYSIZE(szName), L"Note setting %02d", i);
        wnsprintfW(szPath, ARRAYSIZE(szPath), i == 1 ? L"::{test}\\%d" : L"ms-settings:note-%d", i);
        SetList_Add(psl, szName, L"bluetooth;wireless", szPath, i == 1 ? &c_nEmptyPlace : NULL,
            i == 1 ? sizeof(c_nEmptyPlace) : 0);
    }
}

static BOOL StandInOpenSetting(HWND hwndOwner, const WCHAR *pszPath, const void *pidl)
{
    return pidl != NULL && StandInLaunch(hwndOwner, pszPath, LAUNCH_NORMAL);
}

/* Does the operation plainly, with no Recycle Bin and no window. */
static BOOL StandInTryLaunch(HWND hwndOwner, const WCHAR *pszPath, BOOL fAsAdministrator)
{
    return !g_outside.fTryFails && StandInLaunch(hwndOwner, pszPath, fAsAdministrator ? LAUNCH_ADMIN : LAUNCH_NORMAL);
}

static BOOL StandInFileOperation(HWND hwndOwner, int nOperation, const WCHAR *pszFile, const WCHAR *pszToFolder)
{
    WCHAR szTarget[MAX_PATH];

    (void)hwndOwner;

    g_outside.cFileOperations++;
    g_outside.nOperation = nOperation;
    Str_Copy(g_outside.szFile, ARRAYSIZE(g_outside.szFile), pszFile);
    Str_Copy(g_outside.szToFolder, ARRAYSIZE(g_outside.szToFolder), pszToFolder ? pszToFolder : L"");

    if (g_outside.fFileOperationFails)
        return FALSE;

    if (nOperation == FILEOP_DELETE || nOperation == FILEOP_DESTROY)
    {
        if (!PathIsDirectoryW(pszFile))
            return DeleteFileW(pszFile);
        RemoveTree(pszFile);
        return !PathIsDirectoryW(pszFile);
    }

    if (nOperation == FILEOP_RENAME)
        return MoveFileW(pszFile, pszToFolder);

    Path_Join(szTarget, ARRAYSIZE(szTarget), pszToFolder, PathFindFileNameW(pszFile));

    if (nOperation == FILEOP_MOVE)
        return MoveFileW(pszFile, szTarget);

    return CopyFileW(pszFile, szTarget, TRUE);
}

static void StandInShowProperties(HWND hwndOwner, const WCHAR *pszPath)
{
    (void)hwndOwner;

    g_outside.cProperties++;
    Str_Copy(g_outside.szProperties, ARRAYSIZE(g_outside.szProperties), pszPath);
}

static void StandInShowRunDialog(HWND hwndOwner)
{
    (void)hwndOwner;
    g_outside.cRunDialogs++;
}

static BOOL StandInIsShell(void)
{
    return g_outside.fIsShell;
}

static BOOL StandInCanLeaveWindows(int nHow)
{
    if (nHow == EXITWIN_UPDATEOFF || nHow == EXITWIN_UPDATERESTART)
        return g_outside.fUpdatesWait;
    if (nHow == EXITWIN_LOCK)
        return !g_outside.fNoLock;
    return !(g_outside.fNoSleep && (nHow == EXITWIN_SLEEP || nHow == EXITWIN_HIBERNATE));
}

static BOOL StandInLeaveWindows(int nHow)
{
    g_outside.cExits++;
    g_outside.nExit = nHow;
    return !g_outside.fExitFails;
}

static BOOL StandInGetShell(WCHAR *pszOut, UINT cchOut)
{
    Str_Copy(pszOut, cchOut, g_outside.szShell);
    return pszOut[0] != L'\0';
}

static BOOL StandInSetShell(const WCHAR *pszCommand)
{
    if (pszCommand != NULL ? g_outside.fShellRefused : g_outside.fShellStays)
        return FALSE;

    Str_Copy(g_outside.szShell, ARRAYSIZE(g_outside.szShell), pszCommand ? pszCommand : L"");
    return TRUE;
}

static BOOL StandInGetRunCommand(UINT iCommand, WCHAR *pszOut, UINT cchOut)
{
    if (iCommand >= ARRAYSIZE(g_outside.apszRun) || g_outside.apszRun[iCommand] == NULL)
        return FALSE;

    Str_Copy(pszOut, cchOut, g_outside.apszRun[iCommand]);
    return TRUE;
}

static BOOL StandInIsStartupItemOn(BOOL fCommon, const WCHAR *pszFileName)
{
    (void)fCommon;
    return lstrcmpiW(pszFileName, g_outside.szSwitchedOff) != 0;
}

static BOOL StandInStartCommand(const WCHAR *pszCommand)
{
    g_outside.cStarted++;
    Str_Copy(g_outside.szStarted, ARRAYSIZE(g_outside.szStarted), pszCommand);
    return !g_outside.fStartFails;
}

static void StandInShellIsReady(void)
{
    g_outside.cStartSoundsAtReady = g_outside.cStartSounds;
}

static BOOL StandInIsFirstTimeInSession(void)
{
    BOOL fFirst = !g_outside.fNotFirstTime;

    /* To ask is to leave the mark, as with the real one. */
    g_outside.fNotFirstTime = TRUE;
    return fFirst;
}

static void StandInClaimStartup(void)
{
    g_outside.cClaims++;
    g_outside.cStartedAtClaim = g_outside.cStarted;
}

static BOOL StandInIsAppHostIdle(void)
{
    return g_outside.fAppHostIdle;
}

static void StandInEndAppHost(BOOL fNow)
{
    (void)fNow;
    g_outside.cHostEnds++;
    g_outside.cStartedAtHostEnd = g_outside.cStarted;
}

static BOOL StandInTakeHotKey(int idHotKey, UINT fModifiers, UINT vkKey, BOOL fTake)
{
    if (idHotKey >= HOTKEY_SHORTCUTS)
    {
        if (idHotKey - HOTKEY_SHORTCUTS < (int)ARRAYSIZE(g_outside.afShortcutKeys))
            g_outside.afShortcutKeys[idHotKey - HOTKEY_SHORTCUTS] = fTake ? (UINT)MAKELONG(vkKey, fModifiers) : 0;
        return TRUE;
    }

    if (fTake && idHotKey == g_outside.idKeyHeld)
        return FALSE;
    g_outside.fModifiersTaken[idHotKey] = fTake ? fModifiers : 0;
    return TRUE;
}

static BOOL StandInIsKeyDown(UINT vkKey)
{
    return vkKey == VK_SHIFT ? g_outside.fShiftDown : vkKey == VK_MENU && g_outside.fAltDown;
}

static BOOL StandInWatchWinKey(BOOL fWatch)
{
    g_outside.fWinKeyWatched = fWatch;
    return TRUE;
}

static BOOL StandInGetWinKeyHolder(WCHAR *pszOut, UINT cchOut)
{
    if (g_outside.pszWinKeyHolder == NULL)
        return FALSE;

    Str_Copy(pszOut, cchOut, g_outside.pszWinKeyHolder);
    return TRUE;
}

static BOOL StandInWatchToasts(BOOL fWatch)
{
    g_outside.fToastsWatched = fWatch;
    return TRUE;
}

static BOOL StandInGetToast(const WCHAR *pszApp, UINT uId, TOAST *pt)
{
    (void)pszApp;
    (void)uId;
    return g_outside.pszToast != NULL &&
        ToastXml_Read(g_outside.pszToast, (UINT)lstrlenA(g_outside.pszToast), pt, NULL, NULL);
}

static BOOL StandInTellToast(const WCHAR *pszApp, const TOASTACTION *pa, const TOAST *pt)
{
    (void)pszApp;
    if (g_outside.fCannotTell)
        return FALSE;

    g_outside.cTold++;
    Str_Copy(g_outside.szTold, ARRAYSIZE(g_outside.szTold), pa->szArgs);
    Str_Copy(g_outside.szTyped, ARRAYSIZE(g_outside.szTyped), pt->type.szValue);
    Str_Copy(g_outside.szChosen, ARRAYSIZE(g_outside.szChosen), pt->choose.szValue);
    return TRUE;
}

static BOOL StandInHasWifi(void)
{
    return g_outside.fHasWifi;
}

static BOOL StandInBeginWifi(HWND hwndTold)
{
    (void)hwndTold;
    return g_outside.fHasWifi;
}

static void StandInEndWifi(void)
{
}

static WIFINET *StandInListWifi(UINT *pcNets, BOOL *pfDenied)
{
    WIFINET *pNets = Mem_Alloc((g_outside.cNets + 1) * sizeof(*pNets));

    *pcNets = g_outside.cNets;
    *pfDenied = g_outside.fWifiDenied;
    CopyMemory(pNets, g_outside.pNets, g_outside.cNets * sizeof(*pNets));
    return pNets;
}

static BOOL StandInJoinWifi(const WIFINET *pn, const WCHAR *pszPassword)
{
    g_outside.cJoins++;
    Str_Copy(g_outside.szJoined, ARRAYSIZE(g_outside.szJoined), pn->szName);
    Str_Copy(g_outside.szPassword, ARRAYSIZE(g_outside.szPassword), pszPassword != NULL ? pszPassword : L"");
    return TRUE;
}

static void StandInDropWifi(void)
{
    g_outside.cDropped++;
}

static BOOL StandInLeaveWifi(void)
{
    g_outside.cLeft++;
    return TRUE;
}

static BOOL StandInForgetWifi(const WIFINET *pn)
{
    Str_Copy(g_outside.szForgotten, ARRAYSIZE(g_outside.szForgotten), pn->szName);
    return TRUE;
}

static UINT StandInAskMenu(HMENU hMenu, HWND hwndOwner)
{
    (void)hwndOwner;
    g_outside.cMenuItems = GetMenuItemCount(hMenu);
    return g_outside.iMenuChoice > 0 ? GetMenuItemID(hMenu, g_outside.iMenuChoice - 1) : 0;
}

static BOOL StandInHasAppHost(void)
{
    return g_outside.fHasAppHost;
}

static BOOL StandInHasApps(void)
{
    return g_outside.fHasApps;
}

static void StandInListApps(PMGROUP *pg)
{
    Model_AddItem(pg, L"Terminal", L"shell:AppsFolder\\Test.Terminal_0123456789abc!App");
    Model_AddItem(pg, L"Paint 3D", L"shell:AppsFolder\\Test.Paint_0123456789abc!Paint");
}

static void StandInOpenApp(const WCHAR *pszApp)
{
    Str_Copy(g_outside.szApp, ARRAYSIZE(g_outside.szApp), pszApp);
}

static void StandInHelpApp(const WCHAR *pszApp)
{
    StandInOpenApp(pszApp);
    g_outside.cAppsHelped++;
}

static BOOL StandInNeedsAppHost(const WCHAR *pszWhat)
{
    return g_outside.pszForApp != NULL && StrStrIW(pszWhat, g_outside.pszForApp) != NULL;
}

/* Told of once, as the real one does. */
static BOOL StandInFindWaitingApp(WCHAR *pszApp, UINT cchApp, BOOL *pfLong)
{
    if (g_outside.pszWaitingApp == NULL)
        return FALSE;

    Str_Copy(pszApp, cchApp, g_outside.pszWaitingApp);
    g_outside.pszWaitingApp = NULL;
    *pfLong = g_outside.fWaitsLong;
    return TRUE;
}

static BOOL StandInHearMediaKeys(BOOL fHear)
{
    g_outside.fMediaKeysHeard = fHear;
    return TRUE;
}

static BOOL StandInPressVolumeKey(int nKey, VOLUME *pv)
{
    if (g_outside.fNoSound)
        return FALSE;

    if (nKey == VOLUME_ASK)
    {
        pv->uPercent = g_outside.uVolume;
        pv->fMuted = g_outside.fMuted;
        return TRUE;
    }

    g_outside.cVolumeKeys++;
    if (nKey == VOLUME_UP)
        g_outside.uVolume += 2;
    else if (nKey == VOLUME_DOWN)
        g_outside.uVolume -= 2;
    g_outside.fMuted = nKey == VOLUME_MUTE && !g_outside.fMuted;
    pv->uPercent = g_outside.uVolume;
    pv->fMuted = g_outside.fMuted;
    return TRUE;
}

static BOOL StandInCanChooseScreens(void)
{
    return !g_outside.fNoScreens;
}

static int StandInGetScreens(void)
{
    return g_outside.nScreens;
}

static BOOL StandInSetScreens(int nChoice)
{
    g_outside.cScreensSet++;
    if (g_outside.fScreensFail)
        return FALSE;

    g_outside.nScreens = nChoice;
    return TRUE;
}

static int StandInGetNetwork(WCHAR *pszName, UINT cchName)
{
    Str_Copy(pszName, cchName, g_outside.pszNetwork != NULL ? g_outside.pszNetwork : L"");
    return g_outside.nNetwork;
}

static BOOL StandInGetPower(SYSTEM_POWER_STATUS *psps)
{
    *psps = g_outside.power;
    return TRUE;
}

static DWORD StandInGetRemovableDrives(void)
{
    return g_outside.dwRemovable;
}

static BOOL StandInNextLanguage(WCHAR *pszName, UINT cchName)
{
    Str_Copy(pszName, cchName, g_outside.pszLanguage != NULL ? g_outside.pszLanguage : L"");
    return g_outside.pszLanguage != NULL;
}

static void StandInOpenInputPanel(int nPanel)
{
    g_outside.cPanels++;
    g_outside.nPanel = nPanel;
}

static BOOL StandInHasTouch(void)
{
    return g_outside.fHasTouch;
}

static BOOL StandInDictate(void)
{
    if (g_outside.fHasDictation)
        g_outside.cDictations++;
    return g_outside.fHasDictation;
}

static int StandInGetClipboard(void)
{
    return g_outside.nClipboard;
}

static BOOL StandInIsAppHostInFront(void)
{
    return g_outside.fHostInFront;
}

static BOOL StandInBrowseForFolder(HWND hwndOwner, const WCHAR *pszWords, WCHAR *pszFolder)
{
    (void)hwndOwner; (void)pszWords;

    lstrcpynW(g_outside.szBrowsedFrom, pszFolder, MAX_PATH);
    if (g_outside.pszBrowsedTo == NULL)
        return FALSE;
    lstrcpynW(pszFolder, g_outside.pszBrowsedTo, MAX_PATH);
    return TRUE;
}

/* On a thread of its own, as the real one. */
static DWORD StandInGetFromWeb(const WCHAR *pszUrl, DWORD cbMax, BYTE **ppb, DWORD *pcb, volatile LONG *pcbDone)
{
    BOOL fZip = StrStrIW(pszUrl, L".zip") != NULL;
    const void *pv = fZip ? (const void *)g_outside.pbWebZip : g_outside.pszWebList;

    (void)cbMax;
    g_outside.cWebAsked++;
    lstrcpynW(g_outside.szWebAsked, pszUrl, ARRAYSIZE(g_outside.szWebAsked));
    if (pcbDone != NULL)
        *pcbDone = (LONG)((g_outside.cbWebZip + 1) / 2);
    if (fZip && g_outside.hWebGate != NULL)
        WaitForSingleObject(g_outside.hWebGate, 5000);
    if (g_outside.dwWebError != 0 || pv == NULL)
        return g_outside.dwWebError != 0 ? g_outside.dwWebError : 404;

    *pcb = fZip ? g_outside.cbWebZip : (DWORD)lstrlenA(g_outside.pszWebList);
    *ppb = Mem_Alloc(*pcb + 1);
    CopyMemory(*ppb, pv, *pcb);
    return 0;
}

static BOOL StandInStartNewVersion(const WCHAR *pszCommand, BOOL fChosen)
{
    (void)pszCommand;
    g_outside.fNewChosen = fChosen;
    g_outside.fChosenMeanwhile = g_outside.szShell[0] != L'\0';
    g_outside.cNewStarted++;
    return !g_outside.fNewFails;
}

static RIGHTS StandInGetRights(void)
{
    return RIGHTS_FULL - g_outside.nRightsLess;
}

static DWORD StandInRunAsAdmin(const WCHAR *pszArgs)
{
    g_outside.cAsAdmin++;
    Str_Copy(g_outside.szAsAdmin, ARRAYSIZE(g_outside.szAsAdmin), pszArgs);
    if (g_outside.fAdminRefused)
        return RIGHTS_REFUSED;
    if (g_outside.pfnAsAdmin != NULL)
        g_outside.pfnAsAdmin();
    return 0;
}

static BOOL StandInGetShellForAll(WCHAR *pszCommand, UINT cchCommand)
{
    Str_Copy(pszCommand, cchCommand, g_outside.szShellForAll);
    return pszCommand[0] != L'\0';
}

/* It writes to this account as well, as the real one does. */
static BOOL StandInSetShellForAll(const WCHAR *pszCommand)
{
    Str_Copy(g_outside.szShellForAll, ARRAYSIZE(g_outside.szShellForAll), pszCommand != NULL ? pszCommand : L"");
    Str_Copy(g_outside.szShell, ARRAYSIZE(g_outside.szShell), pszCommand != NULL ? pszCommand : L"");
    return TRUE;
}

static void StandInUpdateAdminStart(void)
{
    g_outside.cAdminStarts++;
}

static void StandInRestart(void)
{
    g_outside.cRestarts++;
}

static HWND StandInFindSettings(void)
{
    return g_outside.hwndSettings;
}

static BOOL StandInIsAppComing(void)
{
    return g_outside.fHostBusy;
}

static void StandInCloseWindow(HWND hwnd)
{
    g_outside.hwndClosed = hwnd;
    if (!g_outside.fClosesNot)
        DestroyWindow(hwnd);
}

static void StandInHideMinimized(HWND hwndBar)
{
    if (IsWindow(hwndBar))
        g_outside.cHidden++;
}

static BOOL StandInWatchDisk(const WCHAR *const *ppszFolders, UINT cFolders, UINT cDeep)
{
    (void)ppszFolders;
    (void)cDeep;
    g_outside.cWatchedFolders = (int)cFolders;
    return TRUE;
}

static void StandInUpdateEnvironment(void)
{
    g_outside.cEnvironment++;
}

static BOOL StandInHasRunOnce(void)
{
    return g_outside.apszOnce[0] != NULL;
}

static void StandInRunOnce(void)
{
    UINT i;

    for (i = 0; i < ARRAYSIZE(g_outside.apszOnce) && g_outside.apszOnce[i] != NULL; i++)
    {
        StandInStartCommand(g_outside.apszOnce[i]);
        g_outside.apszOnce[i] = NULL;
    }
    g_outside.fOnceDone = TRUE;
}

static BOOL StandInFindProgram(const WCHAR *pszKind, WCHAR *pszOut, UINT cchOut)
{
    (void)pszKind;
    if (g_outside.pszProgram == NULL)
        return FALSE;

    Str_Copy(pszOut, cchOut, g_outside.pszProgram);
    return TRUE;
}

static void StandInTellMedia(int nWhat)
{
    g_outside.nMediaTold = nWhat;
    g_outside.cMediaTold++;
}

static BOOL StandInHasSwitcher(void)
{
    return g_outside.fHasSwitcher;
}

static BOOL StandInIsInFront(void)
{
    return !g_outside.fBehind;
}

static HWND StandInGetFront(void)
{
    return g_outside.hwndFront;
}

/* The windows of the tests are on the hidden desktop. */
static BOOL StandInShowOther(HWND hwnd, BOOL fShow)
{
    if (hwnd == g_outside.hwndSlow)
        return TRUE;
    return hwnd != g_outside.hwndCannotHide && ShowWindowAsync(hwnd, fShow ? SW_SHOWNA : SW_HIDE);
}

static void StandInMinimize(HWND hwnd)
{
    g_outside.hwndMinimized = hwnd;
}

/* The windows of the tests are all of one program. The first word of the title says which one it is meant to be. */
static void StandInGetAppOfWindow(HWND hwnd, APPID *pai)
{
    WCHAR szTitle[64] = L"";

    ZeroMemory(pai, sizeof(*pai));
    GetWindowTextW(hwnd, szTitle, ARRAYSIZE(szTitle));
    szTitle[StrCSpnW(szTitle, L" ,")] = L'\0';
    wnsprintfW(pai->szProgram, ARRAYSIZE(pai->szProgram), L"C:\\Test\\%s.exe", szTitle);
}

static void StandInSwitchTo(HWND hwnd)
{
    g_outside.cSwitches++;
    g_outside.hwndSwitchedTo = hwnd;
}

static BOOL StandInSetFolderOpener(const WCHAR *pszProgram)
{
    Str_Copy(g_outside.szFolderOpener, ARRAYSIZE(g_outside.szFolderOpener), pszProgram ? pszProgram : L"");
    return TRUE;
}

static void StandInSetArchives(BOOL fOpen)
{
    g_outside.fArchives = fOpen;
}

static BOOL StandInSetRunName(const WCHAR *pszProgram)
{
    Str_Copy(g_outside.szRunName, ARRAYSIZE(g_outside.szRunName), pszProgram ? pszProgram : L"");
    return TRUE;
}

static BOOL StandInNameSharedFolder(const WCHAR *pszShared, WCHAR *pszOut, UINT cchOut)
{
    if (lstrcmpW(pszShared, L":508:2952, 1)]") != 0 || g_outside.szSharedName[0] == L'\0')
        return FALSE;
    Str_Copy(pszOut, cchOut, g_outside.szSharedName);
    return TRUE;
}

/* The user's folder is one of the tests, so a wrong delete would hit nothing else. */
static BOOL StandInGetPlace(UINT iPlace, WCHAR *pszName, UINT cchName, WCHAR *pszPath, UINT cchPath)
{
    if (!g_outside.fPlaces || iPlace > 1)
        return FALSE;
    Str_Copy(pszName, cchName, iPlace == 0 ? L"Zoe" : L"Recycle Bin");
    Str_Copy(pszPath, cchPath, iPlace == 0 ? Fixture_Path(L"desktop\\Old Stuff") : L"::{645FF040-5081-101B-9F08-00AA002F954E}");
    return TRUE;
}

static void StandInPlayStartSound(void)
{
    g_outside.cStartSounds++;
}

static void StandInTakeShellPlace(BOOL fTake)
{
    g_outside.fHasPlace = fTake;
    g_outside.cStartedAtPlace = g_outside.cStarted;
}

static void StandInKeepFolderList(BOOL fKeep, BOOL (*pfnShow)(const WCHAR *pszPath))
{
    g_outside.pfnShowInFolder = fKeep ? pfnShow : NULL;
}

static void StandInPlayEvent(const WCHAR *pszEvent)
{
    g_outside.cEventSounds++;
    lstrcpynW(g_outside.szEventSound, pszEvent, ARRAYSIZE(g_outside.szEventSound));
}

static void StandInReadExplorer(HWND hwnd)
{
    (void)hwnd;
    g_outside.cExplorersRead++;
}

/* ---- Dialogs ---- */

static BOOL CALLBACK FindDialogProc(HWND hwnd, LPARAM lParam)
{
    WCHAR szClass[16];

    GetClassNameW(hwnd, szClass, ARRAYSIZE(szClass));

    /* A dialog that has opened another is disabled; the other may not be shown yet, and is waited for. */
    if (IsWindowVisible(hwnd) && IsWindowEnabled(hwnd) && lstrcmpW(szClass, L"#32770") == 0)
    {
        *(HWND *)lParam = hwnd;
        return FALSE;
    }

    return TRUE;
}

/*
 * Ticks all through the run, also while a dialog has stopped the
 * program, which is the point: this is the only code that runs then.
 * A dialog a test announced is handed to the test. One that nobody
 * announced is cancelled and counted, so that it cannot hang the run.
 */
static VOID CALLBACK DialogTimerProc(HWND hwndUnused, UINT uMsg, UINT_PTR idTimer, DWORD dwTime)
{
    static BOOL s_fInside;
    BOOL fWasInside;
    HWND hwndDlg = NULL;

    (void)hwndUnused;
    (void)uMsg;
    (void)idTimer;
    (void)dwTime;

    /* A dialog that comes out of another one, if the test has announced it as well. */
    if (s_fInside && s_pfnInDialog == NULL)
        return;
    fWasInside = s_fInside;

    EnumThreadWindows(GetCurrentThreadId(), FindDialogProc, (LPARAM)&hwndDlg);
    if (hwndDlg == NULL)
        return;

    s_fInside = TRUE;

    if (s_pfnInDialog != NULL)
    {
        void (*pfnInDialog)(HWND) = s_pfnInDialog;

        s_pfnInDialog = NULL;
        s_fDialogCameUp = TRUE;
        pfnInDialog(hwndDlg);
    }
    else if (GetDlgItem(hwndDlg, IDC_UPDATETEXT) == NULL)     /* that one ends by itself */
    {
        g_outside.cStrayDialogs++;
        Dialog_Press(hwndDlg, IDCANCEL);
    }

    s_fInside = fWasInside;
}

void OnNextDialog(void (*pfnInDialog)(HWND hwndDlg))
{
    s_pfnInDialog = pfnInDialog;
    s_fDialogCameUp = FALSE;
}

BOOL DialogCameUp(void)
{
    BOOL fCameUp = s_fDialogCameUp;

    s_pfnInDialog = NULL;
    s_fDialogCameUp = FALSE;
    return fCameUp;
}

void Dialog_Press(HWND hwndDlg, int idButton)
{
    SendMessageW(hwndDlg, WM_COMMAND, MAKEWPARAM(idButton, BN_CLICKED), (LPARAM)GetDlgItem(hwndDlg, idButton));
}

void Dialog_SetText(HWND hwndDlg, int idControl, const WCHAR *pszText)
{
    SetDlgItemTextW(hwndDlg, idControl, pszText);
}

static BOOL IsListView(HWND hwndDlg, int idList)
{
    WCHAR szClass[32] = L"";

    GetClassNameW(GetDlgItem(hwndDlg, idList), szClass, ARRAYSIZE(szClass));
    return lstrcmpiW(szClass, WC_LISTVIEWW) == 0;
}

/* The columns with "; " between them, as a screen reader has them. */
static const WCHAR *GetLine(HWND hwndList, int iLine)
{
    WCHAR *pszEntry = NextBuffer();
    WCHAR szColumn[TEXT_BUFFER_CCH];
    LVITEMW lvi;

    ZeroMemory(&lvi, sizeof(lvi));
    for (; lvi.iSubItem < 3; lvi.iSubItem++)
    {
        szColumn[0] = L'\0';
        lvi.pszText = szColumn;
        lvi.cchTextMax = ARRAYSIZE(szColumn);
        SendMessageW(hwndList, LVM_GETITEMTEXTW, (WPARAM)iLine, (LPARAM)&lvi);
        if (szColumn[0] != L'\0' && pszEntry[0] != L'\0')
            StrCatBuffW(pszEntry, L"; ", TEXT_BUFFER_CCH);
        StrCatBuffW(pszEntry, szColumn, TEXT_BUFFER_CCH);
    }
    return pszEntry;
}

const WCHAR *Dialog_GetEntry(HWND hwndDlg, int idList, int iEntry)
{
    HWND hwndList = GetDlgItem(hwndDlg, idList);
    WCHAR *pszEntry;

    if (IsListView(hwndDlg, idList))
        return GetLine(hwndList, iEntry);

    pszEntry = NextBuffer();
    if (iEntry >= 0 && SendMessageW(hwndList, LB_GETTEXTLEN, (WPARAM)iEntry, 0) < TEXT_BUFFER_CCH)
        SendMessageW(hwndList, LB_GETTEXT, (WPARAM)iEntry, (LPARAM)pszEntry);
    return pszEntry;
}

int Dialog_GetChosen(HWND hwndDlg, int idList)
{
    HWND hwndList = GetDlgItem(hwndDlg, idList);

    return IsListView(hwndDlg, idList) ? ListView_GetNextItem(hwndList, -1, LVNI_SELECTED) :
        (int)SendMessageW(hwndList, LB_GETCURSEL, 0, 0);
}

void Dialog_Choose(HWND hwndDlg, int idList, int iEntry)
{
    HWND hwndList = GetDlgItem(hwndDlg, idList);

    if (IsListView(hwndDlg, idList))
        A11y_SelectListItem(hwndList, iEntry);
    else
        SendMessageW(hwndList, LB_SETCURSEL, (WPARAM)iEntry, 0);
}

static int FindEntry(HWND hwndDlg, int idList, const WCHAR *pszEntry)
{
    int i = Dialog_EntryCount(hwndDlg, idList) - 1;

    while (i >= 0 && lstrcmpiW(Dialog_GetEntry(hwndDlg, idList, i), pszEntry) != 0)
        i--;
    return i;
}

BOOL Dialog_HasEntry(HWND hwndDlg, int idList, const WCHAR *pszEntry)
{
    return FindEntry(hwndDlg, idList, pszEntry) >= 0;
}

BOOL Dialog_SelectEntry(HWND hwndDlg, int idList, const WCHAR *pszEntry)
{
    int iEntry = FindEntry(hwndDlg, idList, pszEntry);

    if (iEntry < 0)
        return FALSE;

    Dialog_Choose(hwndDlg, idList, iEntry);
    return TRUE;
}

const WCHAR *Dialog_SelectedEntry(HWND hwndDlg, int idList)
{
    return Dialog_GetEntry(hwndDlg, idList, Dialog_GetChosen(hwndDlg, idList));
}

int Dialog_EntryCount(HWND hwndDlg, int idList)
{
    UINT uMsg = IsListView(hwndDlg, idList) ? LVM_GETITEMCOUNT : LB_GETCOUNT;

    return (int)SendDlgItemMessageW(hwndDlg, idList, uMsg, 0, 0);
}

/* As an arrow key on the row of tabs does. */
void Dialog_ChooseTab(HWND hwndDlg, int idTabs, int iTab)
{
    NMHDR nm;

    nm.hwndFrom = GetDlgItem(hwndDlg, idTabs);
    nm.idFrom = idTabs;
    nm.code = TCN_SELCHANGE;
    TabCtrl_SetCurSel(nm.hwndFrom, iTab);
    SendMessageW(hwndDlg, WM_NOTIFY, nm.idFrom, (LPARAM)&nm);
}

/* ---- The keyboard ---- */

void Pump(void)
{
    MSG msg;
    int cMessages = 0;

    while (cMessages++ < PUMP_LIMIT && PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        App_ProcessMessage(&msg);
}

/*
 * The accelerators and the program's own key handling ask Windows which
 * modifier keys are down, and Windows answers from the state kept for
 * this thread. Setting that state is what "holding Ctrl" means here.
 */
static void HoldModifiers(UINT fModifiers)
{
    BYTE abKeys[256];

    GetKeyboardState(abKeys);
    abKeys[VK_CONTROL] = (fModifiers & WITH_CTRL) ? 0x80 : 0;
    abKeys[VK_SHIFT] = (fModifiers & WITH_SHIFT) ? 0x80 : 0;
    abKeys[VK_MENU] = (fModifiers & WITH_ALT) ? 0x80 : 0;
    SetKeyboardState(abKeys);
}

void Dialog_Key(HWND hwndDlg, int idControl, UINT vkKey, UINT fModifiers)
{
    HoldModifiers(fModifiers);
    SendDlgItemMessageW(hwndDlg, idControl, WM_KEYDOWN, vkKey, 1);
    SendDlgItemMessageW(hwndDlg, idControl, WM_KEYUP, vkKey, 1 | ((LPARAM)3 << 30));
    HoldModifiers(0);
}

void Key(UINT vkKey, UINT fModifiers)
{
    HWND hwnd = GetFocus();
    BOOL fAlt = (fModifiers & WITH_ALT) != 0;
    LPARAM lParam = 1 | ((LPARAM)MapVirtualKeyW(vkKey, MAPVK_VK_TO_VSC) << 16);

    if (hwnd == NULL)
        hwnd = g_hwndFrame;
    if (fAlt)
        lParam |= (LPARAM)1 << 29;

    HoldModifiers(fModifiers);

    PostMessageW(hwnd, fAlt ? WM_SYSKEYDOWN : WM_KEYDOWN, vkKey, lParam);
    Pump();

    /* The release goes to the window that got the press, if it is still there. */
    if (IsWindow(hwnd))
    {
        PostMessageW(hwnd, fAlt ? WM_SYSKEYUP : WM_KEYUP, vkKey, lParam | ((LPARAM)3 << 30));
        Pump();
    }

    HoldModifiers(0);
}

void Type(const WCHAR *pszText)
{
    for (; *pszText != L'\0'; pszText++)
    {
        HWND hwnd = GetFocus();

        PostMessageW(hwnd ? hwnd : g_hwndFrame, WM_CHAR, *pszText, 1);
        Pump();
    }
}

/* ---- Looking ---- */

const WCHAR *Focus(void)
{
    HWND hwnd = GetFocus();
    WCHAR *pszWhere = NextBuffer();
    UINT i;

    if (hwnd == NULL)
        return L"nowhere";
    if (hwnd == g_hwndMDI)
        return L"workspace";
    if (hwnd == GetDlgItem(g_hwndFrame, IDC_FINDTEXT))
        return L"find box";
    if (hwnd == GetDlgItem(g_hwndFrame, IDM_WINDOW_GROUPS))
        return L"groups button";
    if (hwnd == GetDlgItem(g_hwndFrame, IDC_ACTIONS))
        return L"actions";

    if (Results() != NULL && hwnd == Results()->hwndList)
        return L"list of results";

    for (i = 0; i < g_model.cGroups; i++)
    {
        if (hwnd == g_model.ppGroups[i]->hwndList)
        {
            wnsprintfW(pszWhere, TEXT_BUFFER_CCH, L"list of %s", g_model.ppGroups[i]->pszName);
            return pszWhere;
        }
    }

    return L"elsewhere";
}

PMGROUP *Group(const WCHAR *pszName)
{
    UINT i;

    for (i = 0; i < g_model.cGroups; i++)
    {
        if (lstrcmpW(g_model.ppGroups[i]->pszName, pszName) == 0)
            return g_model.ppGroups[i];
    }

    return NULL;
}

PMGROUP *Results(void)
{
    HWND hwnd = NULL;

    /* Not by its title, which says what is shown. */
    while ((hwnd = FindWindowExW(g_hwndMDI, hwnd, L"PMShellGroup", NULL)) != NULL)
    {
        PMGROUP *pg = (PMGROUP *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

        if (pg != NULL && pg->fResults)
            return pg;
    }
    return NULL;
}

const WCHAR *ActiveGroup(void)
{
    const PMGROUP *pg = Workspace_GetActive();

    return pg ? pg->pszName : L"";
}

int ListCount(const PMGROUP *pg)
{
    if (pg == NULL || pg->hwndList == NULL)
        return -1;

    return ListView_GetItemCount(pg->hwndList);
}

const WCHAR *ListItem(const PMGROUP *pg, int iItem)
{
    WCHAR *pszText = NextBuffer();
    LVITEMW lvi;

    if (pg == NULL || pg->hwndList == NULL || iItem < 0)
        return pszText;

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.iSubItem = 0;
    lvi.pszText = pszText;
    lvi.cchTextMax = TEXT_BUFFER_CCH;
    SendMessageW(pg->hwndList, LVM_GETITEMTEXTW, (WPARAM)iItem, (LPARAM)&lvi);

    return pszText;
}

const WCHAR *SelectedItem(void)
{
    const PMGROUP *pg = Workspace_GetActive();

    if (pg == NULL || pg->hwndList == NULL)
        return L"";

    return ListItem(pg, ListView_GetNextItem(pg->hwndList, -1, LVNI_SELECTED));
}

static const WCHAR *WindowText(HWND hwnd)
{
    WCHAR *pszText = NextBuffer();

    if (hwnd != NULL)
        GetWindowTextW(hwnd, pszText, TEXT_BUFFER_CCH);

    return pszText;
}

const WCHAR *FindBoxText(void)
{
    return WindowText(GetDlgItem(g_hwndFrame, IDC_FINDTEXT));
}

const WCHAR *FindBoxStatus(void)
{
    /* The status line is the static control that follows the box. */
    return WindowText(FindWindowExW(g_hwndFrame, GetDlgItem(g_hwndFrame, IDC_FINDTEXT), L"Static", NULL));
}

static const WCHAR *AccessibleText(HWND hwnd, BOOL fDescription)
{
    WCHAR *pszText = NextBuffer();
    IAccessible *pAccessible = NULL;
    VARIANT varSelf;
    BSTR bstrText = NULL;

    if (hwnd == NULL ||
        FAILED(AccessibleObjectFromWindow(hwnd, (DWORD)OBJID_CLIENT, &IID_IAccessible, (void **)&pAccessible)))
        return pszText;

    varSelf.vt = VT_I4;
    varSelf.lVal = CHILDID_SELF;

    if (fDescription)
        IAccessible_get_accDescription(pAccessible, varSelf, &bstrText);
    else
        IAccessible_get_accName(pAccessible, varSelf, &bstrText);

    if (bstrText != NULL)
    {
        Str_Copy(pszText, TEXT_BUFFER_CCH, bstrText);
        SysFreeString(bstrText);
    }

    IAccessible_Release(pAccessible);
    return pszText;
}

const WCHAR *AccessibleName(HWND hwnd)
{
    return AccessibleText(hwnd, FALSE);
}

const WCHAR *AccessibleDescription(HWND hwnd)
{
    return AccessibleText(hwnd, TRUE);
}

BOOL AccessibleAct(HWND hwnd, LONG lChild)
{
    IAccessible *pAccessible = NULL;
    VARIANT varChild;
    HRESULT hr;

    if (FAILED(AccessibleObjectFromWindow(hwnd, (DWORD)OBJID_CLIENT, &IID_IAccessible, (void **)&pAccessible)))
        return FALSE;

    varChild.vt = VT_I4;
    varChild.lVal = lChild;
    hr = IAccessible_accDoDefaultAction(pAccessible, varChild);
    IAccessible_Release(pAccessible);
    Pump();
    return hr == S_OK;
}

HWND GroupIcons(void)
{
    return GetDlgItem(FindWindowExW(g_hwndFrame, NULL, L"PMShellGroupIcons", NULL), IDC_ICONS);
}

int GroupIcon(const WCHAR *pszGroup)
{
    WCHAR szLine[MAX_PATH];

    wnsprintfW(szLine, ARRAYSIZE(szLine), L"%s, minimized group, ", pszGroup);
    return (int)SendMessageW(GroupIcons(), LB_FINDSTRING, (WPARAM)-1, (LPARAM)szLine);
}

const WCHAR *AccessibleNameAt(HWND hwnd, int x, int y)
{
    static WCHAR s_szName[TEXT_BUFFER_CCH];
    IAccessible *pAccessible = NULL;
    BSTR bstrName = NULL;
    VARIANT varAt;
    POINT pt;

    s_szName[0] = L'\0';
    pt.x = x;
    pt.y = y;
    ClientToScreen(hwnd, &pt);
    if (FAILED(AccessibleObjectFromWindow(hwnd, (DWORD)OBJID_CLIENT, &IID_IAccessible, (void **)&pAccessible)))
        return s_szName;

    VariantInit(&varAt);
    if (IAccessible_accHitTest(pAccessible, pt.x, pt.y, &varAt) == S_OK && varAt.vt == VT_I4)
        IAccessible_get_accName(pAccessible, varAt, &bstrName);
    if (bstrName != NULL)
        Str_Copy(s_szName, ARRAYSIZE(s_szName), bstrName);

    SysFreeString(bstrName);
    VariantClear(&varAt);
    IAccessible_Release(pAccessible);
    return s_szName;
}

void StayOnIcon(void)
{
    HWND hwnd = Workspace_GetActive()->hwnd;

    ShowWindow(hwnd, SW_MINIMIZE);
    SendMessageW(g_hwndMDI, WM_MDIACTIVATE, (WPARAM)hwnd, 0);
    Pump();
}

int AccessibleChildCount(HWND hwnd)
{
    IAccessible *pAccessible = NULL;
    LONG cChildren = -1;

    if (hwnd != NULL &&
        SUCCEEDED(AccessibleObjectFromWindow(hwnd, (DWORD)OBJID_CLIENT, &IID_IAccessible, (void **)&pAccessible)))
    {
        IAccessible_get_accChildCount(pAccessible, &cChildren);
        IAccessible_Release(pAccessible);
    }

    return (int)cChildren;
}

/* ---- Setting up ---- */

const char *Fixture_WhyNot(void)
{
    return s_pszWhyNot;
}

const WCHAR *Fixture_Folder(void)
{
    return s_szRoot;
}

BOOL Fixture_Begin(const WCHAR *pszWorkDir)
{
    WCHAR szWorkDir[MAX_PATH];
    WCHAR szName[64];
    static SYSINT s_standIns = {
        StandInShowMessage,
        StandInLaunch,
        StandInTryLaunch,
        StandInFileOperation,
        StandInShowProperties,
        StandInShowRunDialog,
        StandInIsShell,
        StandInCanLeaveWindows,
        StandInLeaveWindows,
        StandInGetShell,
        StandInSetShell,
        StandInGetRunCommand,
        StandInIsStartupItemOn,
        StandInHasRunOnce,
        StandInRunOnce,
        StandInStartCommand,
        StandInShellIsReady,
        StandInIsFirstTimeInSession,
        StandInClaimStartup,
        StandInTakeHotKey,
        StandInIsKeyDown,
        StandInWatchWinKey,
        StandInGetWinKeyHolder,
        StandInWatchToasts,
        StandInGetToast,
        StandInTellToast,
        { StandInHasWifi, StandInBeginWifi, StandInEndWifi, StandInEndWifi, StandInListWifi, StandInJoinWifi,
            StandInDropWifi, StandInLeaveWifi, StandInForgetWifi },
        StandInAskMenu,
        StandInHasAppHost,
        StandInHasApps,
        StandInListApps,
        StandInOpenApp,
        StandInHelpApp,
        StandInNeedsAppHost,
        StandInFindWaitingApp,
        StandInIsAppHostIdle,
        StandInEndAppHost,
        StandInHasSwitcher,
        StandInShowOther,
        StandInMinimize,
        StandInSwitchTo,
        StandInGetAppOfWindow,
        StandInIsInFront,
        StandInGetFront,
        StandInCloseWindow,
        StandInHideMinimized,
        StandInUpdateEnvironment,
        StandInWatchDisk,
        StandInSetFolderOpener,
        StandInSetArchives,
        StandInSetRunName,
        StandInTakeShellPlace,
        StandInKeepFolderList,
        StandInReadExplorer,
        StandInNameSharedFolder,
        StandInPlayStartSound,
        StandInPlayEvent,
        StandInGetPlace,
        StandInHearMediaKeys,
        StandInPressVolumeKey,
        StandInTellMedia,
        StandInCanChooseScreens,
        StandInGetScreens,
        StandInSetScreens,
        StandInFindProgram,
        StandInGetNetwork,
        StandInGetPower,
        StandInGetRemovableDrives,
        StandInNextLanguage,
        StandInOpenInputPanel,
        StandInHasTouch,
        StandInDictate,
        StandInGetClipboard,
        StandInIsAppHostInFront,
        StandInIsAppComing,
        StandInFindSettings,
        StandInBrowseForFolder,
        StandInGetFromWeb,
        StandInStartNewVersion,
        StandInGetRights,
        StandInRunAsAdmin,
        StandInGetShellForAll,
        StandInSetShellForAll,
        StandInUpdateAdminStart,
        StandInRestart,
        StandInPickIcon,
        StandInPickGroupFiles,
        StandInOpenOldGroups,
        StandInDeleteOldGroup,
        StandInGetCopiedFiles,
        StandInArrangeWindows,
        StandInPickColor,
        StandInPickPicture,
        StandInReadSettings,
        StandInOpenSetting,
    };

    wnsprintfW(szName, ARRAYSIZE(szName), L"pmshell-tests-%u", GetCurrentProcessId());

    /*
     * The desktop first, before this thread owns any window. Without it
     * the tests would open PMShell in front of the user and take the
     * keyboard, so without it they do not run at all.
     */
    s_hDesktop = CreateDesktopW(szName, NULL, NULL, 0, GENERIC_ALL, NULL);
    if (s_hDesktop == NULL || !SetThreadDesktop(s_hDesktop))
    {
        s_pszWhyNot = "no hidden desktop could be made";
        return FALSE;
    }

    /* Where to work: the folder the caller named, else the system's temp folder. */
    if (pszWorkDir != NULL)
    {
        if (GetFullPathNameW(pszWorkDir, ARRAYSIZE(szWorkDir), szWorkDir, NULL) == 0)
        {
            s_pszWhyNot = "the work folder that was given is not a usable path";
            return FALSE;
        }
    }
    else if (GetTempPathW(ARRAYSIZE(szWorkDir), szWorkDir) == 0)
    {
        s_pszWhyNot = "the system has no temp folder; give one with --work";
        return FALSE;
    }

    /*
     * A folder of our own inside it. Only this one is ever removed, so a
     * wrong work folder can cost nothing that was there before.
     */
    Path_Join(s_szRoot, ARRAYSIZE(s_szRoot), szWorkDir, szName);
    if (GetFileAttributesW(s_szRoot) != INVALID_FILE_ATTRIBUTES)
    {
        s_pszWhyNot = "the folder of this run exists already";
        return FALSE;
    }

    SHCreateDirectoryExW(NULL, s_szRoot, NULL);
    if (GetFileAttributesW(s_szRoot) == INVALID_FILE_ATTRIBUTES)
    {
        s_pszWhyNot = "the folder of this run could not be made in the work folder";
        return FALSE;
    }

    g_hInst = GetModuleHandleW(NULL);
    g_sysint = s_standIns;
    g_outside.nAnswer = IDOK;

    StartMenu_SetRoots(Fixture_Path(L"user"), Fixture_Path(L"common"));
    Desktop_SetFolders(Fixture_Path(L"desktop"), Fixture_Path(L"desktop-common"));
    Settings_SetFile(Fixture_Path(L"pmshell.ini"));
    Install_SetFolder(Fixture_Path(L"program"));
    Help_SetFile(Fixture_Path(L"pmshell.chm"));
    WinX_SetFolder(Fixture_Path(L"winx"), Fixture_Path(L"winx-default"), Fixture_Path(L"winx\\wt.exe"));
    Fixture_BuildStartMenu();

    return TRUE;
}

BOOL Fixture_StartApp(void)
{
    if (!App_Init())
    {
        s_pszWhyNot = "App_Init failed";
        return FALSE;
    }

    s_fAppStarted = TRUE;
    SetTimer(NULL, 0, DIALOG_POLL_MS, DialogTimerProc);
    SetActiveWindow(g_hwndFrame);
    Pump();
    return TRUE;
}

void Fixture_End(BOOL fKeepFolder)
{
    if (s_fAppStarted)
    {
        /* Closing must not write the windows of the tests into any settings. */
        g_settings.fSaveOnExit = FALSE;
        App_Shutdown();
    }

    if (!fKeepFolder && s_szRoot[0] != L'\0')
        RemoveTree(s_szRoot);
}

/* Each write goes to the disk, and there are hundreds of tests: only what is there is taken out. */
static void ForgetSection(const WCHAR *pszSection)
{
    WCHAR szAny[8];

    if (GetPrivateProfileSectionW(pszSection, szAny, ARRAYSIZE(szAny), Fixture_Path(L"pmshell.ini")) > 0)
        WritePrivateProfileStringW(pszSection, NULL, NULL, Fixture_Path(L"pmshell.ini"));
}

void Fixture_Reset(void)
{
    static const WCHAR *const c_apszSections[] = {
        L"Workspaces", L"GroupIcons", L"GroupColors", L"ItemOrder", L"Opened", L"Visits"
    };
    WCHAR szName[WORKSPACE_CCH];
    PMGROUP *pgMain;
    UINT i;

    /* A test of the shell may have left them on. */
    ShortcutKeys_Take(FALSE);

    DialogCameUp();
    Fixture_BuildStartMenu();

    Clock_Show(FALSE);
    Actions_ShowTray(FALSE);
    g_settings.nIconSize = ICONSIZE_NORMAL;
    g_settings.nBackdrop = BACKDROP_PLAIN;
    g_settings.crBackdrop = CLR_DEFAULT;
    Backdrop_Update();
    g_settings.fMinOnRun = FALSE;
    g_settings.fAdmin = FALSE;
    Logon_MoveTo(NULL);
    Place_SetFolder(L"");
    Desks_ShowAll();
    g_settings.nDeskKeys = DESKKEYS_WINCTRL;
    g_settings.nAltTab = ALTTAB_WINDOWS;
    g_settings.nExitLook = EXITLOOK_LIST;
    g_settings.nFindIn = FINDIN_PROGRAMS;
    Search_OnLooksIn();
    g_settings.nDesksMost = DESKS_MAX;
    g_settings.fApps = FALSE;
    g_settings.fBackgroundApps = FALSE;
    g_settings.nFileManagerStart = FILEMAN_DRIVES;
    g_settings.fOwnWindows = TRUE;
    g_settings.fFoldersInExplorer = FALSE;
    g_settings.nNoteMinutes = 0;
    g_settings.nGroupOrder = GROUPS_BYNAME;
    g_settings.nMenuGroups = MENUGROUPS_DEFAULT;
    g_settings.fWorkspaces = FALSE;
    Workspaces_OnSetting();
    for (i = WORKSPACE_DEFAULT + 1; i <= WORKSPACES_MAX; i++)
    {
        Settings_GetWorkspaceName(i, szName, ARRAYSIZE(szName));
        if (szName[0] != L'\0')
            Settings_SetWorkspaceName(i, NULL);
    }
    for (i = 0; i < ARRAYSIZE(c_apszSections); i++)
        ForgetSection(c_apszSections[i]);
    for (i = 0; i < g_model.cGroups; i++)
        g_model.ppGroups[i]->cVisits = 0;
    Workspace_Reload(NULL, FALSE);

    for (i = 0; i < g_model.cGroups; i++)
    {
        PMGROUP *pg = g_model.ppGroups[i];

        if (pg->pszRel[0] != L'\0' && pg->hwnd != NULL && !IsIconic(pg->hwnd))
            ShowWindow(pg->hwnd, SW_MINIMIZE);
    }

    SetActiveWindow(g_hwndFrame);

    pgMain = Group(Str_Load(IDS_MAINGROUP));
    if (pgMain != NULL)
        Workspace_OpenGroup(pgMain, 0);

    Pump();

    ZeroMemory(&g_outside, sizeof(g_outside));
    g_outside.crPicked = CLR_DEFAULT;
    g_outside.power.BatteryFlag = 0x80;     /* a computer without one */
    g_outside.nAnswer = IDOK;
}
