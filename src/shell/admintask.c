/*
 * ADMINTASK.C
 *   A task that starts PMShell with the rights of an administrator.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "admintask.h"
#include "rights.h"
#include "util.h"

#include <oleauto.h>
#include <taskschd.h>

/* taskschd.h declares them, and the library that has them is not everywhere. */
static const CLSID c_clsidService = { 0x0f87369f, 0xa4e5, 0x4cfc, { 0xbd, 0x3e, 0x73, 0xe6, 0x15, 0x45, 0x72, 0xdd } };
static const IID c_iidService = { 0x2faba4c7, 0x4da9, 0x4013, { 0x96, 0x97, 0x20, 0xcc, 0x3f, 0xd4, 0x0f, 0x85 } };

#define SID_CCH     128
#define PROGRAM_CCH (MAX_PATH * 5)      /* each & takes five letters */
#define XML_CCH     (PROGRAM_CCH + 1600)

/*
 * A task runs with less than the usual priority, stops on battery and ends
 * after three days, unless it says otherwise.
 */
static const WCHAR c_szXml1[] =
    L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">"
    L"<Principals><Principal id=\"User\"><UserId>";
static const WCHAR c_szXml2[] =
    L"</UserId><LogonType>InteractiveToken</LogonType><RunLevel>HighestAvailable</RunLevel></Principal></Principals>"
    L"<Settings><MultipleInstancesPolicy>Parallel</MultipleInstancesPolicy>"
    L"<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries><StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"
    L"<AllowHardTerminate>false</AllowHardTerminate><ExecutionTimeLimit>PT0S</ExecutionTimeLimit><Priority>5</Priority></Settings>"
    L"<Actions Context=\"User\"><Exec><Command>";
static const WCHAR c_szXml3[] = L"</Command><Arguments>$(Arg0)</Arguments></Exec></Actions></Task>";

/* The program, as it stands in the text of the task. */
static void GetProgram(WCHAR *pszOut)
{
    WCHAR szProgram[MAX_PATH];
    const WCHAR *psz;
    UINT cch = 0;

    GetModuleFileNameW(NULL, szProgram, ARRAYSIZE(szProgram) - 1);
    szProgram[ARRAYSIZE(szProgram) - 1] = L'\0';
    for (psz = szProgram; *psz != L'\0'; psz++)
    {
        if (*psz == L'&')
        {
            Str_Copy(pszOut + cch, PROGRAM_CCH - cch, L"&amp;");
            cch += 5;
        }
        else
            pszOut[cch++] = *psz;
    }
    pszOut[cch] = L'\0';
}

/* One for each user. */
static BSTR MakeName(const WCHAR *pszSid)
{
    WCHAR szName[SID_CCH + 32];

    Str_Copy(szName, ARRAYSIZE(szName), L"PMShell as administrator ");
    Str_Cat(szName, ARRAYSIZE(szName), pszSid);
    return SysAllocString(szName);
}

/* Lets go with Close. */
typedef struct TASKS {
    HRESULT      hrCom;
    ITaskFolder *pFolder;
    BSTR         bstrName;
    WCHAR        szSid[SID_CCH];
} TASKS;

static void Close(TASKS *pt)
{
    if (pt->pFolder != NULL)
        ITaskFolder_Release(pt->pFolder);
    SysFreeString(pt->bstrName);
    if (SUCCEEDED(pt->hrCom))
        CoUninitialize();
}

static BOOL Open(TASKS *pt)
{
    ITaskService *pService = NULL;
    BSTR bstrRoot = SysAllocString(L"\\");
    VARIANT vNone;

    ZeroMemory(pt, sizeof(*pt));
    VariantInit(&vNone);
    pt->hrCom = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (Rights_GetUserSid(pt->szSid, ARRAYSIZE(pt->szSid)))
        pt->bstrName = MakeName(pt->szSid);

    if (pt->bstrName != NULL && bstrRoot != NULL &&
        SUCCEEDED(CoCreateInstance(&c_clsidService, NULL, CLSCTX_INPROC_SERVER, &c_iidService, (void **)&pService)))
    {
        if (FAILED(ITaskService_Connect(pService, vNone, vNone, vNone, vNone)) ||
            FAILED(ITaskService_GetFolder(pService, bstrRoot, &pt->pFolder)))
            pt->pFolder = NULL;
        ITaskService_Release(pService);
    }
    SysFreeString(bstrRoot);
    if (pt->pFolder != NULL)
        return TRUE;

    Close(pt);
    return FALSE;
}

