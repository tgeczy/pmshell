/********************************************************************

   wfup.h

   Alt+Up Arrow, which goes to the folder above, as in Explorer and as
   Backspace does.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* TRUE if the message was that key, and has been dealt with. */
BOOL UpOnMessage(PMSG pMsg);
