/*
 * LANGUAGE.C
 *   The keyboard language of the program in front.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "language.h"

#define LANGUAGES_MAX   32

BOOL Language_Next(WCHAR *pszName, UINT cchName)
{
    HKL ahkl[LANGUAGES_MAX];
    int c = GetKeyboardLayoutList(ARRAYSIZE(ahkl), ahkl);
    HWND hwnd = GetForegroundWindow();
    DWORD idThread = GetWindowThreadProcessId(hwnd, NULL);
    HKL hkl = GetKeyboardLayout(idThread);
    GUITHREADINFO gti;
    int i;

    for (i = 0; i < c && ahkl[i] != hkl; i++)
        ;

    if (c > 1)
    {
        hkl = ahkl[(i + 1) % c];

        /* Each program has its own. It is asked, and may say no. */
        gti.cbSize = sizeof(gti);
        if (GetGUIThreadInfo(idThread, &gti) && gti.hwndFocus != NULL)
            hwnd = gti.hwndFocus;
        PostMessageW(hwnd, WM_INPUTLANGCHANGEREQUEST, 0, (LPARAM)hkl);
    }

    return GetLocaleInfoW(MAKELCID(LOWORD((DWORD_PTR)hkl), SORT_DEFAULT), LOCALE_SLANGUAGE, pszName, (int)cchName) > 0;
}
