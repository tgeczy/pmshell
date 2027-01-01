/*
 * STATUSPIC.C
 *   Draws the pictures of the status lines, with the sixteen colours of
 *   the icons, on a field of 32 by 32. The one of the drives is Windows' own.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "statuspic.h"
#include "status.h"
#include "stockicon.h"
#include "sysint.h"
#include "util.h"
#include "network.h"
#include "volume.h"

#define FIELD       32
#define NOTHING     RGB(255, 0, 255)    /* what has this colour in the end is not there */
#define BLACK       RGB(0, 0, 0)
#define WHITE       RGB(255, 255, 255)
#define GRAY        RGB(192, 192, 192)
#define GREEN       RGB(0, 160, 0)
#define RED         RGB(255, 0, 0)
#define BLUE        RGB(0, 0, 255)

#define BATTERY_LOW     20      /* percent */
#define BATTERY_STEPS   18      /* as many as the picture has room for */
#define AC_ONLINE       1

static HDC s_hdc;       /* while one is drawn */
static int s_cx;

static int At(int n)
{
    return MulDiv(n, s_cx, FIELD);
}

static void Use(COLORREF clrPen, int cxPen, COLORREF clrFill)
{
    DeleteObject(SelectObject(s_hdc, CreatePen(PS_SOLID, max(1, At(cxPen)), clrPen)));
    DeleteObject(SelectObject(s_hdc, CreateSolidBrush(clrFill)));
}

static void Box(int x1, int y1, int x2, int y2)
{
    Rectangle(s_hdc, At(x1), At(y1), At(x2), At(y2));
}

static void Line(int x1, int y1, int x2, int y2)
{
    MoveToEx(s_hdc, At(x1), At(y1), NULL);
    LineTo(s_hdc, At(x2), At(y2));
}

/* A hand of the clock: how far it has gone round in 720ths, and how long it is. */
static void Hand(int n720, int cLength)
{
    /* Sines of 0, 30, 60 and 90 degrees in 256ths; in between it is straight enough for so small a picture. */
    static const int c_aSines[] = { 0, 128, 222, 256 };
    int an[2];
    int i;

    for (i = 0; i < 2; i++)
    {
        int n = (n720 + (i == 0 ? 0 : 180)) % 720;
        int nSign = n < 360 ? 1 : -1;

        n %= 360;
        if (n > 180)
            n = 360 - n;
        an[i] = n == 180 ? nSign * 256 :
            nSign * (c_aSines[n / 60] + (c_aSines[n / 60 + 1] - c_aSines[n / 60]) * (n % 60) / 60);
    }

    MoveToEx(s_hdc, At(16), At(16), NULL);
    LineTo(s_hdc, MulDiv(16 * 256 + an[0] * cLength, s_cx, FIELD * 256),
        MulDiv(16 * 256 - an[1] * cLength, s_cx, FIELD * 256));
}

static void DrawSpeaker(DWORD dwState)
{
    POINT apt[6] = { { 3, 11 }, { 9, 11 }, { 17, 3 }, { 17, 29 }, { 9, 21 }, { 3, 21 } };
    int i;

    for (i = 0; i < 6; i++)
    {
        apt[i].x = At(apt[i].x);
        apt[i].y = At(apt[i].y);
    }
    Use(BLACK, 1, GRAY);
    Polygon(s_hdc, apt, 6);

    if (dwState == 0)
    {
        Use(RED, 3, WHITE);
        Line(21, 11, 30, 21);
        Line(30, 11, 21, 21);
        return;
    }

    /* One wave for a third of what it can do. */
    Use(BLUE, 2, WHITE);
    for (i = 0; i < (int)dwState; i++)
        Line(21 + 4 * i, 13 - 3 * i, 21 + 4 * i, 19 + 3 * i);
}

