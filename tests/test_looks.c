/*
 * TEST_LOOKS.C
 *   How the groups look: the size of the icons, a colour for each group,
 *   and what is behind them all.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "test.h"
#include <stdlib.h>
#include "fixture.h"
#include "backdrop.h"
#include "colors.h"
#include "group.h"
#include "picturefile.h"
#include "settings.h"
#include "workspace.h"

#include <math.h>

/* ---- Colours ---- */

/* The light of a colour, by the exact rule for contrast on the web. */
static double GetLight(COLORREF cr)
{
    double ad[3];
    int i;

    ad[0] = GetRValue(cr) / 255.0;
    ad[1] = GetGValue(cr) / 255.0;
    ad[2] = GetBValue(cr) / 255.0;
    for (i = 0; i < 3; i++)
        ad[i] = ad[i] <= 0.04045 ? ad[i] / 12.92 : pow((ad[i] + 0.055) / 1.055, 2.4);
    return 0.2126 * ad[0] + 0.7152 * ad[1] + 0.0722 * ad[2];
}

static void text_can_be_read_on_every_color(void)
{
    double dWorst = 21;
    int r, g, b;

    for (r = 0; r <= 255; r += 15)
        for (g = 0; g <= 255; g += 5)
            for (b = 0; b <= 255; b += 15)
            {
                double dBack = GetLight(RGB(r, g, b));
                double dText = GetLight(Colors_TextOn(RGB(r, g, b)));
                double dContrast = (max(dBack, dText) + 0.05) / (min(dBack, dText) + 0.05);

                dWorst = min(dWorst, dContrast);
            }
    CHECK(dWorst >= 4.5);
}

static void TakeNavy(HWND hwndDlg)
{
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_COLORLIST), L"Default");
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_COLORLIST));
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_COLORLIST, L"Navy"));
    Dialog_Press(hwndDlg, IDOK);
}

static void TakeAnother(HWND hwndDlg)
{
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_COLORLIST), L"Navy");
    g_outside.crPicked = RGB(250, 240, 1);
    Dialog_Press(hwndDlg, IDC_OTHERCOLOR);
    CHECK_STR(Dialog_SelectedEntry(hwndDlg, IDC_COLORLIST), L"Red 250, green 240, blue 1");
    Dialog_Press(hwndDlg, IDOK);
}

static void TakeDefault(HWND hwndDlg)
{
    CHECK(Dialog_SelectEntry(hwndDlg, IDC_COLORLIST, L"Default"));
    Dialog_Press(hwndDlg, IDOK);
}

static void ChangeColor(void (*pfnInDialog)(HWND hwndDlg), COLORREF crBack, COLORREF crText)
{
    OnNextDialog(pfnInDialog);
    SendMessageW(g_hwndFrame, WM_COMMAND, IDM_FILE_GROUPCOLOR, 0);
    CHECK(DialogCameUp());

    /* On a computer with high contrast the colours of Windows hold. */
    if (Colors_IsHighContrast())
        return;
    CHECK_INT(ListView_GetBkColor(Workspace_GetActive()->hwndList), crBack);
    CHECK_INT(ListView_GetTextColor(Workspace_GetActive()->hwndList), crText);
}

static void a_group_has_a_color_of_its_own_and_keeps_it_with_a_new_name(void)
{
    Fixture_Reset();
    Workspace_OpenGroup(Group(L"Games"), 0);
    ChangeColor(TakeNavy, RGB(31, 47, 92), RGB(255, 255, 255));
    ChangeColor(TakeAnother, RGB(250, 240, 1), RGB(0, 0, 0));

    /* Only this one, and it has it after everything is read again. */
    Key(VK_F5, 0);
    CHECK_INT(Group(L"Games")->crOwn, RGB(250, 240, 1));
    CHECK(Group(L"Main")->crOwn == CLR_DEFAULT);

    Settings_RenameGroup(L"Games", L"Play");
    CHECK(Settings_GetGroupColor(L"Games") == CLR_DEFAULT);
    CHECK_INT(Settings_GetGroupColor(L"Play"), RGB(250, 240, 1));
    Settings_ForgetGroup(L"Play");
    CHECK(Settings_GetGroupColor(L"Play") == CLR_DEFAULT);

    ChangeColor(TakeDefault, GetSysColor(COLOR_WINDOW), GetSysColor(COLOR_WINDOWTEXT));

    /* What somebody wrote into the file and is no colour. */
    WritePrivateProfileStringW(L"GroupColors", L"Games", L"12345G", Settings_GetFile());
    CHECK(Settings_GetGroupColor(L"Games") == CLR_DEFAULT);
    WritePrivateProfileStringW(L"GroupColors", L"Games", L"1234567", Settings_GetFile());
    CHECK(Settings_GetGroupColor(L"Games") == CLR_DEFAULT);
}

