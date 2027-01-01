/*
 * UPDATE.C
 *   Looks for a newer PMShell, and has it installed.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "update.h"
#include "adminjob.h"
#include "install.h"
#include "logon.h"
#include "notify.h"
#include "percentbar.h"
#include "place.h"
#include "release.h"
#include "settings.h"
#include "sysint.h"
#include "textdlg.h"
#include "util.h"
#include "version.h"
#include "web.h"

#define IDT_UPDATE      43
#define FIRST_MS        90000               /* longer than a crash counts as one at the start, see crash.c */
#define AGAIN_MS        (30 * 60 * 1000)
#define POLL_MS         500                 /* while it looks by itself */
#define WAIT_MS         50                  /* while the user waits */

#define CB_LIST_MAX     (4 * 1024 * 1024)
#define CB_ZIP_MAX      (32 * 1024 * 1024)


enum { JOB_WORKING, JOB_DONE, JOB_GIVENUP };

/*
 * A search for the newest release, or the zip of one, on a thread of its
 * own. Whoever comes last frees it: the thread, if the job was given up,
 * else the one who asked. From when the new files are laid until then no
 * other job can touch their folder.
 */
typedef struct JOB {
    LONG    nState;
    BOOL    fInstall;
    volatile LONG cbDone;           /* so much of the zip is there */
    BOOL    fLaid;
    RELEASE release;                /* the one to get, or the one that was found */
    BOOL    fAsAdmin;               /* it is done by one with the rights for it */
    BOOL    fRefused;               /* and the user has not given them */
    UINT    idsWrong;               /* 0 if it went well */
    DWORD   dwWebError;
    BOOL    fTooOld;                /* this Windows cannot reach GitHub at all */
    WCHAR   szAbout[MAX_PATH];
    WCHAR   szNews[RELEASE_NEWS_CCH];   /* what is new, if a release was looked for and says it */
} JOB;

static LONG  s_cInFolder;           /* 1 while someone works in the folder */
static JOB  *s_pjobOwn;             /* what it does by itself */
static BOOL  s_fSettled;            /* the files from before an update are gone */

/* ---- The work ---- */

static DWORD GetOwnVersion(void)
{
    return RELEASE_VERSION(VER_MAJOR, VER_MINOR, VER_PATCH);
}

static UINT GetWebError(JOB *pjob, DWORD dwError)
{
    pjob->dwWebError = dwError;
    pjob->fTooOld = Web_IsTooOld(dwError);
    wnsprintfW(pjob->szAbout, ARRAYSIZE(pjob->szAbout), L"%u", dwError);
    return pjob->fTooOld ? IDS_UPDATE_TOOOLD : IDS_UPDATE_NOTREACHED;
}

static void Look(JOB *pjob)
{
    BYTE *pb;
    DWORD cb;
    DWORD dwError = g_sysint.GetFromWeb(L"https://" RELEASE_HOST RELEASE_PATH, CB_LIST_MAX, &pb, &cb, NULL);

    if (dwError != 0)
    {
        pjob->idsWrong = GetWebError(pjob, dwError);
        return;
    }
    if (!Release_FindNewest((const char *)pb, cb, RELEASE_KIND, &pjob->release))
        pjob->idsWrong = GetWebError(pjob, ERROR_INVALID_DATA);
    else
        Release_GetNews((const char *)pb, cb, RELEASE_KIND, GetOwnVersion(), pjob->szNews, ARRAYSIZE(pjob->szNews));
    Mem_Free(pb);
}