static void DrawNetwork(DWORD dwState)
{
    Use(dwState ? BLUE : GRAY, 2, WHITE);
    Line(8, 16, 8, 27);
    Line(8, 27, 23, 27);
    Line(23, 27, 23, 20);
    Use(BLACK, 1, dwState ? BLUE : GRAY);
    Box(1, 3, 17, 15);
    Box(15, 10, 31, 22);
    if (!dwState)
    {
        Use(RED, 3, WHITE);
        Line(3, 19, 12, 29);
        Line(12, 19, 3, 29);
    }
}

/* The low word is how many steps are full; the high one has whether that is little, and whether it is plugged in. */
static void DrawBattery(DWORD dwState)
{
    int cFull = LOWORD(dwState);

    Use(BLACK, 2, WHITE);
    Box(3, 9, 27, 24);
    Use(BLACK, 1, BLACK);
    Box(27, 13, 30, 20);
    if (cFull > 0)
    {
        COLORREF clr = HIWORD(dwState) & 1 ? RED : GREEN;

        Use(clr, 1, clr);
        Box(6, 12, 6 + cFull, 21);
    }
    if (HIWORD(dwState) & 2)
    {
        Use(BLUE, 3, WHITE);
        Line(17, 2, 11, 16);
        Line(11, 16, 19, 16);
        Line(19, 16, 13, 30);
    }
}

static void DrawClock(DWORD dwState)
{
    Use(BLACK, 2, WHITE);
    Ellipse(s_hdc, At(1), At(1), At(31), At(31));
    Hand((int)(HIWORD(dwState) % 12 * 60 + LOWORD(dwState)), 8);
    Use(BLUE, 2, WHITE);
    Hand((int)LOWORD(dwState) * 12, 12);
}

/* For a Windows that has none of its own, see Make. */
static void DrawDrive(DWORD dwState)
{
    (void)dwState;
    Use(BLACK, 1, GRAY);
    Box(2, 12, 30, 24);
    Use(GREEN, 2, GREEN);
    Box(23, 17, 27, 20);
    Use(BLACK, 1, BLACK);
    Box(5, 17, 19, 19);
}

static void DrawKeyboard(DWORD dwState)
{
    int x, y;

    (void)dwState;
    Use(BLACK, 1, GRAY);
    Box(1, 8, 31, 25);
    Use(BLACK, 1, WHITE);
    for (y = 11; y <= 15; y += 4)
    {
        for (x = 4; x < 28; x += 6)
            Box(x, y, x + 4, y + 3);
    }
    Box(9, 20, 23, 23);
}

/* ---- What they are to show ---- */

static DWORD GetState(int nWhat)
{
    WCHAR szName[MAX_PATH];
    SYSTEM_POWER_STATUS sps;
    VOLUME volume;
    SYSTEMTIME st;

    switch (nWhat)
    {
    case STATUS_VOLUME:
        if (!g_sysint.PressVolumeKey(VOLUME_ASK, &volume) || volume.fMuted || volume.uPercent == 0)
            return 0;
        return min(3u, 1 + volume.uPercent / 34);

    case STATUS_NETWORK:
        return g_sysint.GetNetwork(szName, ARRAYSIZE(szName)) != NETWORK_NONE;

    case STATUS_BATTERY:
        ZeroMemory(&sps, sizeof(sps));
        g_sysint.GetPower(&sps);
        return MAKELONG(min(100, sps.BatteryLifePercent) * BATTERY_STEPS / 100,
            (sps.BatteryLifePercent <= BATTERY_LOW ? 1 : 0) | (sps.ACLineStatus == AC_ONLINE ? 2 : 0));

    case STATUS_CLOCK:
        GetLocalTime(&st);
        return MAKELONG(st.wMinute, st.wHour);
    }
    return 0;
}

static void (*const c_apfnDraw[STATUS_COUNT])(DWORD dwState) = {
    DrawKeyboard, DrawDrive, DrawSpeaker, DrawNetwork, DrawBattery, DrawClock
};

