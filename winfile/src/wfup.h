/********************************************************************

   wfup.h

   Alt+Up Arrow, which goes to the folder above, and Backspace, which
   goes back to where one was, both as in Explorer.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

/* TRUE if the message was one of these keys, and has been dealt with. */
BOOL UpOnMessage(PMSG pMsg);