static void Get(JOB *pjob)
{
    WCHAR szDigest[SHA256_CCH];
    BYTE *pb;
    DWORD cb;
    DWORD dwError = g_sysint.GetFromWeb(pjob->release.szUrl, CB_ZIP_MAX, &pb, &cb, &pjob->cbDone);

    if (dwError != 0)
    {
        pjob->idsWrong = GetWebError(pjob, dwError);
        return;
    }

    Sha256_Get(pb, cb, szDigest);
    if (cb != pjob->release.cbZip ||
        (pjob->release.szDigest[0] != L'\0' && lstrcmpW(szDigest, pjob->release.szDigest) != 0))
        pjob->idsWrong = IDS_UPDATE_DAMAGED;
    else
    {
        Str_Copy(pjob->release.szDigest, ARRAYSIZE(pjob->release.szDigest), szDigest);
        while (pjob->nState != JOB_GIVENUP && !pjob->fLaid)
        {
            pjob->fLaid = InterlockedCompareExchange(&s_cInFolder, 1, 0) == 0;
            if (!pjob->fLaid)
                Sleep(WAIT_MS);
        }
        if (pjob->fLaid)
            pjob->idsWrong = Install_Lay(pb, cb, pjob->release.dwVersion, pjob->szAbout);
    }
    Mem_Free(pb);
}

/* Another PMShell does it from the beginning, and says how it went. It takes nothing from this one, which anybody could have started. */
static void HaveItDone(JOB *pjob)
{
    DWORD dwResult = AdminJob_Do(ADMINJOB_UPDATE, L"");

    if (dwResult == RIGHTS_REFUSED)
        pjob->fRefused = TRUE;
    else if (HIWORD(dwResult) != 0)
        pjob->idsWrong = GetWebError(pjob, HIWORD(dwResult));
    else
    {
        pjob->idsWrong = LOWORD(dwResult);
        Place_Get(pjob->szAbout, ARRAYSIZE(pjob->szAbout));
    }
}

static void FreeJob(JOB *pjob)
{
    if (pjob->fLaid)
    {
        Install_TakeAway();
        InterlockedExchange(&s_cInFolder, 0);
    }
    Mem_Free(pjob);
}

static void GiveUp(JOB *pjob)
{
    if (InterlockedExchange(&pjob->nState, JOB_GIVENUP) == JOB_DONE)
        FreeJob(pjob);
}

static BOOL IsDone(JOB *pjob)
{
    return InterlockedCompareExchange(&pjob->nState, JOB_DONE, JOB_DONE) == JOB_DONE;
}

static DWORD WINAPI JobThread(LPVOID pv)
{
    JOB *pjob = pv;

    if (pjob->fAsAdmin)
        HaveItDone(pjob);
    else if (pjob->fInstall)
        Get(pjob);
    else
        Look(pjob);

    if (InterlockedExchange(&pjob->nState, JOB_DONE) == JOB_GIVENUP)
        FreeJob(pjob);
    return 0;
}

/* pr: the release to install, or NULL to look for one. NULL if there is no thread for it. */
static JOB *Begin(const RELEASE *pr, BOOL fAsAdmin)
{
    JOB *pjob = Mem_Alloc(sizeof(JOB));
    HANDLE hThread;

    if (pjob == NULL)
        return NULL;

    if (pr != NULL)
    {
        pjob->fInstall = TRUE;
        pjob->fAsAdmin = fAsAdmin;
        pjob->release = *pr;
    }

    hThread = CreateThread(NULL, 0, JobThread, pjob, 0, NULL);
    if (hThread == NULL)
    {
        Mem_Free(pjob);
        return NULL;
    }
    CloseHandle(hThread);
    return pjob;
}

static BOOL IsNews(const RELEASE *pr)
{
    WCHAR szDigest[SHA256_CCH];

    Settings_GetInstalled(TEXT(VER_STRING), szDigest, ARRAYSIZE(szDigest));
    return Release_IsNews(pr, GetOwnVersion(), szDigest);
}

/* ---- By itself ---- */

/* In whole hours, which fit in a setting. */
static int GetHour(void)
{
    FILETIME ft;

    /* The upper half goes up every 429.4967 seconds. */
    GetSystemTimeAsFileTime(&ft);
    return MulDiv((int)ft.dwHighDateTime, 4294967, 3600 * 10000);
}

