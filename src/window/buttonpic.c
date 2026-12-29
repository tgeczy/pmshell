/*
 * BUTTONPIC.C
 *   A small picture on a button. An image list is what a button shows
 *   beside its text on Windows XP as well.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "buttonpic.h"

BOOL ButtonPic_Set(HWND hwndButton, UINT idIcon, int cx, int cxLeft)
{
    BUTTON_IMAGELIST bil;
    HICON hIcon = LoadImageW(g_hInst, MAKEINTRESOURCEW(idIcon), IMAGE_ICON, cx, cx, 0);

    ZeroMemory(&bil, sizeof(bil));
    bil.himl = ImageList_Create(cx, cx, ILC_COLOR32 | ILC_MASK, 1, 0);
    bil.uAlign = BUTTON_IMAGELIST_ALIGN_LEFT;
    bil.margin.left = cxLeft;
    ImageList_ReplaceIcon(bil.himl, -1, hIcon);
    DestroyIcon(hIcon);
    if (SendMessageW(hwndButton, BCM_SETIMAGELIST, 0, (LPARAM)&bil))
        return TRUE;

    ImageList_Destroy(bil.himl);
    return FALSE;
}

void ButtonPic_Free(HWND hwndButton)
{
    BUTTON_IMAGELIST bil;
    HIMAGELIST himl;

    ZeroMemory(&bil, sizeof(bil));
    if (!SendMessageW(hwndButton, BCM_GETIMAGELIST, 0, (LPARAM)&bil))
        return;

    himl = bil.himl;
    bil.himl = NULL;
    SendMessageW(hwndButton, BCM_SETIMAGELIST, 0, (LPARAM)&bil);
    ImageList_Destroy(himl);
}
