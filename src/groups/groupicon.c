/*
 * GROUPICON.C
 *   The picture of a group.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "groupicon.h"
#include "a11y.h"
#include "dpi.h"
#include "group.h"
#include "photoicon.h"
#include "settings.h"
#include "sysint.h"
#include "util.h"

/* Those to choose from. The settings have the word, so that a list in another order does no harm. */
static const struct {
    UINT idIcon;
    UINT idsName;
    const WCHAR *pszWord;
} c_aPictures[] = {
    { IDI_GROUP,     IDS_PIC_GROUP,     L"group" },
    { IDI_WINDOW,    IDS_PIC_WINDOW,    L"window" },
    { IDI_TOOLBOX,   IDS_PIC_TOOLBOX,   L"toolbox" },
    { IDI_STARTUP,   IDS_PIC_STARTUP,   L"startup" },
    { IDI_DICE,      IDS_PIC_DICE,      L"dice" },
    { IDI_CASSETTE,  IDS_PIC_CASSETTE,  L"cassette" },
    { IDI_BRIEFCASE, IDS_PIC_BRIEFCASE, L"briefcase" },
    { IDI_EAR,       IDS_PIC_EAR,       L"ear" },
    { IDI_GLASS,     IDS_PIC_GLASS,     L"glass" },
    { IDI_NETWORK,   IDS_PIC_NETWORK,   L"network" },
    { IDI_MIC,       IDS_PIC_MIC,       L"microphone" },
    { IDI_GLOBE,     IDS_PIC_GLOBE,     L"globe" },
    { IDI_LETTER,    IDS_PIC_LETTER,    L"letter" },
    { IDI_PALETTE,   IDS_PIC_PALETTE,   L"palette" },
    { IDI_STAR,      IDS_PIC_STAR,      L"star" },
    { IDI_DESKTOP,   IDS_PIC_DESKTOP,   L"desktop" },
    { IDI_TELEPHONE, IDS_PIC_TELEPHONE, L"telephone" },
    { IDI_FLOPPY,    IDS_PIC_FLOPPY,    L"floppy" },
    { IDI_GEAR,      IDS_PIC_GEAR,      L"gear" },
    { IDI_BOOKMARK,  IDS_PIC_BOOKMARK,  L"bookmark" },
    { IDI_YOYO,      IDS_PIC_YOYO,      L"yoyo" },
    { IDI_LAMP,      IDS_PIC_LAMP,      L"lamp" },
    { IDI_CDCASE,    IDS_PIC_CDCASE,    L"cdcase" },
    { IDI_NEWSPAPER, IDS_PIC_NEWSPAPER, L"newspaper" },
    { IDI_KEY,       IDS_PIC_KEY,       L"key" },
    { IDI_CUP,       IDS_PIC_CUP,       L"cup" },
    { IDI_CAMERA,    IDS_PIC_CAMERA,    L"camera" },
    { IDI_NOTE,      IDS_PIC_NOTE,      L"note" },
};

/* Words in the name of a folder; the first that fits. Windows has its own in English on the disk, whatever it shows. */
static const struct {
    const WCHAR *pszPart;
    UINT idIcon;
} c_aParts[] = {
    { L"Startup",        IDI_STARTUP },
    { L"Accessibility",  IDI_EAR },
    { L"Screen Reader",  IDI_EAR },
    { L"NVDA",           IDI_EAR },
    { L"JAWS",           IDI_EAR },
    { L"Accessories",    IDI_TOOLBOX },
    { L"Administrative", IDI_BRIEFCASE },
    { L"System Tools",   IDI_BRIEFCASE },
    { L"Speech",         IDI_MIC },
    { L"Game",           IDI_DICE },
    { L"Multimedia",     IDI_CASSETTE },
    { L"Entertainment",  IDI_CASSETTE },
    { L"Music",          IDI_CASSETTE },
    { L"Audio",          IDI_CASSETTE },
    { L"Internet",       IDI_GLOBE },
    { L"Network",        IDI_NETWORK },
    { L"Communication",  IDI_NETWORK },
    { L"Office",         IDI_LETTER },
    { L"Graphics",       IDI_PALETTE },
    { L"Paint",          IDI_PALETTE },
};

