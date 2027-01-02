/*
 * FRAME.C
 *   The main window: the menu, the bar under it and the MDI client that
 *   holds the group windows. Every command of the program arrives here.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "flatbutton.h"
#include "frame.h"
#include "aboutdlg.h"
#include "actions.h"
#include "apphost.h"
#include "apps.h"
#include "desktop.h"
#include "appwatch.h"
#include "clock.h"
#include "a11y.h"
#include "dialogs.h"
#include "dictation.h"
#include "diskwatch.h"
#include "drives.h"
#include "exitwin.h"
#include "desks.h"
#include "explorerwin.h"
#include "follow.h"
#include "hotkeys.h"
#include "group.h"
#include "grouporder.h"
#include "groupops.h"
#include "help.h"
#include "inputpanel.h"
#include "icons.h"
#include "itemops.h"
#include "mediakeys.h"
#include "notify.h"
#include "rundlg.h"
#include "search.h"
#include "setfind.h"
#include "settings.h"
#include "settingsdlg.h"
#include "shell.h"
#include "shortcutkeys.h"
#include "startup.h"
#include "switcher.h"
#include "sysint.h"
#include "toast.h"
#include "toastact.h"
#include "wifidlg.h"
#include "toolbar.h"
#include "traydlg.h"
#include "update.h"
#include "util.h"
#include "wayback.h"
#include "winkey.h"
#include "workspace.h"
#include "workspaces.h"
#include "deskmenu.h"
#include "dpi.h"
#include "backdrop.h"
#include "groupcolor.h"
#include "groupicon.h"
#include "exportwiz.h"
#include "importwiz.h"
#include "icons.h"
#include "parcel.h"
#include "itemorder.h"
#include "pasteitems.h"

#define STUCK_MS            5000    /* after which another PMShell takes over */
#define FRAME_CX_DEFAULT    800
#define FRAME_CY_DEFAULT    600
#define IDC_MDICLIENT       1

/* Sent by the frame to itself when a menu has closed. */
#define FM_MENUCLOSED       (WM_APP + 1)

static const WCHAR c_szFrameClass[] = L"PMShellFrame";

/* Where the keyboard was when the frame last stopped being the active window. */
static HWND s_hwndLastFocus;

/* A dialog is open that may lead to another group: the keyboard waits for what is chosen, and nobody hears of the group before. */
static BOOL s_fHoldFocus;

/* ---- Settings ---- */

