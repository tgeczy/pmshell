/*
 * PHOTOICON.C
 *   A photo as the picture of a group: see photoicon.h.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "photoicon.h"
#include "picturefile.h"
#include "settings.h"
#include "util.h"

static const WCHAR c_szPhoto[] = L"photo:";

/* Small and large, for every scaling of the screen. */
static const BYTE c_acx[] = { 16, 20, 24, 32, 40, 48, 64, 96 };

#define NAME_CCH        80
#define DIR_CB          6       /* what an icon file begins with, */
#define ENTRY_CB        16      /* and what it has for each size */

/* ---- The icon ---- */

/* 24 bits a pixel, which every Windows can show, and behind them the mask, which is empty: all of the square is seen. */
static DWORD LineBytes(int cx)
{
    return ((DWORD)cx * 3 + 3) & ~3U;
}

static DWORD ImageBytes(int cx)
{
    return sizeof(BITMAPINFOHEADER) + (LineBytes(cx) + ((DWORD)cx + 31) / 32 * 4) * (DWORD)cx;
}

static void PutWord(BYTE *pb, UINT u)
{
    pb[0] = (BYTE)u;
    pb[1] = (BYTE)(u >> 8);
}

static void PutLong(BYTE *pb, DWORD dw)
{
    PutWord(pb, LOWORD(dw));
    PutWord(pb + 2, HIWORD(dw));
}

/* One size of it, out of the square in the middle of the photo. */
static BOOL DrawImage(HDC hdcPhoto, const SIZE *psize, int cx, BYTE *pb)
{
    LONG cxSquare = min(psize->cx, psize->cy);
    HDC hdc = CreateCompatibleDC(hdcPhoto);
    HBITMAP hbm = NULL;
    BITMAPINFO bmi;
    void *pvBits = NULL;
    BOOL fDone = FALSE;

    ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader);
    bmi.bmiHeader.biWidth = bmi.bmiHeader.biHeight = cx;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 24;

    if (hdc != NULL)
        hbm = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &pvBits, NULL, 0);
    if (hbm != NULL)
    {
        HGDIOBJ hOld = SelectObject(hdc, hbm);

        SetStretchBltMode(hdc, HALFTONE);
        SetBrushOrgEx(hdc, 0, 0, NULL);
        fDone = hOld != NULL && StretchBlt(hdc, 0, 0, cx, cx, hdcPhoto, (psize->cx - cxSquare) / 2,
            (psize->cy - cxSquare) / 2, cxSquare, cxSquare, SRCCOPY);
        GdiFlush();
        if (fDone)
        {
            /* In an icon the height is that of picture and mask together. */
            bmi.bmiHeader.biHeight = 2 * cx;
            CopyMemory(pb, &bmi.bmiHeader, sizeof(bmi.bmiHeader));
            CopyMemory(pb + sizeof(bmi.bmiHeader), pvBits, LineBytes(cx) * (DWORD)cx);
        }
        SelectObject(hdc, hOld);
        DeleteObject(hbm);
    }
    if (hdc != NULL)
        DeleteDC(hdc);
    return fDone;
}

BYTE *PhotoIcon_Make(const WCHAR *pszPhoto, DWORD *pcb)
{
    DWORD cb = DIR_CB + ENTRY_CB * ARRAYSIZE(c_acx);
    DWORD at = cb;
    SIZE size;
    HBITMAP hbm = PictureFile_Load(pszPhoto, &size);
    HGDIOBJ hOld;
    BOOL fDone;
    BYTE *pb;
    HDC hdc;
    UINT i;

    if (hbm == NULL)
        return NULL;

    for (i = 0; i < ARRAYSIZE(c_acx); i++)
        cb += ImageBytes(c_acx[i]);
    pb = Mem_Alloc(cb);
    hdc = CreateCompatibleDC(NULL);
    fDone = pb != NULL && hdc != NULL;
    if (fDone)
    {
        ZeroMemory(pb, cb);
        PutWord(pb + 2, 1);
        PutWord(pb + 4, ARRAYSIZE(c_acx));
        hOld = SelectObject(hdc, hbm);
        for (i = 0; fDone && i < ARRAYSIZE(c_acx); i++)
        {
            BYTE *pbEntry = pb + DIR_CB + i * ENTRY_CB;

            pbEntry[0] = pbEntry[1] = c_acx[i];
            PutWord(pbEntry + 4, 1);
            PutWord(pbEntry + 6, 24);
            PutLong(pbEntry + 8, ImageBytes(c_acx[i]));
            PutLong(pbEntry + 12, at);
            fDone = DrawImage(hdc, &size, c_acx[i], pb + at);
            at += ImageBytes(c_acx[i]);
        }
        SelectObject(hdc, hOld);
    }

    if (hdc != NULL)
        DeleteDC(hdc);
    DeleteObject(hbm);
    if (!fDone)
    {
        Mem_Free(pb);
        return NULL;
    }
    *pcb = cb;
    return pb;
}