/* ---- The size of the icons ---- */

static int s_nSize;

static void ChooseSize(HWND hwndDlg)
{
    SendDlgItemMessageW(hwndDlg, IDC_ICONSIZE, CB_SETCURSEL, (WPARAM)s_nSize, 0);
    Dialog_Press(hwndDlg, IDOK);
}

/* All items in the order of the group, each to the right of the one before or below it. */
static BOOL IsInOrder(const PMGROUP *pg)
{
    POINT ptBefore = { -1, -1 }, pt;
    int i;

    for (i = 0; i < (int)pg->cItems; i++)
    {
        if (lstrcmpW(ListItem(pg, i), pg->pItems[i].pszName) != 0 || !ListView_GetItemPosition(pg->hwndList, i, &pt))
            return FALSE;
        if (i > 0 && (pt.y < ptBefore.y || (pt.y == ptBefore.y && pt.x <= ptBefore.x)))
            return FALSE;
        ptBefore = pt;
    }
    return ListCount(pg) == (int)pg->cItems;
}

/* At once, and the user stays on the item; also in a list that has no pictures of that size in Windows. */
static void the_icons_change_their_size_and_nothing_else_moves(void)
{
    int cxBefore = 0;
    int cx, cy;

    Fixture_Reset();
    Key(VK_RIGHT, 0);
    Key(VK_RIGHT, 0);
    CHECK_STR(SelectedItem(), L"Notepad");

    for (s_nSize = ICONSIZE_SMALL; s_nSize < ICONSIZE_COUNT; s_nSize++)
    {
        OnNextDialog(ChooseSize);
        Key(VK_F3, 0);
        CHECK(DialogCameUp());

        CHECK(ImageList_GetIconSize(ListView_GetImageList(Group(L"Main")->hwndList, LVSIL_NORMAL), &cx, &cy));
        CHECK(cx > cxBefore);
        cxBefore = cx;
        CHECK(IsInOrder(Group(L"Main")));
        CHECK_STR(SelectedItem(), L"Notepad");
        CHECK_STR(Focus(), L"list of Main");
    }
    Settings_Load();
    CHECK_INT(g_settings.nIconSize, ICONSIZE_HUGE);

    s_nSize = ICONSIZE_NORMAL;
    OnNextDialog(ChooseSize);
    Key(VK_F3, 0);
    CHECK(Group(L"Main")->himlOwn == NULL);
}

/* ---- Behind the groups ---- */

static void TypeAPicture(HWND hwndDlg)
{
    SendDlgItemMessageW(hwndDlg, IDC_BACKDROP, CB_SETCURSEL, BACKDROP_PICTURE, 0);
    SendMessageW(hwndDlg, WM_COMMAND, MAKEWPARAM(IDC_BACKDROP, CBN_SELCHANGE), (LPARAM)GetDlgItem(hwndDlg, IDC_BACKDROP));

    /* One that is none: the user is told, and is back in the box. */
    Dialog_SetText(hwndDlg, IDC_BACKPICTURE, Fixture_Path(L"pmshell.ini"));
    Dialog_Press(hwndDlg, IDOK);
    CHECK(StrStrW(g_outside.szMessage, L"cannot show the picture") != NULL);
    CHECK(GetFocus() == GetDlgItem(hwndDlg, IDC_BACKPICTURE));

    g_outside.pszPicturePicked = Fixture_Path(L"back.bmp");
    Dialog_Press(hwndDlg, IDC_BACKBROWSE);
    Dialog_Press(hwndDlg, IDOK);
}

