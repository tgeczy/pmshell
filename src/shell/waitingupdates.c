/*
 * WAITINGUPDATES.C
 *   Updates that wait for a shut down or a restart: see waitingupdates.h.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include <wuapi.h>
#include "waitingupdates.h"
#include "rights.h"

/* Not every compiler has these flags in its headers. */
#define LEAVE_RESTART           0x00000004
#define LEAVE_POWEROFF          0x00000008
#define LEAVE_INSTALLUPDATES    0x00000040

typedef DWORD (WINAPI *INITIATESHUTDOWNPROC)(WCHAR *, WCHAR *, DWORD, DWORD, DWORD);

static const GUID c_clsidSystemInformation =
    { 0xC01B9BA0, 0xBEA7, 0x41BA, { 0xB6, 0x04, 0xD0, 0xA3, 0x6F, 0x46, 0x91, 0x33 } };
static const GUID c_iidSystemInformation =
    { 0xADE87BF7, 0x7B56, 0x4275, { 0x8F, 0xAB, 0xB9, 0xB0, 0xE5, 0x91, 0x84, 0x4B } };

static INITIATESHUTDOWNPROC GetProc(void)
{
    return (INITIATESHUTDOWNPROC)(void *)GetProcAddress(GetModuleHandleW(L"advapi32.dll"), "InitiateShutdownW");
}

BOOL WaitingUpdates_Are(void)
{
    ISystemInformation *pInfo;
    VARIANT_BOOL fWait = VARIANT_FALSE;

    if (GetProc() == NULL || FAILED(CoCreateInstance(&c_clsidSystemInformation, NULL, CLSCTX_INPROC_SERVER,
        &c_iidSystemInformation, (void **)&pInfo)))
        return FALSE;

    if (FAILED(pInfo->lpVtbl->get_RebootRequired(pInfo, &fWait)))
        fWait = VARIANT_FALSE;
    pInfo->lpVtbl->Release(pInfo);

    return fWait != VARIANT_FALSE;
}

BOOL WaitingUpdates_Leave(BOOL fRestart)
{
    INITIATESHUTDOWNPROC pfn = GetProc();

    return pfn != NULL && Rights_Enable(SE_SHUTDOWN_NAME) &&
        pfn(NULL, NULL, 0, LEAVE_INSTALLUPDATES | (fRestart ? LEAVE_RESTART : LEAVE_POWEROFF),
            SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_MINOR_OTHER | SHTDN_REASON_FLAG_PLANNED) == ERROR_SUCCESS;
}
