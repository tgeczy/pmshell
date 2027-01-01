/*
 * PICTUREFILE.C
 *   Reads a picture of the user's own.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "picturefile.h"
#include "util.h"

#include <ole2.h>

/* Microsoft's own header has what Microsoft's compiler warns of. */
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable: 4201)
#endif
#include <olectl.h>
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#define FILE_MOST       (64U * 1024 * 1024)
#define SIDE_MOST       30000
#define PIXELS_MOST     (50 * 1000 * 1000)

/* So much is kept: some 7 MB at most. On a larger screen it is stretched a little. */
#define KEPT_CX         1920
#define KEPT_CY         1200

/* ---- How large it is ---- */

/* The bytes of a file are not where the processor would want numbers. */
static LONG GetLong(const BYTE *pb)
{
    return (LONG)((DWORD)pb[0] | (DWORD)pb[1] << 8 | (DWORD)pb[2] << 16 | (DWORD)pb[3] << 24);
}

static BOOL IsBitmap(const BYTE *pb, DWORD cb)
{
    return cb >= 26 && pb[0] == 'B' && pb[1] == 'M';
}

static void ReadBitmapSize(const BYTE *pb, SIZE *psize)
{
    /* The header of OS/2 has short numbers. A negative height is a picture from top to bottom. */
    if (GetLong(pb + 14) == (LONG)sizeof(BITMAPCOREHEADER))
    {
        psize->cx = pb[18] | pb[19] << 8;
        psize->cy = pb[20] | pb[21] << 8;
        return;
    }
    psize->cx = GetLong(pb + 18);
    psize->cy = GetLong(pb + 22);
    if (psize->cy < 0 && psize->cy >= -SIDE_MOST)
        psize->cy = -psize->cy;
}

/* A JPEG file is a row of parts, each with its length; the one that begins the picture has its size. */
static void ReadJpegSize(const BYTE *pb, DWORD cb, SIZE *psize)
{
    DWORD i = 2;

    while (i + 9 <= cb && pb[i] == 0xFF)
    {
        BYTE b = pb[i + 1];

        if (b == 0xFF)
        {
            i++;
            continue;
        }
        if (b >= 0xC0 && b <= 0xCF && b != 0xC4 && b != 0xC8 && b != 0xCC)
        {
            psize->cy = pb[i + 5] << 8 | pb[i + 6];
            psize->cx = pb[i + 7] << 8 | pb[i + 8];
            return;
        }
        i += 2 + ((DWORD)pb[i + 2] << 8 | pb[i + 3]);
    }
}

BOOL PictureFile_ReadSize(const BYTE *pb, DWORD cb, SIZE *psize)
{
    psize->cx = psize->cy = 0;
    if (IsBitmap(pb, cb))
        ReadBitmapSize(pb, psize);
    else if (cb >= 4 && pb[0] == 0xFF && pb[1] == 0xD8)
        ReadJpegSize(pb, cb, psize);

    return psize->cx > 0 && psize->cx <= SIDE_MOST && psize->cy > 0 && psize->cy <= SIDE_MOST &&
        psize->cx * psize->cy <= PIXELS_MOST;
}

/* ---- Reading it ---- */

