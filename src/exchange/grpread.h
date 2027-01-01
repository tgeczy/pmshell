/*
 * GRPREAD.H
 *   Reads the program groups of the old Program Managers: the .GRP files
 *   of Windows 3.1, as Microsoft has described them in the Programmer's
 *   Reference of 1992, volume 4, chapter 5; and those that Windows NT has
 *   in the registry, which are the same thing with wider numbers and
 *   Unicode text, as the groups of an NT 3.51 show.
 *
 *   The bytes may be from anywhere. Every offset and every length in them
 *   is checked before it is used, and a value that makes no sense makes
 *   the item, or the whole group, unreadable. Nothing is looked for on the
 *   disk, and nothing started.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include "grouprec.h"

enum { GRP_READ, GRP_NOTONE, GRP_DAMAGED, GRP_NOMEMORY };

/*
 * The group for GroupRec_Free, if it is GRP_READ. uCodePage is that of the
 * text in a file of Windows 3.1, which does not say it itself: 1252 for
 * Western Europe, 1250 for Central Europe.
 */
int GrpRead(const BYTE *pb, UINT cb, UINT uCodePage, GROUPREC **ppg);

/* TRUE if the text in it is Unicode, and the code page does not matter. */
BOOL GrpRead_IsUnicode(const BYTE *pb, UINT cb);
