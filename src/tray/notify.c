/*
 * NOTIFY.C
 *   Balloons, and the last ones there were.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "notify.h"
#include "aliassound.h"
#include "settings.h"
#include "sysint.h"
#include "toastxml.h"
#include "tray.h"
#include "util.h"

#define NOTES_MAX           20
#define TIP_CX              300
#define TIP_MARGIN          8
#define SECONDS_DEFAULT     7
#define SNOOZE_DEFAULT      9       /* minutes, as in Windows */
#define SNOOZE_MOST         (7 * 24 * 60)
#define SNOOZED_MAX         10

/* "Show notifications for" in the Ease of Access settings; Windows Vista and later. */
#define GET_MESSAGEDURATION 0x2016

static NOTE     s_aNotes[NOTES_MAX];    /* a ring */
static UINT     s_cNotes;
static UINT     s_iNewest;
static DWORD    s_idNewest;             /* the last number given to a notification */
static DWORD    s_idHad;                /* the last one that has had its turn */
static DWORD    s_idShown;              /* the one that is up, or about to be; or 0 */
static HWND     s_hwndTip;
static UINT_PTR s_idTimer;
static DWORD    s_dwUp;                 /* since when the balloon is up */
static WNDPROC  s_pfnTip;

/* ---- Taking turns ---- */

static VOID CALLBACK TipTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idTimer, DWORD dwTime);

static NOTE *Find(DWORD idNote)
{
    UINT i;

    for (i = 0; i < NOTES_MAX && idNote != 0; i++)
    {
        if (s_aNotes[i].idNote == idNote)
            return &s_aNotes[i];
    }

    return NULL;
}

/* A toast has no icon to tell. */
static void Tell(const NOTE *pn, int nWhat)
{
    if (pn != NULL && pn->idIcon != 0)
        Tray_Tell(pn->idIcon, nWhat);
}

/*
 * The next one that waits, if none is up. It is shown a moment later:
 * asked for from another program's call, that is answered first.
 */
static void ShowNext(void)
{
    const NOTE *pn = NULL;

    while (s_idShown == 0 && s_idHad < s_idNewest)
    {
        pn = Find(++s_idHad);
        if (pn != NULL && !pn->fTakenBack)
        {
            s_idShown = pn->idNote;
            s_idTimer = SetTimer(NULL, 0, USER_TIMER_MINIMUM, TipTimerProc);

            /* It waits for the next one to come. Else it would hold up them all. */
            if (s_idTimer == 0)
            {
                s_idShown = 0;
                s_idHad--;
                return;
            }
        }
    }
}

static void Hide(void)
{
    s_idShown = 0;
    KillTimer(NULL, s_idTimer);

    /* A new one is made each time, or the text of the last would be read again. */
    if (s_hwndTip != NULL)
        DestroyWindow(s_hwndTip);
    s_hwndTip = NULL;
}

/* The one that is up has had its time. */
static void End(void)
{
    const NOTE *pn = Find(s_idShown);

    Hide();
    Tell(pn, TRAY_BALLOONGONE);
    ShowNext();
}

/* ---- What it is ---- */

DWORD Notify_GetKind(const NOTE *pn)
{
    DWORD dwKind = pn->dwFlags & 0x0F;      /* NIIF_ICON_MASK */

    /* 4 is a picture of the program's own. That says nothing, and least of all that it is an error. */
    return dwKind >= NIIF_INFO && dwKind <= NIIF_ERROR ? dwKind : NIIF_NONE;
}

void Notify_GetTitle(const NOTE *pn, WCHAR *pszOut, UINT cchOut)
{
    DWORD dwKind = Notify_GetKind(pn);
    const WCHAR *pszKind = dwKind != NIIF_NONE ? Str_Load(IDS_NOTEKIND_INFO + dwKind - NIIF_INFO) : L"";

    /*
     * Many a program says so itself, and would be read twice. And that it is
     * information goes without saying: it would only stand before the rest.
     */
    if (dwKind <= NIIF_INFO || StrCmpNIW(pn->szTitle, pszKind, lstrlenW(pszKind)) == 0)
        Str_Copy(pszOut, cchOut, pn->szTitle);
    else if (pn->szTitle[0] == L'\0')
        Str_Copy(pszOut, cchOut, pszKind);
    else
        wnsprintfW(pszOut, (int)cchOut, Str_Load(IDS_NOTEKIND), pszKind, pn->szTitle);
}

/* ---- The balloon ---- */