static void UpdateOptionChecks(HWND hwnd)
{
    HMENU hMenu = GetMenu(hwnd);

    CheckMenuItem(hMenu, IDM_OPTIONS_MINONRUN, g_settings.fMinOnRun ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(hMenu, IDM_OPTIONS_SAVEONEXIT, g_settings.fSaveOnExit ? MF_CHECKED : MF_UNCHECKED);
}

static void ToggleOption(HWND hwnd, BOOL *pfOption)
{
    *pfOption = !*pfOption;
    if (!Settings_SaveOptions())
        Settings_TellNotSaved(hwnd);
    UpdateOptionChecks(hwnd);
}

/*
 * Beside Explorer the File menu ends with Exit. When PMShell is the shell
 * there is nothing to exit to, and Exit Windows stands in its place.
 */
static void UpdateExitItem(HWND hwnd)
{
    HMENU hMenu = GetMenu(hwnd);
    BOOL fShell = g_sysint.IsShell();
    UINT idOld = fShell ? IDM_FILE_EXIT : IDM_FILE_EXITWINDOWS;

    if (GetMenuState(hMenu, idOld, MF_BYCOMMAND) != (UINT)-1)
        ModifyMenuW(hMenu, idOld, MF_BYCOMMAND | MF_STRING, fShell ? IDM_FILE_EXITWINDOWS : IDM_FILE_EXIT,
            Str_Load(fShell ? IDS_EXITWINDOWS : IDS_EXITITEM));
}

/* Remembers where the frame is, where the group windows are and which of them are open. */
static BOOL SaveWindows(HWND hwnd)
{
    BOOL fSaved = Settings_SaveFramePlacement(hwnd);

    Workspace_SaveStates();
    Workspace_SaveWindows();
    return fSaved;
}

/* The same when PMShell ends, as far as the settings say so. */
static void SaveAtEnd(HWND hwnd)
{
    if (g_settings.fSaveOnExit)
    {
        Settings_SaveFramePlacement(hwnd);
        Workspace_SaveWindows();
    }
    if (g_settings.nStartGroups == STARTGROUPS_LAST)
        Workspace_SaveStates();
}

/* The order of the current group is marked on the menu; results of a search have none to choose. */
static void MarkItemOrder(HMENU hMenu)
{
    const PMGROUP *pg = Workspace_GetActive();
    BOOL fHas = pg != NULL && !pg->fResults;
    int nOrder = fHas ? ItemOrder_Get(pg) : -1;
    int i;

    for (i = 0; i < ITEMS_ORDERS; i++)
    {
        CheckMenuItem(hMenu, IDM_ITEMS_NAME + (UINT)i, MF_BYCOMMAND | (i == nOrder ? MF_CHECKED : MF_UNCHECKED));
        EnableMenuItem(hMenu, IDM_ITEMS_NAME + (UINT)i, MF_BYCOMMAND | (fHas ? MF_ENABLED : MF_GRAYED));
    }
}

/* ---- Commands ---- */

/* A group picked from the Window menu is opened, not only made current. */
static void OnWindowMenuChoice(UINT id)
{
    PMGROUP *pg = GroupOrder_FromMenu(id);

    if (pg != NULL)
        Workspace_VisitGroup(pg);
}

static void RestoreFocus(HWND hwnd);

/* After such a dialog: if nothing else has the keyboard now, back to where it was. */
static void LetFocusGo(HWND hwnd)
{
    s_fHoldFocus = FALSE;
    if (GetFocus() == hwnd)
        RestoreFocus(hwnd);
}

/* F6: the list of all groups, and on to the one the user chooses. */
static void ShowGroupList(HWND hwnd)
{
    PMGROUP *pg;

    s_fHoldFocus = TRUE;
    pg = Dlg_ChooseGroup(hwnd, Workspace_GetActive());

    /* A group may have come, gone or got another name there. */
    Icons_Update();
    if (pg != NULL)
        Workspace_VisitGroup(pg);
    LetFocusGo(hwnd);
}

/* The little house. Main is always there, see startmenu.h. */
static void GoHome(void)
{
    PMGROUP *pg = Model_FindGroup(&g_model, L"");

    if (pg != NULL)
        Workspace_OpenGroup(pg, -1);
}

static void GoToDesktop(void)
{
    PMGROUP *pg = Desktop_GetGroup();

    if (pg != NULL)
        Workspace_VisitGroup(pg);
}

/* F3. The same settings are on the Options menu, whose marks must follow. */
static void ShowSettings(HWND hwnd)
{
    BOOL fChanged;

    s_fHoldFocus = TRUE;
    fChanged = SettingsDlg_Show(hwnd);
    if (!IsWindow(hwnd))
        return;     /* PMShell starts again */
    LetFocusGo(hwnd);
    if (!fChanged)
        return;

    UpdateOptionChecks(hwnd);
    Icons_Update();
}

static int s_cCommands;     /* commands under way; they hold on to items, which must stay where they are */

/* It comes up where the menu was that it was chosen in. */
static void ShowDesktopMenu(HWND hwnd)
{
    const PMGROUP *pg = Workspace_GetActive();
    POINT pt = { 0, 0 };

    if (pg != NULL && pg->hwnd != NULL)
        GroupWnd_GetMenuPoint(pg, &pt);
    DeskMenu_Show(hwnd, pt);
}

/* TRUE if the command was one of ours. */
static BOOL DoCommand(HWND hwnd, UINT id)
{
    WCHAR szTold[MAX_PATH + 64];

    switch (id)
    {
    case IDM_FILE_NEW_GROUP:    Groups_New(hwnd);                   break;
    case IDM_FILE_NEW_ITEM:     Items_New(hwnd);                    break;
    case IDM_FILE_PASTE:        PasteItems_Paste(hwnd);             break;
    case IDM_FILE_OPEN:         Items_Open(hwnd, LAUNCH_NORMAL);    break;
    case IDM_FILE_OPENADMIN:    Items_Open(hwnd, LAUNCH_ADMIN);     break;
    case IDM_FILE_OPENMIN:      Items_Open(hwnd, LAUNCH_MINIMIZED); break;
    case IDM_FILE_MOVE:         Items_MoveOrCopy(hwnd, TRUE);       break;
    case IDM_FILE_COPY:         Items_MoveOrCopy(hwnd, FALSE);      break;
    case IDM_FILE_DELETE:
    case IDM_FILE_DESTROY:
        if (!Groups_IsMeant())
            Items_Delete(hwnd, id == IDM_FILE_DESTROY);
        else if (id == IDM_FILE_DESTROY || !Workspaces_TakeOutGroup(hwnd, Workspace_GetActive(), szTold, ARRAYSIZE(szTold)))
            Groups_Delete(hwnd, Workspace_GetActive(), id == IDM_FILE_DESTROY);
        else if (szTold[0] != L'\0')
            Search_Tell(szTold);
        break;

    case IDM_FILE_RENAME:
        if (Groups_IsMeant())
            Groups_Rename(hwnd, Workspace_GetActive());
        else
            Items_Rename(hwnd);
        break;

    case IDM_FILE_NUMBER:       Items_ChooseNumber(hwnd);           break;
    case IDM_FILE_GROUPICON:    GroupIcon_Choose(hwnd, Workspace_GetActive());     break;
    case IDM_FILE_IMPORT:       ImportWiz_Show(hwnd);               break;
    case IDM_FILE_DESKMENU:     ShowDesktopMenu(hwnd);              break;
    case IDM_FILE_EXPORT:       ExportWiz_Show(hwnd);               break;
    case IDM_FILE_GROUPCOLOR:   GroupColor_Choose(hwnd, Workspace_GetActive());    break;
    case IDM_FILE_RENAMEGROUP:  Groups_Rename(hwnd, Workspace_GetActive());        break;
    case IDM_FILE_DELETEGROUP:  Groups_Delete(hwnd, Workspace_GetActive(), FALSE); break;

    case IDM_FILE_PROPS:
        if (Groups_IsMeant())
            Groups_Rename(hwnd, Workspace_GetActive());
        else
            Items_Properties(hwnd);
        break;

    case IDM_FILE_FIND:         Search_Focus();                     break;
    case IDM_FILE_FINDCLOSE:    Search_Cancel();                    break;
    case IDM_FILE_RUN:          g_sysint.ShowRunDialog(hwnd);       break;
    case IDM_FILE_REFRESH:      Workspace_Reload(NULL, FALSE);            break;
    case IDM_FILE_FILEMANAGER:  Items_OpenFileManager(hwnd);        break;
    case IDM_FILE_EXITWINDOWS:  ExitWin_Ask(hwnd);                  break;
    case IDM_FILE_EXIT:         SendMessageW(hwnd, WM_CLOSE, 0, 0); break;

    case IDM_OPTIONS_MINONRUN:   ToggleOption(hwnd, &g_settings.fMinOnRun);   break;
    case IDM_OPTIONS_SAVEONEXIT: ToggleOption(hwnd, &g_settings.fSaveOnExit); break;
    case IDM_OPTIONS_SAVENOW:
        if (!SaveWindows(hwnd))
            Settings_TellNotSaved(hwnd);
        Settings_KeepGroupStates();
        break;

    case IDM_OPTIONS_SETTINGS:   ShowSettings(hwnd);                          break;

    case IDM_WINDOW_GROUPS:       ShowGroupList(hwnd);                                         break;
    case IDM_WINDOW_NEXT:         Workspace_Step(FALSE);                                       break;
    case IDM_WINDOW_PREVIOUS:     Workspace_Step(TRUE);                                        break;
    case IDM_ITEMS_NAME:
    case IDM_ITEMS_NAMEBACK:
    case IDM_ITEMS_OPENED:
    case IDM_ITEMS_OWN:           Items_SortBy(hwnd, (int)(id - IDM_ITEMS_NAME));              break;
    case IDM_ITEMS_UP:            Items_MoveInGroup(hwnd, TRUE);                               break;
    case IDM_ITEMS_DOWN:          Items_MoveInGroup(hwnd, FALSE);                              break;
    case IDM_WORKSPACE_NEW:       Workspaces_New(hwnd);                                        break;
    case IDM_WORKSPACE_GROUPS:    Workspaces_ChooseGroups(hwnd);                               break;
    case IDM_WORKSPACE_RENAME:    Workspaces_Rename(hwnd);                                     break;
    case IDM_WORKSPACE_ORDER:   Workspaces_ChooseOrder(hwnd);                       break;
    case IDM_WORKSPACE_DELETE:    Workspaces_Delete(hwnd);                                     break;
    case IDM_ACTION_TRAYICONS:    TrayDlg_ShowIcons(hwnd);                                     break;
    case IDM_ACTION_NOTES:        TrayDlg_ShowNotes(hwnd);                                     break;
    case IDM_ACTION_HOME:         GoHome();                                                    break;
    case IDM_ACTION_DESKTOP:      GoToDesktop();                                               break;
    case IDM_ACTION_TASKS:        Switcher_Step(1, TRUE);                                      break;
    case IDM_ACTION_DESKS:        Desks_AskMenu();                                             break;
    case IDM_WINDOW_NEWDESK:      Desks_New();                                                 break;
    case IDM_WINDOW_CASCADE:      SendMessageW(g_hwndMDI, WM_MDICASCADE, 0, 0);                break;
    case IDM_WINDOW_TILE:         SendMessageW(g_hwndMDI, WM_MDITILE, MDITILE_HORIZONTAL, 0);  break;
    case IDM_WINDOW_ARRANGEICONS: Icons_Update();                                              break;

    case IDM_HELP_KEYS:
        Help_ShowKeys(hwnd);
        break;

    case IDM_HELP_TOPICS:
        Help_ShowTopics(hwnd);
        break;

    case IDM_HELP_RESTART:
        Frame_Restart();
        break;

    case IDM_HELP_UPDATE:
        if (Update_Ask(hwnd, NULL))
            Frame_Restart();
        break;

    case IDM_HELP_ABOUT:
        AboutDlg_Show(hwnd);
        break;

    default:
        if (id < IDM_WORKSPACE_FIRST || id >= IDM_WORKSPACE_FIRST + WORKSPACES_MAX)
            return FALSE;
        Workspaces_Go(id - IDM_WORKSPACE_FIRST + 1);
        break;
    }

    return TRUE;
}

static BOOL OnCommand(HWND hwnd, UINT id)
{
    BOOL fOurs;

    /* While the box of one command is open another would take its items away from under it. */
    if (s_cCommands != 0 && !IsWindowEnabled(hwnd))
    {
        if (id != IDM_WINDOW_GROUPS && Dlg_LeaveGroups())
            PostMessageW(hwnd, WM_COMMAND, id, 0);
        else
            SetForegroundWindow(GetLastActivePopup(hwnd));
        return TRUE;
    }

    Frame_Hold(TRUE);
    fOurs = DoCommand(hwnd, id);
    Frame_Hold(FALSE);
    return fOurs;
}

void Frame_Hold(BOOL fHold)
{
    s_cCommands += fHold ? 1 : -1;
    if (s_cCommands == 0)
        Search_ShowPutOff();
}

/* ---- Messages ---- */

static BOOL OnCreate(HWND hwnd)
{
    CLIENTCREATESTRUCT ccs;

    g_hwndFrame = hwnd;

    /* The MDI client would put nine groups on the Window menu, never more; we do it, see grouporder.h. */
    ccs.hWindowMenu = NULL;
    ccs.idFirstChild = IDM_WINDOW_CHILDSTART;

    g_hwndMDI = CreateWindowExW(WS_EX_CLIENTEDGE, L"MDICLIENT", NULL,
        WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_HSCROLL | WS_VSCROLL,
        0, 0, 0, 0, hwnd, (HMENU)(UINT_PTR)IDC_MDICLIENT, g_hInst, &ccs);

    if (g_hwndMDI == NULL || !Icons_Create(hwnd) || !Toolbar_Create(hwnd))
        return FALSE;

    Backdrop_Attach(g_hwndMDI);
    UpdateOptionChecks(hwnd);
    return TRUE;
}

/*
 * Windows gives the keyboard to the frame itself whenever the frame
 * becomes active again, after a dialog or after another program. The
 * frame hands it back to the control that had it, so that the user
 * returns to where they were; failing that, to the current group.
 */
static void RestoreFocus(HWND hwnd)
{
    HWND hwndLast = s_hwndLastFocus;
    PMGROUP *pg = Workspace_GetActive();

    if (s_fHoldFocus)
        return;
    s_hwndLastFocus = NULL;

    /* The list of the current group has a way of its own to take the keyboard. */
    if (hwndLast != NULL && (pg == NULL || hwndLast != pg->hwndList) && IsWindow(hwndLast) && IsChild(hwnd, hwndLast) &&
        IsWindowVisible(hwndLast) && IsWindowEnabled(hwndLast))
        SetFocus(hwndLast);
    else
        Workspace_FocusActive();
}

/* The bar lies across the top; the groups take the rest, with the minimized ones below. */
static void OnSize(int cx, int cy)
{
    int cyBar = Toolbar_Layout(cx);

    RECT rc;

    SetRect(&rc, 0, cyBar, cx, max(cyBar, cy));
    Icons_Layout(&rc);
}

/* FALSE if the sender is to open the file itself. */
static BOOL OnCopyData(const COPYDATASTRUCT *pcds)
{
    const WCHAR *pszFile = (const WCHAR *)pcds->lpData;
    DWORD cch = pcds->cbData / sizeof(WCHAR);

    return pcds->dwData == COPYDATA_OPENAPP && pszFile != NULL && cch > 0 && cch <= MAX_PATH && pszFile[cch - 1] == L'\0' &&
        Apps_OpenIfApp(pszFile);
}

static BOOL IsInMenu(void)
{
    GUITHREADINFO gti;

    gti.cbSize = sizeof(gti);
    return GetGUIThreadInfo(GetCurrentThreadId(), &gti) && (gti.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_INMOVESIZE));
}

