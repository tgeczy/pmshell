/*
 * GROUPCOLOR.C
 *   The colour behind the items of a group.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "groupcolor.h"
#include "colordlg.h"
#include "colors.h"
#include "settings.h"
#include "util.h"

void GroupColor_Read(PMGROUP *pg)
{
    pg->crOwn = pg->fResults ? CLR_DEFAULT : Settings_GetGroupColor(pg->pszRel);
}

BOOL GroupColor_IsOwn(const PMGROUP *pg)
{
    return pg->crOwn != CLR_DEFAULT && !Colors_IsHighContrast();
}

static void Get(const PMGROUP *pg, COLORREF *pcrBack, COLORREF *pcrText)
{
    BOOL fOwn = GroupColor_IsOwn(pg);

    *pcrBack = fOwn ? pg->crOwn : GetSysColor(COLOR_WINDOW);
    *pcrText = fOwn ? Colors_TextOn(pg->crOwn) : GetSysColor(COLOR_WINDOWTEXT);
}

HBRUSH GroupColor_Take(const PMGROUP *pg, HDC hdc)
{
    COLORREF crBack, crText;

    Get(pg, &crBack, &crText);
    SetBkColor(hdc, crBack);
    SetTextColor(hdc, crText);
    return Colors_TakeBrush(hdc, crBack);
}

void GroupColor_Apply(const PMGROUP *pg)
{
    COLORREF crBack, crText;

    if (pg->hwndList == NULL)
        return;

    Get(pg, &crBack, &crText);
    ListView_SetBkColor(pg->hwndList, crBack);
    ListView_SetTextBkColor(pg->hwndList, crBack);
    ListView_SetTextColor(pg->hwndList, crText);
    InvalidateRect(pg->hwndList, NULL, TRUE);
}

void GroupColor_Choose(HWND hwndOwner, PMGROUP *pg)
{
    WCHAR szTitle[MAX_PATH + 64];
    COLORREF cr;

    if (pg == NULL || pg->fResults)
    {
        Msg_Show(hwndOwner, IDS_NOGROUP, NULL, NULL, MB_OK | MB_ICONINFORMATION);
        return;
    }

    wnsprintfW(szTitle, ARRAYSIZE(szTitle), Str_Load(IDS_COLOR_GROUPTITLE), pg->pszName);
    cr = pg->crOwn;
    if (!ColorDlg_Ask(hwndOwner, szTitle, GetSysColor(COLOR_WINDOW), &cr))
        return;

    pg->crOwn = cr;
    Settings_SetGroupColor(pg->pszRel, cr);
    GroupColor_Apply(pg);
}
