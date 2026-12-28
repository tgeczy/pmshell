/*
 * ADMINJOB.C
 *   What takes the rights of an administrator.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "adminjob.h"
#include "admintask.h"
#include "install.h"
#include "logon.h"
#include "place.h"
#include "rights.h"
#include "sysint.h"
#include "update.h"
#include "util.h"

static DWORD Update(const WCHAR *pszArg)
{
    (void)pszArg;
    return Update_InstallNow();
}

static DWORD GoBack(const WCHAR *pszArg)
{
    (void)pszArg;
    return Install_GoBack() ? 0 : IDS_UPDATE_HALFWAY;
}

static DWORD ForAll(const WCHAR *pszArg)
{
    WCHAR szCommand[MAX_PATH + 16];
    UINT idsWrong = Place_CopyTo(pszArg);

    if (idsWrong != 0)
        return idsWrong;
    Logon_MoveTo(pszArg);
    if (Logon_GetCommand(TRUE, szCommand, ARRAYSIZE(szCommand)) && g_sysint.SetShellForAll(szCommand))
        return 0;
    Logon_MoveTo(NULL);
    return IDS_FORALLFAIL;
}

static DWORD NotForAll(const WCHAR *pszArg)
{
    (void)pszArg;
    return g_sysint.SetShellForAll(NULL) ? 0 : IDS_FORALLFAIL;
}

static DWORD Always(const WCHAR *pszArg)
{
    (void)pszArg;
    return AdminTask_Make() ? 0 : IDS_ADMINFAIL;
}

static const struct {
    const WCHAR *pszJob;
    DWORD (*pfnDo)(const WCHAR *pszArg);
} c_aJobs[] = {
    { ADMINJOB_UPDATE,    Update },
    { ADMINJOB_GOBACK,    GoBack },
    { ADMINJOB_FORALL,    ForAll },
    { ADMINJOB_NOTFORALL, NotForAll },
    { ADMINJOB_ALWAYS,    Always },
};

BOOL AdminJob_WasAsked(const WCHAR *pszCommandLine, DWORD *pdwResult)
{
    WCHAR szArgs[MAX_PATH + 32];
    WCHAR *pszArg;
    UINT i;

    Str_Copy(szArgs, ARRAYSIZE(szArgs), PathGetArgsW(pszCommandLine));
    StrTrimW(szArgs, L" \t");
    pszArg = PathGetArgsW(szArgs);
    PathRemoveArgsW(szArgs);

    for (i = 0; i < ARRAYSIZE(c_aJobs); i++)
    {
        if (lstrcmpiW(szArgs, c_aJobs[i].pszJob) == 0)
        {
            PathUnquoteSpacesW(pszArg);
            *pdwResult = c_aJobs[i].pfnDo(pszArg);
            return TRUE;
        }
    }
    return FALSE;
}

DWORD AdminJob_Do(const WCHAR *pszJob, const WCHAR *pszArg)
{
    WCHAR szArgs[MAX_PATH + 32];
    UINT i;

    if (g_sysint.GetRights() == RIGHTS_FULL)
    {
        for (i = 0; i < ARRAYSIZE(c_aJobs); i++)
        {
            if (lstrcmpW(pszJob, c_aJobs[i].pszJob) == 0)
                return c_aJobs[i].pfnDo(pszArg);
        }
        return IDS_FORALLFAIL;
    }

    Str_Copy(szArgs, ARRAYSIZE(szArgs), pszJob);
    if (pszArg[0] != L'\0')
    {
        Str_Cat(szArgs, ARRAYSIZE(szArgs), L" \"");
        Str_Cat(szArgs, ARRAYSIZE(szArgs), pszArg);
        Str_Cat(szArgs, ARRAYSIZE(szArgs), L"\"");
    }
    return g_sysint.RunAsAdmin(szArgs);
}