static LRESULT CALLBACK FrameWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    WCHAR szNumber[16];
    LRESULT lResult;
    void *pvParcel;

    if (MediaKeys_OnMessage(uMsg, wParam, lParam))
        return 0;

    switch (uMsg)
    {
    case WM_CREATE:
        return OnCreate(hwnd) ? 0 : -1;

    case WM_SIZE:
        /* Not passed on: the default would lay the MDI client over the bar. */
        if (wParam != SIZE_MINIMIZED)
            OnSize(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_ACTIVATE:
        /* Losing the active state: note where the keyboard is, to come back to. */
        if (LOWORD(wParam) == WA_INACTIVE)
        {
            HWND hwndFocus = GetFocus();

            if (hwndFocus != NULL && IsChild(hwnd, hwndFocus))
                s_hwndLastFocus = hwndFocus;
        }
        break;

    case WM_ACTIVATEAPP:
        /* The user may have saved a file there in the meantime. */
        if (wParam && s_cCommands == 0 && IsWindowEnabled(hwnd))
            Items_UpdateDesktop();
        if (!wParam)
        {
            Follow_OnLeave();
            if (s_cCommands == 0)
                Items_SortOpened();
            WayBack_Forget();
        }
        break;

    case WM_SETCURSOR:
        /* A click beside the list on F6, which Windows would only answer with a sound. */
        if ((short)LOWORD(lParam) == HTERROR && HIWORD(lParam) == WM_LBUTTONDOWN && Dlg_LeaveGroups())
            return TRUE;
        break;

    case WM_DISKCHANGED:
        Follow_OnChange(s_cCommands != 0 || !IsWindowEnabled(hwnd) || IsInMenu());
        return 0;

    case WM_SETFOCUS:
        /* The frame never keeps the keyboard. */
        RestoreFocus(hwnd);
        return 0;

    case WM_COMMAND:
    {
        UINT id = LOWORD(wParam);

        if (id >= IDM_WINDOW_CHILDSTART && id <= IDM_WINDOW_CHILDEND)
        {
            OnWindowMenuChoice(id);
            return 0;
        }

        if (Search_OnCommand(id, HIWORD(wParam)) || OnCommand(hwnd, id))
            return 0;
        break;
    }

    case WM_CONTEXTMENU:
        /* From a minimized group: the keyboard is on the MDI client then. */
        if ((HWND)wParam == g_hwndMDI && lParam == -1 && Workspace_GetActive() != NULL)
        {
            GroupWnd_ShowMenu(Workspace_GetActive(), lParam);
            return 0;
        }
        break;

    case WM_EXITMENULOOP:
        /* Later: a screen reader is still leaving the menu. */
        PostMessageW(hwnd, FM_MENUCLOSED, 0, 0);
        break;

    case FM_MENUCLOSED:
        /*
         * On a minimized group the keyboard is on the MDI client, but a
         * screen reader that looks for it finds the icon inside, and then
         * hears nothing of the names the client is given.
         */
        if (GetFocus() == g_hwndMDI)
            A11y_TellFocus(g_hwndMDI);
        Actions_TellFocus();
        return 0;

    case WM_INITMENUPOPUP:
        /* By a command it has: a maximized group puts a menu of its own before the others. */
        if (GetMenuState((HMENU)wParam, IDM_WINDOW_CASCADE, MF_BYCOMMAND) != (UINT)-1)
            GroupOrder_FillMenu((HMENU)wParam, Workspace_GetActive());
        if (GetMenuState((HMENU)wParam, IDM_WORKSPACE_NEW, MF_BYCOMMAND) != (UINT)-1)
            Workspaces_FillMenu((HMENU)wParam);
        if (GetMenuState((HMENU)wParam, IDM_ITEMS_NAME, MF_BYCOMMAND) != (UINT)-1)
            MarkItemOrder((HMENU)wParam);
        break;

    case WM_INITMENU:
        UpdateExitItem(hwnd);
        EnableMenuItem((HMENU)wParam, IDM_WINDOW_NEWDESK, MF_BYCOMMAND |
            (g_sysint.IsShell() && g_settings.nDesksMost > 1 ? MF_ENABLED : MF_GRAYED));
        /* Beside Explorer these keys are its own. */
        EnableMenuItem((HMENU)wParam, IDM_FILE_NUMBER, MF_BYCOMMAND |
            (g_sysint.IsShell() && !Groups_IsMeant() ? MF_ENABLED : MF_GRAYED));
        break;

    case WM_HELP:
        /* F1 while a menu is open. */
        if (((const HELPINFO *)lParam)->iContextType == HELPINFO_MENUITEM)
        {
            EndMenu();
            Help_ShowCommand(hwnd, (UINT)((const HELPINFO *)lParam)->iCtrlId);
            return TRUE;
        }
        break;

    case WM_DPICHANGED:
        {
            /* Where Windows wants it is at an address in the message, which another program can send as well. So it is
               worked out here: as large to the eye as before, and not if that brought it to another screen. */
            UINT nDpi = LOWORD(wParam), nWas = max(1, Dpi_Get());
            RECT rcNew, rc;
            UINT i;

            if (!Windows_IsAtLeast(6, 3) || !Dpi_IsOne(nDpi))
                return 0;
            GetWindowRect(hwnd, &rcNew);
            rcNew.right = rcNew.left + MulDiv(rcNew.right - rcNew.left, (int)nDpi, (int)nWas);
            rcNew.bottom = rcNew.top + MulDiv(rcNew.bottom - rcNew.top, (int)nDpi, (int)nWas);
            if (IsIconic(hwnd) || IsZoomed(hwnd) ||
                MonitorFromRect(&rcNew, MONITOR_DEFAULTTONEAREST) != MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST))
                GetWindowRect(hwnd, &rcNew);
            Dpi_Set(nDpi);
            Toolbar_OnNewDpi(hwnd);
            Icons_OnNewSizes();
            for (i = 0; i < g_model.cGroups; i++)
                GroupWnd_UpdateIcon(g_model.ppGroups[i]);
            SetWindowPos(hwnd, NULL, rcNew.left, rcNew.top, rcNew.right - rcNew.left, rcNew.bottom - rcNew.top,
                SWP_NOZORDER | SWP_NOACTIVATE);

            /* Also if it has the same size in the end. */
            GetClientRect(hwnd, &rc);
            OnSize(rc.right, rc.bottom);
            Icons_Update();
            Frame_UpdateLooks();
        }
        return 0;

    case WM_TIMER:
        if (Search_OnTimer((UINT_PTR)wParam) || AppWatch_OnTimer((UINT_PTR)wParam) || Clock_OnTimer((UINT_PTR)wParam) ||
            Follow_OnTimer((UINT_PTR)wParam) || Update_OnTimer((UINT_PTR)wParam))
            return 0;
        break;

    case WM_CTLCOLORSTATIC:
    {
        HBRUSH hbr = Search_OnColor((HWND)lParam, (HDC)wParam);

        if (hbr != NULL)
            return (LRESULT)hbr;
        break;
    }

    case WM_SETTINGCHANGE:
        if (lParam != 0 && lstrcmpiW((const WCHAR *)lParam, L"Environment") == 0)
            g_sysint.UpdateEnvironment();
        Clock_Update();
        Icons_OnNewSizes();
        if (wParam == SPI_SETHIGHCONTRAST)
            Frame_UpdateLooks();
        break;

    case WM_SYSCOLORCHANGE:
        /* High contrast too: it goes on and off while PMShell runs. */
        Frame_UpdateLooks();
        break;

    case WM_TIMECHANGE:
        Clock_Update();
        break;

    case WM_DRAWITEM:
        /* The Groups button is the only thing in this window that is drawn here. */
        if (((const DRAWITEMSTRUCT *)lParam)->CtlID != IDM_WINDOW_GROUPS ||
            ((const DRAWITEMSTRUCT *)lParam)->hwndItem != GetDlgItem(hwnd, IDM_WINDOW_GROUPS))
            break;
        FlatButton_Draw((const DRAWITEMSTRUCT *)lParam);
        return TRUE;

    case WM_NOTIFY:
        if (RunDlg_OnNotify(lParam, &lResult))
            return lResult;
        break;

    case WM_COPYDATA:
        return OnCopyData((const COPYDATASTRUCT *)lParam);

    case WM_QUERYENDSESSION:
        /* However it ends: a program may ask whether to save, and has to be seen for that. */
        Desks_ShowAll();
        break;

    case WM_ENDSESSION:
        if (wParam)
            SaveAtEnd(hwnd);
        return 0;

    case WM_WINKEY:
        /* It may be watched for no other reason than to keep Start shut. */
        WinKey_OnTap();
        return 0;

    case WM_DEVICECHANGE:
        Drives_OnChange(wParam, lParam);
        break;

    case WM_TOAST:
        pvParcel = Parcel_Take(hwnd, uMsg, lParam);
        if (pvParcel != NULL)
            Notify_ShowToast((const NOTE *)pvParcel);
        Mem_Free(pvParcel);
        return 0;

    case WM_EXPLORERFILE:
        return ExplorerWin_OnFile();

    case WM_OPENWIFI:
        WifiDlg_Show();
        return 0;

    case WM_TOASTFAILED:
        pvParcel = Parcel_Take(hwnd, uMsg, lParam);
        if (pvParcel != NULL)
            Notify_OpenApp((const WCHAR *)pvParcel);
        Mem_Free(pvParcel);
        return 0;

    case WM_UPDATEICONS:
        Icons_Update();
        return 0;

    case WM_HOSTKEYS:
        Desks_HoldKeys(wParam != 0);
        return 0;

    case WM_APPFAILED:
        wnsprintfW(szNumber, ARRAYSIZE(szNumber), L"%u", (UINT)wParam);
        Msg_Show(hwnd, IDS_APPFAIL, szNumber, NULL, MB_OK | MB_ICONEXCLAMATION);
        return 0;

    case WM_PANELFAILED:
        InputPanel_OnFailed((int)wParam);
        return 0;

    case WM_DICTATION:
        Dictation_On((int)wParam);
        return 0;

    case WM_STARTUPGOON:
        Startup_GoOn();
        return 0;

    case WM_SHORTCUTKEYS:
        ShortcutKeys_OnRead(Parcel_Take(hwnd, uMsg, lParam));
        return 0;

    case WM_SETTINGSREAD:
        Search_OnSettingsRead(Parcel_Take(hwnd, uMsg, lParam), s_cCommands != 0);
        return 0;

    case WM_HOTKEY:
        HotKeys_On((int)wParam);
        return 0;

    case WM_CLOSE:
        /* Without its shell the session would be an empty screen. */
        if (g_sysint.IsShell())
        {
            ExitWin_Ask(hwnd);
            return 0;
        }

        SaveAtEnd(hwnd);
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefFrameProcW(hwnd, g_hwndMDI, uMsg, wParam, lParam);
}