UINT GroupIcon_GetOwn(const PMGROUP *pg)
{
    UINT i;

    if (pg->fResults)
        return IDI_GLASS;
    if (pg->fDesktop)
        return IDI_DESKTOP;
    if (pg->pszRel[0] == L'\0')
        return IDI_WINDOW;

    for (i = 0; i < ARRAYSIZE(c_aParts); i++)
    {
        if (StrStrIW(PathFindFileNameW(pg->pszRel), c_aParts[i].pszPart) != NULL)
            return c_aParts[i].idIcon;
    }
    return IDI_GROUP;
}

static HICON LoadOwn(UINT idIcon, int cx)
{
    return LoadImageW(g_hInst, MAKEINTRESOURCEW(idIcon), IMAGE_ICON, cx, cx, 0);
}

/* What the settings have is a word of ours, a photo, or "file,number". */
static HICON LoadChosen(const WCHAR *pszChosen, int cx)
{
    WCHAR szFile[MAX_PATH + 16];
    WCHAR szFull[MAX_PATH];
    HICON hIcon = NULL;
    int iIcon;
    UINT i;

    for (i = 0; i < ARRAYSIZE(c_aPictures); i++)
    {
        if (lstrcmpiW(pszChosen, c_aPictures[i].pszWord) == 0)
            return LoadOwn(c_aPictures[i].idIcon, cx);
    }

    if (PhotoIcon_IsOne(pszChosen))
        return PhotoIcon_Load(pszChosen, cx);

    Str_Copy(szFile, ARRAYSIZE(szFile), pszChosen);
    iIcon = PathParseIconLocationW(szFile);

    /* A computer that is off would hold the start up. */
    if (szFile[0] == L'\0' || PathIsNetworkPathW(szFile) || !Path_Expand(szFile, szFull, ARRAYSIZE(szFull)))
        return NULL;
    if (cx > GetSystemMetrics(SM_CXSMICON))
        ExtractIconExW(szFull, iIcon, &hIcon, NULL, 1);
    else
        ExtractIconExW(szFull, iIcon, NULL, &hIcon, 1);
    return hIcon;
}

HICON GroupIcon_Load(const PMGROUP *pg, int cx)
{
    WCHAR szChosen[MAX_PATH + 16] = L"";
    HICON hIcon = NULL;

    if (!pg->fResults)
        Settings_GetGroupIcon(pg->pszRel, szChosen, ARRAYSIZE(szChosen));
    if (szChosen[0] != L'\0')
        hIcon = LoadChosen(szChosen, cx);

    /* Its file may be gone. */
    return hIcon != NULL ? hIcon : LoadOwn(GroupIcon_GetOwn(pg), cx);
}

/* ---- "Change Group Icon" ---- */

typedef struct ICONDATA {
    PMGROUP *pg;
    WCHAR    szFile[MAX_PATH + 16];     /* one out of a file, or "" */
    BYTE    *pbPhoto;                   /* or not NULL: an icon made of the photo szFile, and not kept yet */
    DWORD    cbPhoto;
} ICONDATA;

/* The lines: PMShell's own choice, the pictures, and then the one out of a file, if there is one. */
#define LINE_OWN    0
#define LINE_FILE   (1 + (int)ARRAYSIZE(c_aPictures))

static void AddLine(HWND hwndList, int iLine, const WCHAR *pszName, HICON hIcon)
{
    HIMAGELIST himl = ListView_GetImageList(hwndList, LVSIL_NORMAL);
    LVITEMW lvi;

    ZeroMemory(&lvi, sizeof(lvi));
    lvi.mask = LVIF_TEXT | LVIF_IMAGE;
    lvi.iItem = iLine;
    lvi.pszText = (WCHAR *)pszName;
    /* The line of a file may come again, with another picture. */
    lvi.iImage = ImageList_ReplaceIcon(himl, iLine < ImageList_GetImageCount(himl) ? iLine : -1, hIcon);
    if (hIcon != NULL)
        DestroyIcon(hIcon);
    SendMessageW(hwndList, LVM_INSERTITEMW, 0, (LPARAM)&lvi);
}

