/*
 * APPHOST.C
 *   Settings and the apps of the Microsoft Store without Explorer.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "apphost.h"
#include "util.h"

static const WCHAR c_szHost[] = L"ShellAppRuntime.exe";

BOOL AppHost_IsProgram(const WCHAR *pszFileName)
{
    return lstrcmpiW(pszFileName, c_szHost) == 0;
}

BOOL AppHost_Owns(HWND hwnd)
{
    WCHAR szProgram[MAX_PATH];

    Window_GetProgram(hwnd, szProgram, ARRAYSIZE(szProgram));
    return AppHost_IsProgram(szProgram);
}