/* ---- For the rest of the program ---- */

void Frame_Restart(void)
{
    SaveAtEnd(g_hwndFrame);
    Shell_WantRestart();
    DestroyWindow(g_hwndFrame);
}

void Frame_UpdateLooks(void)
{
    Backdrop_Update();
    GroupWnd_UpdateLooks();
    Icons_Repaint();
}

void Frame_ForgetFocus(void)
{
    s_hwndLastFocus = NULL;
}

void Frame_SetFocusFor(HWND hwndControl)
{
    s_hwndLastFocus = hwndControl;
}

/*
 * A PMShell that does not answer is of no use to the user, who has just
 * started another. It makes way; there is nothing in it to be lost.
 */
static BOOL EndIfStuck(HWND hwnd)
{
    DWORD_PTR dwUnused;
    DWORD idProcess = 0;
    HANDLE hProcess;
    BOOL fEnded;

    /* Twice: it may be waiting for a disk that wakes up. */
    if (SendMessageTimeoutW(hwnd, WM_NULL, 0, 0, SMTO_NORMAL, STUCK_MS, &dwUnused) ||
        SendMessageTimeoutW(hwnd, WM_NULL, 0, 0, SMTO_NORMAL, STUCK_MS, &dwUnused))
        return FALSE;

    GetWindowThreadProcessId(hwnd, &idProcess);
    hProcess = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, idProcess);
    if (hProcess == NULL)
        return FALSE;

    fEnded = TerminateProcess(hProcess, 1) && WaitForSingleObject(hProcess, STUCK_MS) == WAIT_OBJECT_0;
    CloseHandle(hProcess);
    return fEnded;
}