/* "Number 3 in shell32.dll", or "Your picture Family" */
static void ShowFile(HWND hwndList, const ICONDATA *pData)
{
    WCHAR szFile[MAX_PATH + 16];
    WCHAR szName[MAX_PATH + 64];
    int cx = GetSystemMetrics(SM_CXICON);
    int iIcon;

    if (pData->pbPhoto != NULL || PhotoIcon_IsOne(pData->szFile))
    {
        PhotoIcon_GetName(pData->szFile, szFile, ARRAYSIZE(szFile));
        wnsprintfW(szName, ARRAYSIZE(szName), Str_Load(IDS_PIC_PHOTO), szFile);
    }
    else
    {
        Str_Copy(szFile, ARRAYSIZE(szFile), pData->szFile);
        iIcon = PathParseIconLocationW(szFile);
        wnsprintfW(szName, ARRAYSIZE(szName), Str_Load(IDS_PIC_FILE), iIcon >= 0 ? iIcon + 1 : -iIcon,
            PathFindFileNameW(szFile));
    }

    ListView_DeleteItem(hwndList, LINE_FILE);
    AddLine(hwndList, LINE_FILE, szName, pData->pbPhoto != NULL ?
        PhotoIcon_Show(pData->pbPhoto, pData->cbPhoto, cx) : LoadChosen(pData->szFile, cx));
}

static void Fill(HWND hwndList, ICONDATA *pData)
{
    int cx = GetSystemMetrics(SM_CXICON);
    WCHAR szChosen[MAX_PATH + 16];
    int iChosen = LINE_OWN;
    UINT i;

    ListView_SetImageList(hwndList, ImageList_Create(cx, cx, ILC_COLOR32 | ILC_MASK, LINE_FILE + 1, 1), LVSIL_NORMAL);
    AddLine(hwndList, LINE_OWN, Str_Load(IDS_PIC_OWN), LoadOwn(GroupIcon_GetOwn(pData->pg), cx));

    Settings_GetGroupIcon(pData->pg->pszRel, szChosen, ARRAYSIZE(szChosen));
    for (i = 0; i < ARRAYSIZE(c_aPictures); i++)
    {
        AddLine(hwndList, 1 + (int)i, Str_Load(c_aPictures[i].idsName), LoadOwn(c_aPictures[i].idIcon, cx));
        if (lstrcmpiW(szChosen, c_aPictures[i].pszWord) == 0)
            iChosen = 1 + (int)i;
    }

    if (iChosen == LINE_OWN && szChosen[0] != L'\0')
    {
        Str_Copy(pData->szFile, ARRAYSIZE(pData->szFile), szChosen);
        ShowFile(hwndList, pData);
        iChosen = LINE_FILE;
    }
    A11y_SelectListItem(hwndList, iChosen);
}

/* One out of a file comes at the end of the list, and is the chosen one. */
static void TakeFile(HWND hwndDlg, ICONDATA *pData, const WCHAR *pszFile, BYTE *pbPhoto, DWORD cbPhoto)
{
    HWND hwndList = GetDlgItem(hwndDlg, IDC_ICONLIST);

    Mem_Free(pData->pbPhoto);
    pData->pbPhoto = pbPhoto;
    pData->cbPhoto = cbPhoto;
    Str_Copy(pData->szFile, ARRAYSIZE(pData->szFile), pszFile);
    ShowFile(hwndList, pData);
    SendMessageW(hwndDlg, WM_NEXTDLGCTL, (WPARAM)hwndList, TRUE);
    A11y_SelectListItem(hwndList, LINE_FILE);
}

/* A photo is not kept before OK. */
static void BrowseForPhoto(HWND hwndDlg, ICONDATA *pData)
{
    WCHAR szFile[MAX_PATH] = L"";
    HCURSOR hcurBefore;
    DWORD cb = 0;
    BYTE *pb;

    if (!g_sysint.PickPicture(hwndDlg, szFile))
        return;

    hcurBefore = SetCursor(LoadCursorW(NULL, IDC_WAIT));
    pb = PhotoIcon_Make(szFile, &cb);
    SetCursor(hcurBefore);
    if (pb == NULL)
        Msg_Show(hwndDlg, IDS_PIC_NOPHOTO, szFile, NULL, MB_OK | MB_ICONEXCLAMATION);
    else
        TakeFile(hwndDlg, pData, szFile, pb, cb);
}

static void Browse(HWND hwndDlg, ICONDATA *pData)
{
    WCHAR szFile[MAX_PATH] = L"%SystemRoot%\\system32\\shell32.dll";
    WCHAR szPicked[MAX_PATH + 16];
    int iIcon = 0;

    if (pData->szFile[0] != L'\0' && pData->pbPhoto == NULL && !PhotoIcon_IsOne(pData->szFile))
    {
        WCHAR szOld[MAX_PATH + 16];

        Str_Copy(szOld, ARRAYSIZE(szOld), pData->szFile);
        iIcon = PathParseIconLocationW(szOld);
        Str_Copy(szFile, ARRAYSIZE(szFile), szOld);
    }

    if (!g_sysint.PickIcon(hwndDlg, szFile, &iIcon))
        return;
    wnsprintfW(szPicked, ARRAYSIZE(szPicked), L"%s,%d", szFile, iIcon);
    TakeFile(hwndDlg, pData, szPicked, NULL, 0);
}