/* The task, if it starts this program. */
static IRegisteredTask *Find(const TASKS *pt)
{
    WCHAR *pszProgram = Mem_Alloc(PROGRAM_CCH * sizeof(WCHAR));
    IRegisteredTask *pTask = NULL;
    BSTR bstrXml = NULL;
    BOOL fOurs = FALSE;

    if (pszProgram == NULL)
        return NULL;
    if (SUCCEEDED(ITaskFolder_GetTask(pt->pFolder, pt->bstrName, &pTask)) && pTask != NULL)
    {
        GetProgram(pszProgram);
        if (SUCCEEDED(IRegisteredTask_get_Xml(pTask, &bstrXml)) && bstrXml != NULL)
        {
            const WCHAR *psz = StrStrIW(bstrXml, pszProgram);

            /* From the first letter to the last. */
            fOurs = psz != NULL && psz > bstrXml && psz[-1] == L'>' && psz[lstrlenW(pszProgram)] == L'<';
            SysFreeString(bstrXml);
        }
        if (!fOurs)
        {
            IRegisteredTask_Release(pTask);
            pTask = NULL;
        }
    }
    else
        pTask = NULL;
    Mem_Free(pszProgram);
    return pTask;
}

BOOL AdminTask_Run(const WCHAR *pszArgs)
{
    IRegisteredTask *pTask;
    IRunningTask *pRunning = NULL;
    VARIANT vArgs;
    TASKS tasks;
    BOOL fStarted = FALSE;

    if (!Open(&tasks))
        return FALSE;
    pTask = Find(&tasks);
    if (pTask != NULL)
    {
        VariantInit(&vArgs);
        vArgs.vt = VT_BSTR;
        vArgs.bstrVal = SysAllocString(pszArgs);
        fStarted = SUCCEEDED(IRegisteredTask_Run(pTask, vArgs, &pRunning));
        if (fStarted && pRunning != NULL)
            IRunningTask_Release(pRunning);
        VariantClear(&vArgs);
        IRegisteredTask_Release(pTask);
    }
    Close(&tasks);
    return fStarted;
}

static BOOL Register(const TASKS *pt)
{
    WCHAR *pszXml = Mem_Alloc((XML_CCH + PROGRAM_CCH) * sizeof(WCHAR));
    WCHAR *pszProgram = pszXml + XML_CCH;
    IRegisteredTask *pTask = NULL;
    VARIANT vNone;
    BSTR bstrXml;
    BOOL fDone;

    if (pszXml == NULL)
        return FALSE;
    GetProgram(pszProgram);
    Str_Copy(pszXml, XML_CCH, c_szXml1);
    Str_Cat(pszXml, XML_CCH, pt->szSid);
    Str_Cat(pszXml, XML_CCH, c_szXml2);
    Str_Cat(pszXml, XML_CCH, pszProgram);
    Str_Cat(pszXml, XML_CCH, c_szXml3);
    bstrXml = SysAllocString(pszXml);
    Mem_Free(pszXml);

    VariantInit(&vNone);
    fDone = bstrXml != NULL && SUCCEEDED(ITaskFolder_RegisterTask(pt->pFolder, pt->bstrName, bstrXml,
        TASK_CREATE_OR_UPDATE, vNone, vNone, TASK_LOGON_INTERACTIVE_TOKEN, vNone, &pTask));
    if (fDone && pTask != NULL)
        IRegisteredTask_Release(pTask);
    SysFreeString(bstrXml);
    return fDone;
}

BOOL AdminTask_Make(void)
{
    IRegisteredTask *pTask;
    TASKS tasks;
    BOOL fDone;

    if (!Open(&tasks))
        return FALSE;
    pTask = Find(&tasks);
    fDone = pTask != NULL;
    if (fDone)
        IRegisteredTask_Release(pTask);
    else
        fDone = Register(&tasks);
    Close(&tasks);
    return fDone;
}

void AdminTask_Remove(void)
{
    TASKS tasks;

    if (!Open(&tasks))
        return;
    ITaskFolder_DeleteTask(tasks.pFolder, tasks.bstrName, 0);
    Close(&tasks);
}