static BOOL IsTime(void)
{
    int nLast = Settings_GetLastLook();
    int nNow = GetHour();

    /* Later than now: the clock was wrong then. */
    return g_settings.nUpdateHours > 0 && (nLast > nNow || nNow - nLast >= g_settings.nUpdateHours);
}

/* The files from before may still be there long after, see Settings_SetStands. */
static BOOL IsJustInstalled(void)
{
    return Install_HasPrevious() && !Settings_GetStands(TEXT(VER_STRING));
}

BOOL Update_GoBack(void)
{
    if (!IsJustInstalled())
        return FALSE;
    if (g_sysint.GetRights() == RIGHTS_FULL || !Install_NeedsAdmin())
        return Install_GoBack();
    return AdminJob_Do(ADMINJOB_GOBACK, L"") == 0;
}

void Update_Start(void)
{
    WCHAR szText[128];

    if (IsJustInstalled())
    {
        wnsprintfW(szText, ARRAYSIZE(szText), Str_Load(IDS_UPDATE_DONE), TEXT(VER_STRING));
        Notify_Show(0, Str_Load(IDS_APPTITLE), szText, NIIF_INFO);
    }
    SetTimer(g_hwndFrame, IDT_UPDATE, FIRST_MS, NULL);
}

/* What went wrong is tried again half an hour later, without a word. */
static void Tell(const JOB *pjob)
{
    WCHAR szText[256];
    NOTE note;

    if (pjob->idsWrong == 0 || pjob->fTooOld)
        Settings_SetLastLook(GetHour());
    if (pjob->idsWrong != 0 || !IsNews(&pjob->release))
        return;

    ZeroMemory(&note, sizeof(note));
    note.dwFlags = NIIF_INFO;
    note.idCommand = IDM_HELP_UPDATE;
    wnsprintfW(szText, ARRAYSIZE(szText), Str_Load(IDS_UPDATE_NEWS), pjob->release.szVersion);
    Str_Copy(note.szTitle, ARRAYSIZE(note.szTitle), Str_Load(IDS_APPTITLE));
    Str_Copy(note.szText, ARRAYSIZE(note.szText), szText);
    Notify_ShowToast(&note);
}

BOOL Update_OnTimer(UINT_PTR idTimer)
{
    if (idTimer != IDT_UPDATE)
        return FALSE;

    if (s_pjobOwn != NULL)
    {
        if (IsDone(s_pjobOwn))
        {
            JOB *pjob = s_pjobOwn;

            s_pjobOwn = NULL;
            SetTimer(g_hwndFrame, IDT_UPDATE, AGAIN_MS, NULL);
            Tell(pjob);
            FreeJob(pjob);
        }
        return TRUE;
    }

    /* This PMShell has stood its test. One that has just put another in its place is not asked. */
    if (!s_fSettled && !Install_IsDone() && InterlockedCompareExchange(&s_cInFolder, 1, 0) == 0)
    {
        Install_ForgetPrevious();
        s_fSettled = TRUE;
        if (Install_HasPrevious())
            Settings_SetStands(TEXT(VER_STRING));
        InterlockedExchange(&s_cInFolder, 0);
    }

    if (IsTime())
        s_pjobOwn = Begin(NULL, FALSE);
    SetTimer(g_hwndFrame, IDT_UPDATE, s_pjobOwn != NULL ? POLL_MS : AGAIN_MS, NULL);
    return TRUE;
}

/* ---- When asked ---- */

/* What the dialog waits for: the job, and the release if it is to be installed. */
typedef struct WAITING {
    const RELEASE *pr;
    JOB *pjob;
} WAITING;

/* The size is the one that the list of releases gives, and may make no sense. Up to the most there can be, 100 times fits. */
static int GetPercent(const WAITING *pw)
{
    DWORD cbAll = pw->pr->cbZip;
    DWORD cbDone = min((DWORD)pw->pjob->cbDone, cbAll);

    return cbAll == 0 || cbAll > CB_ZIP_MAX ? PERCENT_UNKNOWN : (int)(cbDone * 100 / cbAll);
}