HICON PhotoIcon_Show(const BYTE *pb, DWORD cb, int cx)
{
    DWORD at = DIR_CB + ENTRY_CB * ARRAYSIZE(c_acx);
    UINT i;

    /* The first that is not too small, or the largest. */
    for (i = 0; i + 1 < ARRAYSIZE(c_acx) && c_acx[i] < cx; i++)
        at += ImageBytes(c_acx[i]);
    if (at + ImageBytes(c_acx[i]) > cb)
        return NULL;
    return CreateIconFromResourceEx((BYTE *)pb + at, ImageBytes(c_acx[i]), TRUE, 0x00030000, cx, cx, LR_DEFAULTCOLOR);
}

/* ---- Its file ---- */

static BOOL GetFolder(WCHAR *pszOut)
{
    WCHAR szSettings[MAX_PATH];

    return Settings_GetFolder(szSettings) && Path_Join(pszOut, MAX_PATH, szSettings, L"Pictures");
}

/* Only a plain name is taken: what the settings have never leads out of our folder. */
static BOOL GetFile(const WCHAR *pszValue, WCHAR *pszOut)
{
    const WCHAR *pszName = pszValue + ARRAYSIZE(c_szPhoto) - 1;
    WCHAR szFolder[MAX_PATH];

    return PhotoIcon_IsOne(pszValue) && StrPBrkW(pszName, L"\\/:") == NULL &&
        lstrcmpiW(PathFindExtensionW(pszName), L".ico") == 0 && GetFolder(szFolder) &&
        Path_Join(pszOut, MAX_PATH, szFolder, pszName);
}

BOOL PhotoIcon_IsOne(const WCHAR *pszValue)
{
    return StrCmpNIW(pszValue, c_szPhoto, ARRAYSIZE(c_szPhoto) - 1) == 0;
}

void PhotoIcon_GetName(const WCHAR *pszFile, WCHAR *pszOut, UINT cchOut)
{
    Str_Copy(pszOut, cchOut, PhotoIcon_IsOne(pszFile) ? pszFile + ARRAYSIZE(c_szPhoto) - 1 : PathFindFileNameW(pszFile));
    PathRemoveExtensionW(pszOut);
}

BOOL PhotoIcon_Save(const BYTE *pb, DWORD cb, const WCHAR *pszPhoto, WCHAR *pszValue, UINT cchValue)
{
    WCHAR szFolder[MAX_PATH], szFile[MAX_PATH], szStem[MAX_PATH], szName[NAME_CCH];
    HANDLE hFile = INVALID_HANDLE_VALUE;
    DWORD cbWritten = 0;
    BOOL fDone;
    UINT n;

    if (!GetFolder(szFolder))
        return FALSE;
    CreateDirectoryW(szFolder, NULL);

    /* Another group may have one of that name. */
    PhotoIcon_GetName(pszPhoto, szStem, ARRAYSIZE(szStem));
    for (n = 1; hFile == INVALID_HANDLE_VALUE && n < 1000; n++)
    {
        if (n == 1)
            wnsprintfW(szName, ARRAYSIZE(szName), L"%.60s.ico", szStem);
        else
            wnsprintfW(szName, ARRAYSIZE(szName), L"%.60s (%u).ico", szStem, n);
        if (!Path_Join(szFile, ARRAYSIZE(szFile), szFolder, szName))
            return FALSE;
        hFile = CreateFileW(szFile, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (hFile == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS)
            return FALSE;
    }
    if (hFile == INVALID_HANDLE_VALUE)
        return FALSE;

    fDone = WriteFile(hFile, pb, cb, &cbWritten, NULL) && cbWritten == cb;
    CloseHandle(hFile);
    if (!fDone)
        DeleteFileW(szFile);
    wnsprintfW(pszValue, (int)cchValue, L"%s%s", c_szPhoto, szName);
    return fDone;
}

HICON PhotoIcon_Load(const WCHAR *pszValue, int cx)
{
    WCHAR szFile[MAX_PATH];

    return GetFile(pszValue, szFile) ? LoadImageW(NULL, szFile, IMAGE_ICON, cx, cx, LR_LOADFROMFILE) : NULL;
}

void PhotoIcon_Forget(const WCHAR *pszValue)
{
    WCHAR szFile[MAX_PATH];

    if (GetFile(pszValue, szFile))
        DeleteFileW(szFile);
}
