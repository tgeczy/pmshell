/********************************************************************

   wfnetftplist.h

   Reads what FTP servers write about their files: the form made for
   programs (MLSD), that of "ls -l", and that of "dir".

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2026 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#pragma once

#include <windows.h>

typedef struct {
   LPCSTR pszName;                        /* inside of the line */
   BOOL bFolder;
   LONGLONG cb;
   FILETIME ft;                           /* 0 if it is not told */
} NETFTPLINE;

/* One line, without its end; it is written into. FALSE if there is no file or folder in it. */
BOOL NetFtpReadFacts(LPSTR psz, NETFTPLINE *pLine);
BOOL NetFtpReadLine(LPSTR psz, NETFTPLINE *pLine);