/* In memory that a stream can have. NULL if there is no file, or one that is too large. */
static HGLOBAL ReadAll(const WCHAR *pszFile, DWORD *pcb)
{
    HANDLE hFile = CreateFileW(pszFile, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    HGLOBAL hg = NULL;
    LARGE_INTEGER cbFile;
    DWORD cbRead = 0;
    void *pv;

    if (hFile == INVALID_HANDLE_VALUE)
        return NULL;

    if (GetFileType(hFile) == FILE_TYPE_DISK && GetFileSizeEx(hFile, &cbFile) && cbFile.QuadPart > 0 &&
        cbFile.QuadPart <= FILE_MOST)
    {
        *pcb = (DWORD)cbFile.QuadPart;
        hg = GlobalAlloc(GMEM_MOVEABLE, *pcb);
        pv = hg != NULL ? GlobalLock(hg) : NULL;
        if (pv != NULL)
        {
            if (!ReadFile(hFile, pv, *pcb, &cbRead, NULL))
                cbRead = 0;
            GlobalUnlock(hg);
        }
        if (hg != NULL && cbRead != *pcb)
        {
            GlobalFree(hg);
            hg = NULL;
        }
    }
    CloseHandle(hFile);
    return hg;
}

/* A copy in 24 bits a pixel, smaller where it pays. What was read may be of another size than it said. */
static HBITMAP Copy(HBITMAP hbmFrom, SIZE *psize)
{
    HDC hdcScreen, hdcFrom, hdcTo;
    HBITMAP hbmTo = NULL;
    HGDIOBJ hOldFrom, hOldTo;
    BITMAPINFO bmi;
    BITMAP bm;
    void *pvBits;
    LONG cx, cy;
    BOOL fDone = FALSE;

    if (GetObjectW(hbmFrom, sizeof(bm), &bm) == 0 || bm.bmWidth <= 0 || bm.bmHeight <= 0 || bm.bmWidth > SIDE_MOST ||
        bm.bmHeight > SIDE_MOST)
        return NULL;

    /* The shorter side still fills the screen. A very long one is no reason to keep more. */
    cx = bm.bmWidth;
    cy = bm.bmHeight;
    if (cx > KEPT_CX && cy > KEPT_CY)
    {
        if (MulDiv(cx, KEPT_CY, cy) >= KEPT_CX)
        {
            cx = MulDiv(cx, KEPT_CY, cy);
            cy = KEPT_CY;
        }
        else
        {
            cy = MulDiv(cy, KEPT_CX, cx);
            cx = KEPT_CX;
        }
    }
    while (cx * cy > 2 * KEPT_CX * KEPT_CY)
    {
        cx = max(1, cx / 2);
        cy = max(1, cy / 2);
    }

    ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader);
    bmi.bmiHeader.biWidth = cx;
    bmi.bmiHeader.biHeight = cy;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 24;

    hdcScreen = GetDC(NULL);
    hdcFrom = CreateCompatibleDC(hdcScreen);
    hdcTo = CreateCompatibleDC(hdcScreen);
    if (hdcFrom != NULL && hdcTo != NULL)
        hbmTo = CreateDIBSection(hdcScreen, &bmi, DIB_RGB_COLORS, &pvBits, NULL, 0);
    if (hbmTo != NULL)
    {
        hOldFrom = SelectObject(hdcFrom, hbmFrom);
        hOldTo = SelectObject(hdcTo, hbmTo);
        SetStretchBltMode(hdcTo, HALFTONE);
        SetBrushOrgEx(hdcTo, 0, 0, NULL);
        fDone = hOldFrom != NULL && hOldTo != NULL &&
            StretchBlt(hdcTo, 0, 0, cx, cy, hdcFrom, 0, 0, bm.bmWidth, bm.bmHeight, SRCCOPY);
        SelectObject(hdcTo, hOldTo);
        SelectObject(hdcFrom, hOldFrom);
    }
    if (hdcFrom != NULL)
        DeleteDC(hdcFrom);
    if (hdcTo != NULL)
        DeleteDC(hdcTo);
    ReleaseDC(NULL, hdcScreen);

    if (hbmTo != NULL && !fDone)
    {
        DeleteObject(hbmTo);
        hbmTo = NULL;
    }
    psize->cx = cx;
    psize->cy = cy;
    return hbmTo;
}

static HBITMAP LoadJpeg(HGLOBAL hg, DWORD cb, SIZE *psize)
{
    HBITMAP hbm = NULL;
    IPicture *pPicture;
    IStream *pStream;
    OLE_HANDLE hPicture;
    SHORT nType;

    if (FAILED(CreateStreamOnHGlobal(hg, FALSE, &pStream)))
        return NULL;
    if (SUCCEEDED(OleLoadPicture(pStream, (LONG)cb, TRUE, &IID_IPicture, (void **)&pPicture)))
    {
        /* The handle is the picture's, and goes with it. */
        if (SUCCEEDED(IPicture_get_Type(pPicture, &nType)) && nType == PICTYPE_BITMAP &&
            SUCCEEDED(IPicture_get_Handle(pPicture, &hPicture)))
            hbm = Copy((HBITMAP)(LONG_PTR)(LONG)hPicture, psize);
        IPicture_Release(pPicture);
    }
    IStream_Release(pStream);
    return hbm;
}

static HBITMAP Load(const WCHAR *pszFile, SIZE *psize)
{
    HBITMAP hbm = NULL;
    HBITMAP hbmFile;
    const BYTE *pb;
    BOOL fBitmap = FALSE;
    BOOL fGood = FALSE;
    HGLOBAL hg;
    DWORD cb = 0;

    hg = ReadAll(pszFile, &cb);
    if (hg == NULL)
        return NULL;

    /* Looked at before Windows makes room for what it says it is. */
    pb = GlobalLock(hg);
    if (pb != NULL)
    {
        fBitmap = IsBitmap(pb, cb);
        fGood = PictureFile_ReadSize(pb, cb, psize);
        GlobalUnlock(hg);
    }

    if (fGood && !fBitmap)
        hbm = LoadJpeg(hg, cb, psize);
    GlobalFree(hg);

    if (fGood && fBitmap)
    {
        hbmFile = LoadImageW(NULL, pszFile, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
        if (hbmFile != NULL)
        {
            hbm = Copy(hbmFile, psize);
            DeleteObject(hbmFile);
        }
    }
    return hbm;
}

HBITMAP PictureFile_Load(const WCHAR *pszFile, SIZE *psize)
{
    HBITMAP hbm;
    UINT uMode;

    /* A computer that is off would hold PMShell up. */
    if (pszFile[0] == L'\0' || PathIsNetworkPathW(pszFile))
        return NULL;

    /* Of a drive with nothing in it Windows would ask for a disk, at each start. */
    uMode = SetErrorMode(0);
    SetErrorMode(uMode | SEM_FAILCRITICALERRORS);
    hbm = Load(pszFile, psize);
    SetErrorMode(uMode);
    return hbm;
}
