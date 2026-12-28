/*
 * PLACE.C
 *   The folder PMShell is in.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "place.h"
#include "util.h"

#include <sddl.h>

/* What a release has. The first two are needed. */
static const WCHAR *const c_apszFiles[] = {
    L"pmshell.exe", L"winfile.exe", L"pmshell.chm", L"winfile.chm", L"README.md", L"LICENSE.txt", L"LICENSE-winfile.txt" };
#define FILES_NEEDED    2

/* Everything for Windows and administrators, reading and starting for everybody else who has an account. */
static const WCHAR c_szWhoMay[] = L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;GRGX;;;BU)";

static WCHAR s_szFolder[MAX_PATH];

void Place_SetFolder(const WCHAR *pszFolder)
{
    Str_Copy(s_szFolder, ARRAYSIZE(s_szFolder), pszFolder);
}

void Place_Get(WCHAR *pszFolder, UINT cchFolder)
{
    if (s_szFolder[0] == L'\0')
    {
        GetModuleFileNameW(NULL, s_szFolder, ARRAYSIZE(s_szFolder) - 1);
        PathRemoveFileSpecW(s_szFolder);
    }
    Str_Copy(pszFolder, cchFolder, s_szFolder);
}

static BOOL IsWithin(const WCHAR *pszFolder, const WCHAR *pszOuter)
{
    int cch = lstrlenW(pszOuter);

    return cch > 0 && StrCmpNIW(pszFolder, pszOuter, cch) == 0 && (pszFolder[cch] == L'\0' || pszFolder[cch] == L'\\');
}

BOOL Place_IsForAll(const WCHAR *pszFolder)
{
    WCHAR szPath[MAX_PATH];

    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, szPath)) && IsWithin(pszFolder, szPath))
        return FALSE;

    Str_Copy(szPath, ARRAYSIZE(szPath), pszFolder);
    return PathStripToRootW(szPath) && GetDriveTypeW(szPath) == DRIVE_FIXED;
}

void Place_GetOffer(WCHAR *pszFolder, UINT cchFolder)
{
    WCHAR szRoot[MAX_PATH];

    if (GetWindowsDirectoryW(szRoot, ARRAYSIZE(szRoot)) == 0 || !PathStripToRootW(szRoot))
        Str_Copy(szRoot, ARRAYSIZE(szRoot), L"C:\\");
    Path_Join(pszFolder, cchFolder, szRoot, L"PMShell");
}

static BOOL MakeFolder(const WCHAR *pszFolder)
{
    SECURITY_ATTRIBUTES sa;
    BOOL fMade;

    if (PathIsDirectoryW(pszFolder))
        return TRUE;

    ZeroMemory(&sa, sizeof(sa));
    sa.nLength = sizeof(sa);
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(c_szWhoMay, SDDL_REVISION_1, &sa.lpSecurityDescriptor, NULL))
        return FALSE;
    fMade = SHCreateDirectoryExW(NULL, pszFolder, &sa) == ERROR_SUCCESS;
    LocalFree(sa.lpSecurityDescriptor);
    return fMade;
}

UINT Place_CopyTo(const WCHAR *pszFolder)
{
    WCHAR szOwn[MAX_PATH], szFrom[MAX_PATH], szTo[MAX_PATH];
    UINT i;

    Place_Get(szOwn, ARRAYSIZE(szOwn));
    if (lstrcmpiW(szOwn, pszFolder) == 0)
        return 0;
    if (!MakeFolder(pszFolder))
        return IDS_PLACEFAIL;

    /* pmshell.exe last: with it the others are there too. */
    for (i = ARRAYSIZE(c_apszFiles); i-- > 0;)
    {
        if (!Path_Join(szFrom, ARRAYSIZE(szFrom), szOwn, c_apszFiles[i]) ||
            !Path_Join(szTo, ARRAYSIZE(szTo), pszFolder, c_apszFiles[i]) ||
            !CopyFileW(szFrom, szTo, FALSE))
        {
            if (i < FILES_NEEDED)
                return IDS_PLACEFAIL;
        }
    }
    return 0;
}
