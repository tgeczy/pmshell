/*
 * ADMINSTART.C
 *   Always running as administrator.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "adminstart.h"
#include "admintask.h"
#include "handover.h"
#include "logon.h"
#include "notify.h"
#include "rights.h"
#include "settings.h"
#include "util.h"

/* Of the session: one PMShell without the rights waits for one with them. */
static const WCHAR c_szThere[] = L"PMShellAsAdministrator";

/* Long, for the first sign-in after the computer has started. */
#define THERE_MS    30000

/* Not as the shell. It says nothing to PMShell; the task wants a word there. */
#define BESIDE      L"/beside"

BOOL AdminStart_Switch(BOOL fShell)
{
    HANDLE hThere;
    BOOL fThere;

    /* An older one waits for just this one, and would take the end of it for a crash. */
    if (Handover_IsAwaited())
        return FALSE;

    if (!g_settings.fAdmin || Rights_Get() != RIGHTS_ONREQUEST)
        return FALSE;

    hThere = CreateEventW(NULL, TRUE, FALSE, c_szThere);
    if (hThere == NULL)
        return FALSE;

    AllowSetForegroundWindow(ASFW_ANY);
    fThere = AdminTask_Run(fShell ? LOGON_SHELLSWITCH : BESIDE) && WaitForSingleObject(hThere, THERE_MS) == WAIT_OBJECT_0;
    CloseHandle(hThere);
    return fThere;
}

void AdminStart_Tell(void)
{
    if (g_settings.fAdmin && Rights_Get() == RIGHTS_ONREQUEST)
        Notify_Show(0, Str_Load(IDS_APPTITLE), Str_Load(IDS_NOTADMIN), NIIF_WARNING);
}

void AdminStart_TellThere(void)
{
    HANDLE hThere;

    if (!Rights_AreRaised())
        return;
    hThere = OpenEventW(EVENT_MODIFY_STATE, FALSE, c_szThere);
    if (hThere != NULL)
    {
        SetEvent(hThere);
        CloseHandle(hThere);
    }
}

void AdminStart_Update(void)
{
    if (!Rights_AreRaised())
        return;
    if (g_settings.fAdmin)
        AdminTask_Make();
    else
        AdminTask_Remove();
}