static LRESULT CALLBACK TipProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    WNDPROC pfnTip = s_pfnTip;

    if (uMsg == WM_LBUTTONUP)
    {
        DWORD idNote = s_idShown;

        Hide();
        Notify_Click(idNote);
        ShowNext();     /* also when so many came that this one is forgotten */
        return 0;
    }

    return CallWindowProcW(pfnTip, hwnd, uMsg, wParam, lParam);
}

static UINT GetDuration(void)
{
    ULONG cSeconds = 0;

    if (!SystemParametersInfoW(GET_MESSAGEDURATION, 0, &cSeconds, 0) || cSeconds == 0)
        cSeconds = SECONDS_DEFAULT;

    return (UINT)cSeconds * 1000;
}

static BOOL IsOneWaiting(void)
{
    UINT i;

    for (i = 0; i < NOTES_MAX; i++)
    {
        if (s_aNotes[i].idNote > s_idHad && !s_aNotes[i].fTakenBack)
            return TRUE;
    }

    return FALSE;
}

/* How long the balloon stays from now on: not long if another one waits. */
static void SetTurn(void)
{
    DWORD dwUp = GetTickCount() - s_dwUp;
    UINT uTime = GetDuration();

    if (IsOneWaiting())
        uTime = min(uTime, NOTE_TURN);

    KillTimer(NULL, s_idTimer);
    s_idTimer = SetTimer(NULL, 0, uTime > dwUp ? uTime - dwUp : USER_TIMER_MINIMUM, TipTimerProc);
}

static BOOL MakeTip(const NOTE *pn)
{
    WCHAR szTitle[NOTE_TITLE];
    TOOLINFOW ti;
    RECT rcWork;
    RECT rcTip;

    s_hwndTip = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE, TOOLTIPS_CLASSW, NULL,
        WS_POPUP | TTS_BALLOON | TTS_NOPREFIX | TTS_ALWAYSTIP,
        0, 0, 0, 0, NULL, NULL, g_hInst, NULL);
    if (s_hwndTip == NULL)
        return FALSE;

    s_pfnTip = (WNDPROC)SetWindowLongPtrW(s_hwndTip, GWLP_WNDPROC, (LONG_PTR)TipProc);

    ZeroMemory(&ti, sizeof(ti));
    ti.cbSize = TTTOOLINFOW_V1_SIZE;
    ti.uFlags = TTF_TRACK | TTF_ABSOLUTE;
    ti.hwnd = g_hwndFrame;
    ti.lpszText = (WCHAR *)pn->szText;

    SendMessageW(s_hwndTip, TTM_SETMAXTIPWIDTH, 0, TIP_CX);
    SendMessageW(s_hwndTip, TTM_ADDTOOLW, 0, (LPARAM)&ti);

    /* TTI_INFO and so on, the pictures of Windows, have the same numbers as the kinds. */
    Notify_GetTitle(pn, szTitle, ARRAYSIZE(szTitle));
    if (szTitle[0] != L'\0')
        SendMessageW(s_hwndTip, TTM_SETTITLEW, Notify_GetKind(pn), (LPARAM)szTitle);

    /* Where the notification area would be. */
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &rcWork, 0);
    SendMessageW(s_hwndTip, TTM_TRACKPOSITION, 0, MAKELPARAM(rcWork.right, rcWork.bottom));
    SendMessageW(s_hwndTip, TTM_TRACKACTIVATE, TRUE, (LPARAM)&ti);

    /* It is as large as its text only now, and Windows would let it hang over the edge. */
    GetWindowRect(s_hwndTip, &rcTip);
    SetWindowPos(s_hwndTip, NULL, rcWork.right - (rcTip.right - rcTip.left) - TIP_MARGIN,
        rcWork.bottom - (rcTip.bottom - rcTip.top) - TIP_MARGIN, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    return TRUE;
}

/* Explorer's part, and nobody else plays one. */
static void PlayFor(const NOTE *pn)
{
    if (!g_settings.fNoteSound || (pn->dwFlags & NIIF_NOSOUND))
        return;

    g_sysint.PlayEvent(pn->szSound[0] != L'\0' ? pn->szSound :
        Windows_IsAtLeast(6, 2) ? SOUND_TOAST : SOUND_BALLOON);
}

/* Shows the balloon, and the next time takes it away. */
static VOID CALLBACK TipTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idTimer, DWORD dwTime)
{
    const NOTE *pn = Find(s_idShown);

    (void)hwnd;
    (void)uMsg;
    (void)dwTime;

    if (s_hwndTip != NULL)
    {
        End();
        return;
    }

    KillTimer(NULL, idTimer);
    if (pn != NULL && MakeTip(pn))
    {
        s_dwUp = GetTickCount();
        PlayFor(pn);
        SetTurn();
        Tell(pn, TRAY_BALLOONSHOWN);
    }
    else
    {
        s_idShown = 0;
        ShowNext();
    }
}

