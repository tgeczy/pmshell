/*
 * NOTEBOX.C
 *   The buttons of a notification.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "notebox.h"
#include "notify.h"
#include "sysint.h"
#include "toastxml.h"
#include "util.h"

static TOAST *s_pt;         /* the chosen one, if it has buttons */
static DWORD  s_idNote;
static int    s_cxList, s_cyList;  /* the list above the buttons, */
static int    s_cyTall;            /* and how tall without them */

static BOOL IsOneWithButtons(void)
{
    const NOTE *pn;
    UINT i;

    for (i = 0; (pn = Notify_Get(i)) != NULL; i++)
    {
        if (pn->cButtons > 0)
            return TRUE;
    }

    return FALSE;
}

void NoteBox_Begin(HWND hwndDlg)
{
    RECT rcList;
    RECT rcLast;

    GetWindowRect(GetDlgItem(hwndDlg, IDC_TRAYLIST), &rcList);
    GetWindowRect(GetDlgItem(hwndDlg, IDC_NOTEBUTTON), &rcLast);
    s_cxList = rcList.right - rcList.left;
    s_cyList = rcList.bottom - rcList.top;
    s_cyTall = rcLast.bottom - rcList.top;
}

void NoteBox_Place(HWND hwndDlg)
{
    SetWindowPos(GetDlgItem(hwndDlg, IDC_TRAYLIST), NULL, 0, 0, s_cxList, IsOneWithButtons() ? s_cyList : s_cyTall,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void NoteBox_End(void)
{
    Mem_Free(s_pt);
    s_pt = NULL;
    s_idNote = 0;
}

static void ShowControl(HWND hwndDlg, int nControl, BOOL fShow)
{
    HWND hwnd = GetDlgItem(hwndDlg, nControl);

    EnableWindow(hwnd, fShow);
    ShowWindow(hwnd, fShow ? SW_SHOWNA : SW_HIDE);
}

/* An & in a name is not a key to press. */
static void SetLabel(HWND hwndDlg, int nControl, const WCHAR *pszText)
{
    WCHAR szLabel[2 * ARRAYSIZE(s_pt->type.szTitle)];
    UINT i = 0;

    for (; *pszText != L'\0' && i < ARRAYSIZE(szLabel) - 2; pszText++)
    {
        if (*pszText == L'&')
            szLabel[i++] = L'&';
        szLabel[i++] = *pszText;
    }

    szLabel[i] = L'\0';
    SetDlgItemTextW(hwndDlg, nControl, szLabel);
}

static BOOL HasInput(const TOASTINPUT *pi)
{
    return s_pt != NULL && pi->szId[0] != L'\0';
}

static void ShowInputs(HWND hwndDlg)
{
    HWND hwndChoose = GetDlgItem(hwndDlg, IDC_NOTECHOOSE);
    BOOL fType = s_pt != NULL && HasInput(&s_pt->type);
    BOOL fChoose = s_pt != NULL && HasInput(&s_pt->choose) && s_pt->choose.cChoices > 0;
    int iChosen = 0;
    UINT i;

    ComboBox_ResetContent(hwndChoose);
    SetDlgItemTextW(hwndDlg, IDC_NOTETYPE, fType ? s_pt->type.szValue : L"");

    /* Without a name of its own it would be a box for nobody knows what. */
    if (fType)
        SetLabel(hwndDlg, IDC_NOTETYPELABEL,
            s_pt->type.szTitle[0] != L'\0' ? s_pt->type.szTitle : Str_Load(IDS_NOTE_TYPE));
    if (fChoose)
        SetLabel(hwndDlg, IDC_NOTECHOOSELABEL,
            s_pt->choose.szTitle[0] != L'\0' ? s_pt->choose.szTitle : Str_Load(IDS_NOTE_CHOOSE));

    for (i = 0; fChoose && i < s_pt->choose.cChoices; i++)
    {
        ComboBox_AddString(hwndChoose, s_pt->choose.aChoices[i].szText);
        if (lstrcmpW(s_pt->choose.aChoices[i].szId, s_pt->choose.szValue) == 0)
            iChosen = (int)i;
    }
    ComboBox_SetCurSel(hwndChoose, iChosen);

    ShowControl(hwndDlg, IDC_NOTETYPELABEL, fType);
    ShowControl(hwndDlg, IDC_NOTETYPE, fType);
    ShowControl(hwndDlg, IDC_NOTECHOOSELABEL, fChoose);
    ShowControl(hwndDlg, IDC_NOTECHOOSE, fChoose);
}

void NoteBox_Choose(HWND hwndDlg, DWORD idNote)
{
    const NOTE *pn = NULL;
    UINT i;

    NoteBox_End();
    for (i = 0; idNote != 0 && (pn = Notify_Get(i)) != NULL && pn->idNote != idNote; i++)
        ;

    /* Read now, not when it came: its program may have changed it, or taken it back. */
    if (pn != NULL && pn->cButtons > 0)
        s_pt = Mem_Alloc(sizeof(*s_pt));
    if (s_pt != NULL && !g_sysint.GetToast(pn->szApp, pn->idToast, s_pt))
        NoteBox_End();
    s_idNote = idNote;

    ShowInputs(hwndDlg);
    for (i = 0; i < TOAST_BUTTONS; i++)
    {
        BOOL fShow = s_pt != NULL && i < s_pt->cButtons;

        if (fShow)
            SetLabel(hwndDlg, IDC_NOTEBUTTON + (int)i, s_pt->aButtons[i].szText);
        ShowControl(hwndDlg, IDC_NOTEBUTTON + (int)i, fShow);
    }
}

/* The button that sends what was typed. */
static UINT FindSender(void)
{
    UINT i;

    for (i = 0; i < s_pt->cButtons; i++)
    {
        if (lstrcmpW(s_pt->aButtons[i].szInput, s_pt->type.szId) == 0)
            return i;
    }

    return 0;
}

int NoteBox_Press(HWND hwndDlg, int nControl)
{
    int iChosen = ComboBox_GetCurSel(GetDlgItem(hwndDlg, IDC_NOTECHOOSE));
    UINT iButton = (UINT)(nControl - IDC_NOTEBUTTON);

    if (s_pt == NULL || s_pt->cButtons == 0)
        return NOTEBOX_NOT;

    if (nControl == IDOK && GetFocus() == GetDlgItem(hwndDlg, IDC_NOTETYPE))
        iButton = FindSender();
    if (iButton >= s_pt->cButtons)
        return NOTEBOX_NOT;

    if (HasInput(&s_pt->type))
        GetDlgItemTextW(hwndDlg, IDC_NOTETYPE, s_pt->type.szValue, ARRAYSIZE(s_pt->type.szValue));
    if (iChosen >= 0 && (UINT)iChosen < s_pt->choose.cChoices)
        Str_Copy(s_pt->choose.szValue, ARRAYSIZE(s_pt->choose.szValue), s_pt->choose.aChoices[iChosen].szId);

    return Notify_Press(s_idNote, s_pt, &s_pt->aButtons[iButton]) ? NOTEBOX_CLOSE : NOTEBOX_STAY;
}