/* What is not drawn on gets its bit in the mask, and is black in the picture. */
static HICON MakeIcon(HBITMAP hbm, DWORD *pdwPixels)
{
    int cbLine = (s_cx + 15) / 16 * 2;
    BYTE *pbMask = Mem_Alloc((SIZE_T)(cbLine * s_cx));
    HICON hIcon = NULL;
    ICONINFO ii;
    int x, y;

    if (pbMask == NULL)
        return NULL;

    GdiFlush();
    for (y = 0; y < s_cx; y++)
    {
        for (x = 0; x < s_cx; x++)
        {
            DWORD *pdw = &pdwPixels[y * s_cx + x];

            if ((*pdw & 0xFFFFFF) == NOTHING)
            {
                *pdw = 0;
                pbMask[y * cbLine + x / 8] |= (BYTE)(0x80 >> (x % 8));
            }
            else
            {
                *pdw |= 0xFF000000;
            }
        }
    }

    ZeroMemory(&ii, sizeof(ii));
    ii.fIcon = TRUE;
    ii.hbmColor = hbm;
    ii.hbmMask = CreateBitmap(s_cx, s_cx, 1, 1, pbMask);
    if (ii.hbmMask != NULL)
        hIcon = CreateIconIndirect(&ii);
    DeleteObject(ii.hbmMask);
    Mem_Free(pbMask);
    return hIcon;
}

static HICON Draw(int nWhat, DWORD dwState)
{
    BITMAPINFO bmi;
    DWORD *pdwPixels = NULL;
    HBITMAP hbm;
    HGDIOBJ hbmOld, hPenOld, hBrushOld;
    HICON hIcon;
    RECT rc;

    s_cx = GetSystemMetrics(SM_CXSMICON);
    ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader);
    bmi.bmiHeader.biWidth = s_cx;
    bmi.bmiHeader.biHeight = -s_cx;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;

    s_hdc = CreateCompatibleDC(NULL);
    hbm = CreateDIBSection(s_hdc, &bmi, DIB_RGB_COLORS, (void **)&pdwPixels, NULL, 0);
    if (hbm == NULL)
    {
        DeleteDC(s_hdc);
        return NULL;
    }

    hbmOld = SelectObject(s_hdc, hbm);
    hPenOld = SelectObject(s_hdc, CreatePen(PS_SOLID, 1, BLACK));
    hBrushOld = SelectObject(s_hdc, CreateSolidBrush(NOTHING));
    SetRect(&rc, 0, 0, s_cx, s_cx);
    FillRect(s_hdc, &rc, (HBRUSH)GetCurrentObject(s_hdc, OBJ_BRUSH));
    c_apfnDraw[nWhat](dwState);

    DeleteObject(SelectObject(s_hdc, hPenOld));
    DeleteObject(SelectObject(s_hdc, hBrushOld));
    SelectObject(s_hdc, hbmOld);
    DeleteDC(s_hdc);

    hIcon = MakeIcon(hbm, pdwPixels);
    DeleteObject(hbm);
    return hIcon;
}

/* The others show how things are, which no picture of Windows does. */
static HICON Make(int nWhat, DWORD dwState)
{
    HICON hIcon = nWhat == STATUS_DRIVES ? StockIcon_Load(STOCK_DRIVE, GetSystemMetrics(SM_CXSMICON)) : NULL;

    return hIcon != NULL ? hIcon : Draw(nWhat, dwState);
}

HICON StatusPic_Get(int nWhat)
{
    static struct {
        HICON hIcon;
        DWORD dwState;
    } s_aPictures[STATUS_COUNT];
    DWORD dwState = GetState(nWhat);
    HICON hNew;

    if (s_aPictures[nWhat].hIcon == NULL || s_aPictures[nWhat].dwState != dwState)
    {
        /* The new one before the old one goes: it cannot have the same handle then. */
        hNew = Make(nWhat, dwState);
        if (s_aPictures[nWhat].hIcon != NULL)
            DestroyIcon(s_aPictures[nWhat].hIcon);
        s_aPictures[nWhat].hIcon = hNew;
        s_aPictures[nWhat].dwState = dwState;
    }
    return s_aPictures[nWhat].hIcon;
}
