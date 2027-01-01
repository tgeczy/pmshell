/*
 * RESULTS.H
 *   What a search has found, as the items of one group: the programs, and
 *   the settings of Windows below them. A line of its own says what comes
 *   and how many there are; it is an item like the others, so the arrow
 *   keys come to it, and Enter on it opens the whole list of that kind.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "model.h"

/* Which of them are shown. */
typedef enum { SHOW_ALL, SHOW_PROGRAMS, SHOW_SETTINGS } SHOWKIND;

typedef struct FOUND {
    UINT cPrograms;     /* as many as there are, shown or not */
    UINT cSettings;
} FOUND;

/* Fills the group afresh with what fits the text. */
void Results_Build(PMGROUP *pg, const WCHAR *pszText, SHOWKIND nShow, FOUND *pf);

/* The first one that is a program or a setting, -1 if there is none: the best match. */
int  Results_GetBest(const PMGROUP *pg);

/* What Enter on this line shows; and the line that shows this kind, or -1. */
SHOWKIND Results_GetKind(const PMITEM *pi);
int  Results_FindLine(const PMGROUP *pg, SHOWKIND nShow);