/* ---- For the rest of the program ---- */

static void Add(const NOTE *pnNew)
{
    NOTE *pn;

    s_iNewest = (s_iNewest + 1) % NOTES_MAX;
    s_cNotes = min(s_cNotes + 1, NOTES_MAX);

    pn = &s_aNotes[s_iNewest];
    *pn = *pnNew;
    pn->idNote = ++s_idNewest;
    pn->dwCame = GetTickCount();

    if (s_hwndTip != NULL)
        SetTurn();
    else
        ShowNext();
}

/* What is up and what still waits. It stays in the list. */
static void TakeBack(DWORD idIcon)
{
    const NOTE *pn = Find(s_idShown);
    UINT i;

    for (i = 0; i < NOTES_MAX; i++)
    {
        if (s_aNotes[i].idIcon == idIcon)
            s_aNotes[i].fTakenBack = TRUE;
    }

    if (pn != NULL && pn->idIcon == idIcon)
        End();
    else if (s_hwndTip != NULL)
        SetTurn();
}

void Notify_Show(DWORD idIcon, const WCHAR *pszTitle, const WCHAR *pszText, DWORD dwFlags)
{
    const NOTE *pn = Find(s_idShown);
    NOTE note;

    if (pszText[0] == L'\0')
    {
        TakeBack(idIcon);
        return;
    }

    /* The icon's own last one, if it has been seen, makes way at once. */
    if (pn != NULL && pn->idIcon == idIcon && s_hwndTip != NULL)
        End();

    ZeroMemory(&note, sizeof(note));
    note.idIcon = idIcon;
    note.dwFlags = dwFlags;
    Str_Copy(note.szTitle, ARRAYSIZE(note.szTitle), pszTitle);
    Str_Copy(note.szText, ARRAYSIZE(note.szText), pszText);
    Add(&note);
}

void Notify_ShowToast(const NOTE *pn)
{
    Add(pn);
}

/* ---- What is done with a toast ---- */

/* Those that are to come again, until their timer does. */
static struct {
    UINT_PTR idTimer;
    NOTE     note;
} s_aSnoozed[SNOOZED_MAX];

static VOID CALLBACK SnoozeTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idTimer, DWORD dwTime)
{
    UINT i;

    (void)hwnd;
    (void)uMsg;
    (void)dwTime;

    KillTimer(NULL, idTimer);
    for (i = 0; i < SNOOZED_MAX; i++)
    {
        if (s_aSnoozed[i].idTimer == idTimer)
        {
            s_aSnoozed[i].idTimer = 0;
            Add(&s_aSnoozed[i].note);
            return;
        }
    }
}

/* FALSE if there is no place: then it stays in the list. */
static BOOL Snooze(const NOTE *pn, const TOAST *pt, const TOASTACTION *pa)
{
    int nMinutes = SNOOZE_DEFAULT;
    UINT i;

    /* The choices of a snooze are minutes. */
    if (pa->szInput[0] != L'\0' && lstrcmpW(pa->szInput, pt->choose.szId) == 0 && StrToIntW(pt->choose.szValue) > 0)
        nMinutes = min(StrToIntW(pt->choose.szValue), SNOOZE_MOST);

    for (i = 0; i < SNOOZED_MAX && s_aSnoozed[i].idTimer != 0; i++)
        ;
    if (i == SNOOZED_MAX)
        return FALSE;

    s_aSnoozed[i].note = *pn;
    s_aSnoozed[i].note.fTakenBack = FALSE;
    s_aSnoozed[i].idTimer = SetTimer(NULL, 0, (UINT)nMinutes * 60000, SnoozeTimerProc);
    return s_aSnoozed[i].idTimer != 0;
}

void Notify_OpenApp(const WCHAR *pszApp)
{
    WCHAR szPath[ARRAYSIZE(s_aNotes[0].szApp) + 32];

    if (pszApp[0] == L'\0')
        return;

    Str_Copy(szPath, ARRAYSIZE(szPath), L"shell:AppsFolder\\");
    Str_Cat(szPath, ARRAYSIZE(szPath), pszApp);
    g_sysint.Launch(NULL, szPath, FALSE);
}

