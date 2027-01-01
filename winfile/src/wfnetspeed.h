/********************************************************************

   wfnetspeed.h

   How fast something goes, and how long it will still take, in words.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* From the beginning again: something else goes now, or after a pause. */
VOID NetSpeedBegin(VOID);

/* Once a second. cbMoved is a number that only ever goes up, and round. */
VOID NetSpeedLook(LONG cbMoved);

/* "45 MB of 120 MB, 12.3 Mbps, about 2 minutes left". cbAll is 0 if nobody knows. */
VOID NetSpeedWords(ULONGLONG cbDone, ULONGLONG cbAll, LPWSTR psz, INT cch);