HWND Frame_Find(void)
{
    return FindWindowW(c_szFrameClass, NULL);
}

BOOL Frame_ActivatePrevious(void)
{
    HWND hwnd = Frame_Find();

    if (hwnd == NULL || EndIfStuck(hwnd))
        return FALSE;

    if (IsIconic(hwnd))
        ShowWindow(hwnd, SW_RESTORE);

    SetForegroundWindow(hwnd);
    return TRUE;
}

BOOL Frame_Create(void)
{
    WNDCLASSEXW wc;
    RECT rcClient;

    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = FrameWndProc;
    wc.hInstance = g_hInst;
    wc.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(IDI_APP));
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszMenuName = MAKEINTRESOURCEW(IDM_MAIN);
    wc.lpszClassName = c_szFrameClass;

    if (!RegisterClassExW(&wc))
        return FALSE;

    /* Made hidden: the groups are put in before anyone sees or hears it. */
    if (CreateWindowExW(0, c_szFrameClass, Str_Load(IDS_APPTITLE),
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, FRAME_CX_DEFAULT, FRAME_CY_DEFAULT,
        NULL, NULL, g_hInst, NULL) == NULL)
        return FALSE;

    /*
     * A hidden window is not told its size, and the group windows take
     * theirs from the MDI client. So the frame is put where it was left
     * and laid out now, or the first groups would be made for a client
     * of no size at all.
     */
    if (g_settings.fHavePlacement)
    {
        const RECT *prc = &g_settings.wpFrame.rcNormalPosition;

        SetWindowPos(g_hwndFrame, NULL, prc->left, prc->top,
            prc->right - prc->left, prc->bottom - prc->top, SWP_NOZORDER | SWP_NOACTIVATE);
    }

    Window_LetEveryoneIn(g_hwndFrame);
    GetClientRect(g_hwndFrame, &rcClient);
    OnSize(rcClient.right, rcClient.bottom);
    return TRUE;
}

void Frame_Show(void)
{
    if (g_settings.fHavePlacement)
        SetWindowPlacement(g_hwndFrame, &g_settings.wpFrame);
    else
        ShowWindow(g_hwndFrame, SW_SHOWNORMAL);

    UpdateWindow(g_hwndFrame);
}
