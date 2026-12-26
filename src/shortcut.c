/*
 * SHORTCUT.C
 *   Writing shortcut files.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "shortcut.h"
#include "util.h"

#define PROGRAM_CCH     1024

BOOL Shortcut_Create(const WCHAR *pszLinkFile, const WCHAR *pszCommand)
{
    static WCHAR s_szProgram[PROGRAM_CCH];
    WCHAR szFull[MAX_PATH];
    WCHAR szFolder[MAX_PATH];
    const WCHAR *pszArgs = Path_SplitCommand(pszCommand, s_szProgram, ARRAYSIZE(s_szProgram));
    IShellLinkW *pLink = NULL;
    IPersistFile *pFile = NULL;
    BOOL fDone = FALSE;

    /* A bare name such as "notepad.exe" is looked up as the Run box would. */
    if (PathIsFileSpecW(s_szProgram) &&
        SearchPathW(NULL, s_szProgram, L".exe", ARRAYSIZE(szFull), szFull, NULL))
        Str_Copy(s_szProgram, ARRAYSIZE(s_szProgram), szFull);

    /* The program starts in its own folder. */
    Str_Copy(szFolder, ARRAYSIZE(szFolder), s_szProgram);
    if (!PathRemoveFileSpecW(szFolder))
        szFolder[0] = L'\0';

    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
        &IID_IShellLinkW, (void **)&pLink)))
        return FALSE;

    IShellLinkW_SetPath(pLink, s_szProgram);
    IShellLinkW_SetArguments(pLink, pszArgs);
    if (szFolder[0] != L'\0')
        IShellLinkW_SetWorkingDirectory(pLink, szFolder);

    if (SUCCEEDED(IShellLinkW_QueryInterface(pLink, &IID_IPersistFile, (void **)&pFile)))
    {
        fDone = SUCCEEDED(IPersistFile_Save(pFile, pszLinkFile, TRUE));
        IPersistFile_Release(pFile);
    }

    IShellLinkW_Release(pLink);
    return fDone;
}
