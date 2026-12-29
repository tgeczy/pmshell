/*
 * COMCALLER.C
 *   Which program is calling, when another one uses an object of ours.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "comcaller.h"

#include <tlhelp32.h>

static DWORD s_idThread;    /* whose call was the last to come in */

static HRESULT STDMETHODCALLTYPE Filter_QueryInterface(IMessageFilter *p, REFIID riid, void **ppv)
{
    *ppv = IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IMessageFilter) ? p : NULL;
    return *ppv != NULL ? S_OK : E_NOINTERFACE;
}

/* It is there as long as the program. */
static ULONG STDMETHODCALLTYPE Filter_AddRef(IMessageFilter *p)
{
    (void)p;
    return 2;
}

static DWORD STDMETHODCALLTYPE Filter_HandleInComingCall(IMessageFilter *p, DWORD dwType, HTASK hCaller, DWORD dwTicks,
    LPINTERFACEINFO pii)
{
    (void)p;
    (void)dwType;
    (void)dwTicks;
    (void)pii;

    s_idThread = HandleToULong((HANDLE)hCaller);
    return SERVERCALL_ISHANDLED;
}

/* These two are as without a filter. */
static DWORD STDMETHODCALLTYPE Filter_RetryRejectedCall(IMessageFilter *p, HTASK hCallee, DWORD dwTicks, DWORD dwType)
{
    (void)p;
    (void)hCallee;
    (void)dwTicks;
    (void)dwType;
    return (DWORD)-1;
}

static DWORD STDMETHODCALLTYPE Filter_MessagePending(IMessageFilter *p, HTASK hCallee, DWORD dwTicks, DWORD dwType)
{
    (void)p;
    (void)hCallee;
    (void)dwTicks;
    (void)dwType;
    return PENDINGMSG_WAITDEFPROCESS;
}

static IMessageFilterVtbl s_vtbl = {
    Filter_QueryInterface, Filter_AddRef, Filter_AddRef, Filter_HandleInComingCall, Filter_RetryRejectedCall,
    Filter_MessagePending
};

static IMessageFilter s_filter = { &s_vtbl };

void ComCaller_Watch(BOOL fWatch)
{
    CoRegisterMessageFilter(fWatch ? &s_filter : NULL, NULL);
}

static DWORD GetProcessOf(DWORD idThread)
{
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    DWORD idProcess = 0;
    THREADENTRY32 te;
    BOOL fMore;

    if (hSnapshot == INVALID_HANDLE_VALUE)
        return 0;

    te.dwSize = sizeof(te);
    for (fMore = Thread32First(hSnapshot, &te); fMore && idProcess == 0; fMore = Thread32Next(hSnapshot, &te))
    {
        if (te.th32ThreadID == idThread)
            idProcess = te.th32OwnerProcessID;
    }

    CloseHandle(hSnapshot);
    return idProcess;
}

BOOL ComCaller_IsExplorer(void)
{
    DWORD idProcess = s_idThread != 0 ? GetProcessOf(s_idThread) : 0;
    BOOL fExplorer = FALSE;
    PROCESSENTRY32W pe;
    HANDLE hSnapshot;
    BOOL fMore;

    if (idProcess == 0)
        return FALSE;

    hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE)
        return FALSE;

    pe.dwSize = sizeof(pe);
    for (fMore = Process32FirstW(hSnapshot, &pe); fMore; fMore = Process32NextW(hSnapshot, &pe))
    {
        if (pe.th32ProcessID == idProcess)
        {
            fExplorer = lstrcmpiW(pe.szExeFile, L"explorer.exe") == 0;
            break;
        }
    }

    CloseHandle(hSnapshot);
    return fExplorer;
}