static INT_PTR CALLBACK WaitDlgProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    WCHAR szText[128];
    const WAITING *pw = (const WAITING *)GetWindowLongPtrW(hwndDlg, DWLP_USER);

    switch (uMsg)
    {
    case WM_INITDIALOG:
        if (pw != NULL)
            return TRUE;        /* not from Windows */
        pw = (const WAITING *)lParam;
        SetWindowLongPtrW(hwndDlg, DWLP_USER, lParam);
        wnsprintfW(szText, ARRAYSIZE(szText), Str_Load(pw->pr != NULL ? IDS_UPDATE_GETTING : IDS_UPDATE_LOOKING),
            pw->pr != NULL ? pw->pr->szVersion : L"");
        SetDlgItemTextW(hwndDlg, IDC_UPDATETEXT, szText);

        /* Only what this PMShell fetches can be counted. */
        if (pw->pr != NULL && !pw->pjob->fAsAdmin)
        {
            PercentBar_Begin(GetDlgItem(hwndDlg, IDC_UPDATEBAR));
            ShowWindow(GetDlgItem(hwndDlg, IDC_UPDATEBAR), SW_SHOW);
        }
        if (!SetTimer(hwndDlg, IDT_UPDATE, WAIT_MS, NULL))
            EndDialog(hwndDlg, IDCANCEL);

        /* What another program does cannot be called back. */
        if (pw->pjob->fAsAdmin)
            ShowWindow(GetDlgItem(hwndDlg, IDCANCEL), SW_HIDE);
        return TRUE;

    case WM_TIMER:
        if (pw->pr != NULL && !pw->pjob->fAsAdmin)
            PercentBar_Set(GetDlgItem(hwndDlg, IDC_UPDATEBAR), GetPercent(pw));
        if (IsDone(pw->pjob))
            EndDialog(hwndDlg, IDOK);
        return TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDCANCEL && !pw->pjob->fAsAdmin)
        {
            EndDialog(hwndDlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* Shows what is going on until it is done. NULL if it was cancelled, or went wrong and the user has been told. */
static JOB *Wait(HWND hwndOwner, const RELEASE *pr, BOOL fAsAdmin)
{
    WCHAR szError[16];
    WAITING w;

    w.pr = pr;
    w.pjob = Begin(pr, fAsAdmin);
    if (w.pjob == NULL)
    {
        wnsprintfW(szError, ARRAYSIZE(szError), L"%u", (UINT)ERROR_NOT_ENOUGH_MEMORY);
        Msg_Show(hwndOwner, IDS_UPDATE_NOTREACHED, szError, NULL, MB_OK | MB_ICONEXCLAMATION);
        return NULL;
    }

    if (DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(DLG_UPDATE), hwndOwner, WaitDlgProc, (LPARAM)&w) != IDOK)
    {
        GiveUp(w.pjob);
        return NULL;
    }

    /* The user has just said so to Windows, and need not be told. */
    if (w.pjob->fRefused)
    {
        FreeJob(w.pjob);
        return NULL;
    }

    if (w.pjob->idsWrong != 0)
    {
        Msg_Show(hwndOwner, w.pjob->idsWrong, w.pjob->szAbout, NULL, MB_OK | MB_ICONEXCLAMATION);
        FreeJob(w.pjob);
        return NULL;
    }
    return w.pjob;
}

static BOOL MayInstall(HWND hwndOwner, const JOB *pjob)
{
    WCHAR szAsk[512];

    /* In both No is on Enter: one that was meant for the button before is no yes. */
    if (pjob->szNews[0] != L'\0')
    {
        wnsprintfW(szAsk, ARRAYSIZE(szAsk), Str_Load(IDS_UPDATE_ASK), pjob->release.szVersion, TEXT(VER_STRING));
        return TextDlg_Show(g_hInst, hwndOwner, DLG_NEWS, pjob->szNews, NULL, NULL, szAsk) == IDYES;
    }

    return Msg_Show(hwndOwner, IDS_UPDATE_ASK, pjob->release.szVersion, TEXT(VER_STRING),
        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
}

/* Between finding a release and having it, the user is asked. */
static BOOL FindNews(HWND hwndOwner, RELEASE *pr)
{
    JOB *pjob = Wait(hwndOwner, NULL, FALSE);
    BOOL fYes = FALSE;

    if (pjob == NULL)
        return FALSE;
    *pr = pjob->release;
    Settings_SetLastLook(GetHour());

    if (IsNews(pr))
        fYes = MayInstall(hwndOwner, pjob);
    else
        Msg_Show(hwndOwner, IDS_UPDATE_NONE, TEXT(VER_STRING), NULL, MB_OK | MB_ICONINFORMATION);
    FreeJob(pjob);
    return fYes;
}

/*
 * For the moment there may be no pmshell.exe, and the power could fail: until
 * it is there again the next sign-in is Explorer's. Returns what it was.
 */
static BOOL LeaveShell(void)
{
    BOOL fChosen = Logon_GetChoice() == LOGON_SHELL;

    if (fChosen)
        g_sysint.SetShell(NULL);
    return fChosen;
}

/* The job, with the new files in their place. NULL if it did not come to that; the user knows why. */
static JOB *Install(HWND hwndOwner, const RELEASE *pr, BOOL (*pfnMay)(HWND hwndOwner))
{
    WCHAR szAbout[MAX_PATH];
    UINT idsWrong;
    BOOL fChosen;
    JOB *pjob;

    if (g_sysint.GetRights() != RIGHTS_FULL && Install_NeedsAdmin())
    {
        if (pfnMay != NULL && !pfnMay(hwndOwner))
            return NULL;
        fChosen = LeaveShell();
        pjob = Wait(hwndOwner, pr, TRUE);
        if (fChosen)
            Logon_SetShell();
        if (pjob != NULL)
            Install_SetDone();
        return pjob;
    }

    pjob = Wait(hwndOwner, pr, FALSE);
    if (pjob == NULL)
        return NULL;
    if (pfnMay == NULL || pfnMay(hwndOwner))
    {
        fChosen = LeaveShell();
        idsWrong = Install_Swap(szAbout);
        if (fChosen)
            Logon_SetShell();
        if (idsWrong == 0)
            return pjob;
        Msg_Show(hwndOwner, idsWrong, szAbout, NULL, MB_OK | MB_ICONEXCLAMATION);
    }
    FreeJob(pjob);
    return NULL;
}

BOOL Update_Ask(HWND hwndOwner, BOOL (*pfnMay)(HWND hwndOwner))
{
    RELEASE release;
    JOB *pjob;

    /* From the balloon, while a dialog of PMShell is open. */
    if (!IsWindowEnabled(hwndOwner))
    {
        SetForegroundWindow(GetLastActivePopup(hwndOwner));
        return FALSE;
    }

    if (!FindNews(hwndOwner, &release))
        return FALSE;
    pjob = Install(hwndOwner, &release, pfnMay);
    if (pjob == NULL)
        return FALSE;
    Settings_SetInstalled(pjob->release.szVersion, pjob->release.szDigest);
    FreeJob(pjob);
    return TRUE;
}

/* ---- As administrator, for another PMShell ---- */

DWORD Update_InstallNow(void)
{
    JOB *pjob = Mem_Alloc(sizeof(JOB));
    DWORD dwResult;

    if (pjob == NULL)
        return IDS_UPDATE_NOTWRITTEN;
    Look(pjob);
    if (pjob->idsWrong == 0 && pjob->release.dwVersion < GetOwnVersion())
        pjob->idsWrong = IDS_UPDATE_DAMAGED;
    if (pjob->idsWrong == 0)
        Get(pjob);
    if (pjob->idsWrong == 0)
        pjob->idsWrong = Install_Swap(pjob->szAbout);
    dwResult = MAKELONG(pjob->idsWrong, pjob->dwWebError);
    FreeJob(pjob);
    return dwResult;
}
