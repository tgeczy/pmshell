/*
 * GRPWRITE.H
 *   Writes groups as the old Program Managers have them: a .GRP file of
 *   Windows 3.1, or what Windows NT keeps in the registry.
 *
 *   For Windows 3.1 one small picture is stored, for all items the same, and
 *   the group says that it was made for a screen that does not exist. Then
 *   Program Manager fetches the real ones from the programs itself. The one
 *   of Windows 2000 never does that: there the items bring their pictures
 *   along, as many as there is room for, and the others are shown with a
 *   neutral one. Both were measured.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "grouprec.h"

#define GRP_ITEMS_MOST  50      /* in one group; the one of Windows 2000 refuses number 51 as well */

typedef struct GRPFORMAT {
    BOOL fWide;                 /* Windows NT: Unicode, and numbers of 32 bits */
    UINT uCodePage;             /* of Windows 3.1 */
    UINT cbMost;                /* for a group; more go into another one */
} GRPFORMAT;

/* Why an item cannot be in such a group at all. */
enum { GRPITEM_FITS, GRPITEM_LETTERS, GRPITEM_LONG };
int GrpWrite_CheckItem(const GROUPITEM *pi, const GRPFORMAT *pf);

/* TRUE if all letters are in the code page; always for Windows NT. */
BOOL GrpWrite_HasLetters(const WCHAR *psz, const GRPFORMAT *pf);

/*
 * A group with the items from iFirst on, as many as fit but not more than
 * cMost, if that is not 0; pcTaken gets how
 * many, and pcPlain, if it is not NULL, how many of them have no picture.
 * All of them must have passed the check. Free the bytes with Mem_Free;
 * NULL if there is no memory.
 */
BYTE *GrpWrite(const GROUPREC *pg, const WCHAR *pszTitle, UINT iFirst, UINT cMost, const GRPFORMAT *pf, UINT *pcb,
    UINT *pcTaken, UINT *pcPlain);