/* FALSE if it could not be kept; then everything is as it was. */
static BOOL Keep(HWND hwndList, const ICONDATA *pData)
{
    int iLine = ListView_GetNextItem(hwndList, -1, LVNI_FOCUSED);
    WCHAR szBefore[MAX_PATH + 16];
    WCHAR szPhoto[MAX_PATH];
    const WCHAR *pszNew = iLine <= LINE_OWN ? NULL : iLine == LINE_FILE ? pData->szFile : c_aPictures[iLine - 1].pszWord;

    if (iLine == LINE_FILE && pData->pbPhoto != NULL)
    {
        if (!PhotoIcon_Save(pData->pbPhoto, pData->cbPhoto, pData->szFile, szPhoto, ARRAYSIZE(szPhoto)))
            return FALSE;
        pszNew = szPhoto;
    }

    /* Each group has a file of its own, so nobody else needs the one from before. */
    Settings_GetGroupIcon(pData->pg->pszRel, szBefore, ARRAYSIZE(szBefore));
    if (!Settings_SetGroupIcon(pData->pg->pszRel, pszNew))
    {
        if (pszNew == szPhoto)
            PhotoIcon_Forget(szPhoto);
        return FALSE;
    }
    if (pszNew == NULL || lstrcmpiW(pszNew, szBefore) != 0)
        PhotoIcon_Forget(szBefore);
    return TRUE;
}

static INT_PTR CALLBACK IconDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    ICONDATA *pData = (ICONDATA *)GetWindowLongPtrW(hwndDlg, DWLP_USER);
    HWND hwndList = GetDlgItem(hwndDlg, IDC_ICONLIST);
    WCHAR szTitle[MAX_PATH + 64];

    switch (uMsg)
    {
    case WM_INITDIALOG:
        if (pData != NULL)
            return TRUE;        /* not from Windows */
        SetWindowLongPtrW(hwndDlg, DWLP_USER, lParam);
        pData = (ICONDATA *)lParam;
        wnsprintfW(szTitle, ARRAYSIZE(szTitle), Str_Load(IDS_PIC_TITLE), pData->pg->pszName);
        SetWindowTextW(hwndDlg, szTitle);
        Fill(hwndList, pData);
        return TRUE;

    case WM_NOTIFY:
        if (((const NMHDR *)lParam)->hwndFrom != hwndList)
            break;
        if (((const NMHDR *)lParam)->code == LVN_KEYDOWN)
            A11y_StepWhereGridEnds(hwndList, ((const NMLVKEYDOWN *)lParam)->wVKey);
        else if (((const NMHDR *)lParam)->code == LVN_ITEMACTIVATE)
            PostMessageW(hwndDlg, WM_COMMAND, IDOK, 0);
        break;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDC_BROWSE:
            Browse(hwndDlg, pData);
            return TRUE;

        case IDC_BROWSEPHOTO:
            BrowseForPhoto(hwndDlg, pData);
            return TRUE;

        case IDOK:
            if (Keep(hwndList, pData))
                EndDialog(hwndDlg, TRUE);
            else
                Msg_Show(hwndDlg, IDS_PIC_NOTKEPT, NULL, NULL, MB_OK | MB_ICONERROR);
            return TRUE;

        case IDCANCEL:
            EndDialog(hwndDlg, FALSE);
            return TRUE;
        }
        break;
    }

    return FALSE;
}

void GroupIcon_Choose(HWND hwndOwner, PMGROUP *pg)
{
    ICONDATA data;

    if (pg == NULL || pg->fResults)
    {
        Msg_Show(hwndOwner, IDS_NOGROUP, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        return;
    }

    ZeroMemory(&data, sizeof(data));
    data.pg = pg;
    if (DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_GROUPICON), hwndOwner, IconDlgProc, (LPARAM)&data) == TRUE)
        GroupWnd_UpdateIcon(pg);
    Mem_Free(data.pbPhoto);
}