/* TRUE if a program comes to the front. */
static BOOL Act(const NOTE *pn, const TOAST *pt, const TOASTACTION *pa)
{
    switch (pa->nKind)
    {
    case TOAST_SNOOZE:
        return !Snooze(pn, pt, pa);

    case TOAST_DISMISS:
        return FALSE;

    case TOAST_ADDRESS:
        g_sysint.Launch(NULL, pa->szArgs, FALSE);
        return TRUE;
    }

    if (g_sysint.TellToast(pn->szApp, pa, pt))
        return pa->nKind != TOAST_BACKGROUND;

    /* It has no ear for that: then it is at least opened. */
    Notify_OpenApp(pn->szApp);
    return TRUE;
}

/* A click on the toast itself: its program may show just what it is about. */
static void OpenToast(const NOTE *pn)
{
    TOAST *pt = pn->idToast != 0 ? Mem_Alloc(sizeof(*pt)) : NULL;

    if (pt != NULL && g_sysint.GetToast(pn->szApp, pn->idToast, pt))
        Act(pn, pt, &pt->open);
    else
        Notify_OpenApp(pn->szApp);
    Mem_Free(pt);
}

/* Out of the list. The others keep their order. */
static void Remove(DWORD idNote)
{
    UINT i;

    for (i = 0; i < s_cNotes && s_aNotes[(s_iNewest + NOTES_MAX - i) % NOTES_MAX].idNote != idNote; i++)
        ;
    if (i == s_cNotes)
        return;

    for (; i + 1 < s_cNotes; i++)
        s_aNotes[(s_iNewest + NOTES_MAX - i) % NOTES_MAX] = s_aNotes[(s_iNewest + 2 * NOTES_MAX - i - 1) % NOTES_MAX];
    ZeroMemory(&s_aNotes[(s_iNewest + NOTES_MAX - i) % NOTES_MAX], sizeof(s_aNotes[0]));
    s_cNotes--;
}

/* It has done its work, whether it is up or still waits. */
static void SeenTo(NOTE *pn)
{
    pn->fTakenBack = TRUE;
    if (pn->idNote == s_idShown)
        Hide();
}

/* The one that is up may have been kept short for the one that was seen to. */
static void GoOn(void)
{
    if (s_hwndTip != NULL)
        SetTurn();
    else
        ShowNext();
}

BOOL Notify_Press(DWORD idNote, const TOAST *pt, const TOASTACTION *pa)
{
    NOTE *pn = Find(idNote);
    BOOL fOpens;

    if (pn == NULL)
        return FALSE;

    SeenTo(pn);
    fOpens = Act(pn, pt, pa);
    if (!fOpens)
        Remove(idNote);
    GoOn();
    return fOpens;
}

void Notify_Click(DWORD idNote)
{
    NOTE *pn = Find(idNote);

    if (pn == NULL)
        return;

    SeenTo(pn);
    if (pn->idIcon != 0)
    {
        Tell(pn, TRAY_BALLOONCLICK);
    }
    else if (pn->idCommand != 0)
    {
        PostMessageW(g_hwndFrame, WM_COMMAND, pn->idCommand, 0);
    }
    else if (pn->szOpen[0] != L'\0')
    {
        g_sysint.Launch(NULL, pn->szOpen, FALSE);
    }
    else
    {
        OpenToast(pn);
    }

    GoOn();
}

void Notify_Stop(void)
{
    UINT i;

    s_idHad = s_idNewest;
    if (s_idShown != 0)
        End();

    for (i = 0; i < SNOOZED_MAX; i++)
    {
        if (s_aSnoozed[i].idTimer != 0)
            KillTimer(NULL, s_aSnoozed[i].idTimer);
        s_aSnoozed[i].idTimer = 0;
    }
}

/* That one and all before it are gone for good, with what was in them. */
static void Forget(UINT iNote)
{
    UINT i;

    for (i = iNote; i < s_cNotes; i++)
        ZeroMemory(&s_aNotes[(s_iNewest + NOTES_MAX - i) % NOTES_MAX], sizeof(s_aNotes[0]));

    s_cNotes = iNote;
}

const NOTE *Notify_Get(UINT iNote)
{
    const NOTE *pn;

    if (iNote >= s_cNotes)
        return NULL;

    /* From the newest back: after one that is too old there are only older ones. */
    pn = &s_aNotes[(s_iNewest + NOTES_MAX - iNote) % NOTES_MAX];
    if (g_settings.nNoteMinutes > 0 &&
        GetTickCount() - pn->dwCame >= (DWORD)g_settings.nNoteMinutes * 60000)
    {
        Forget(iNote);
        return NULL;
    }

    return pn;
}