/* Two dots by two, all red. */
static void MakePicture(void)
{
    BYTE ab[sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + 2 * 8];
    BITMAPFILEHEADER bfh;
    BITMAPINFOHEADER bih;
    DWORD cbWritten;
    HANDLE hFile;
    int i;

    ZeroMemory(ab, sizeof(ab));
    ZeroMemory(&bfh, sizeof(bfh));
    ZeroMemory(&bih, sizeof(bih));
    bfh.bfType = 0x4D42;
    bfh.bfSize = sizeof(ab);
    bfh.bfOffBits = sizeof(bfh) + sizeof(bih);
    bih.biSize = sizeof(bih);
    bih.biWidth = bih.biHeight = 2;
    bih.biPlanes = 1;
    bih.biBitCount = 24;
    memcpy(ab, &bfh, sizeof(bfh));
    memcpy(ab + sizeof(bfh), &bih, sizeof(bih));
    for (i = 0; i < 2; i++)
        ab[bfh.bfOffBits + i * 8 + 2] = ab[bfh.bfOffBits + i * 8 + 5] = 0xFF;

    hFile = CreateFileW(Fixture_Path(L"back.bmp"), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    CHECK(hFile != INVALID_HANDLE_VALUE);
    WriteFile(hFile, ab, sizeof(ab), &cbWritten, NULL);
    CloseHandle(hFile);
}

/* What is painted there, at this place. */
/* A screen with 16 bits has not every color. */
static BOOL IsNear(COLORREF cr, COLORREF crOther)
{
    return abs(GetRValue(cr) - GetRValue(crOther)) < 8 && abs(GetGValue(cr) - GetGValue(crOther)) < 8 &&
        abs(GetBValue(cr) - GetBValue(crOther)) < 8;
}

static COLORREF GetPainted(int x, int y)
{
    HDC hdcScreen = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(hdcScreen);
    HBITMAP hbm = CreateCompatibleBitmap(hdcScreen, 32, 32);
    HGDIOBJ hOld = SelectObject(hdc, hbm);
    COLORREF cr;

    SendMessageW(g_hwndMDI, WM_ERASEBKGND, (WPARAM)hdc, 0);
    cr = GetPixel(hdc, x, y);
    SelectObject(hdc, hOld);
    DeleteObject(hbm);
    DeleteDC(hdc);
    ReleaseDC(NULL, hdcScreen);
    return cr;
}

static void behind_the_groups_is_what_the_user_chose(void)
{
    /* A file that says it is larger than anybody's, and one that ends in the middle of a part. */
    static const BYTE c_abHuge[26] = { 'B', 'M', 0, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0x7F,
        0, 0, 0, 0x80 };
    static const BYTE c_abCut[] = { 0xFF, 0xD8, 0xFF, 0xE0, 0xFF, 0xFF, 1, 2, 3, 4, 5, 6 };
    static const BYTE c_abJpeg[] = { 0xFF, 0xD8, 0xFF, 0xE0, 0, 4, 1, 1, 0xFF, 0xC0, 0, 17, 8, 0, 20, 0, 30 };
    SIZE size;

    CHECK(!PictureFile_ReadSize(c_abHuge, sizeof(c_abHuge), &size));
    CHECK(!PictureFile_ReadSize(c_abCut, sizeof(c_abCut), &size));
    CHECK(PictureFile_ReadSize(c_abJpeg, sizeof(c_abJpeg), &size) && size.cx == 30 && size.cy == 20);

    Fixture_Reset();
    MakePicture();
    OnNextDialog(TypeAPicture);
    Key(VK_F3, 0);
    CHECK(DialogCameUp());
    CHECK_INT(g_outside.cMessages, 1);
    CHECK_INT(g_settings.nBackdrop, BACKDROP_PICTURE);
    CHECK_STR(g_settings.szBackPicture, Fixture_Path(L"back.bmp"));
    if (Colors_IsHighContrast())
        return;
    CHECK(IsNear(GetPainted(5, 5), RGB(255, 0, 0)));

    /* When it has gone, the colour is there. */
    DeleteFileW(Fixture_Path(L"back.bmp"));
    Backdrop_Update();
    CHECK(IsNear(GetPainted(5, 5), BACKDROP_COLOR));
}

void Tests_Looks(void)
{
    Test_Suite("How the groups look");

    RUN(text_can_be_read_on_every_color);
    RUN(a_group_has_a_color_of_its_own_and_keeps_it_with_a_new_name);
    RUN(the_icons_change_their_size_and_nothing_else_moves);
    RUN(behind_the_groups_is_what_the_user_chose);
}
