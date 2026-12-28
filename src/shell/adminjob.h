/*
 * ADMINJOB.H
 *   The few things that take the rights of an administrator. A PMShell that
 *   has them does them itself. One that does not starts pmshell.exe once
 *   more with them, for this one thing: that is what the switches are for.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#define ADMINJOB_UPDATE     L"/update"      /* gets the newest PMShell and puts it in the place of this one */
#define ADMINJOB_GOBACK     L"/goback"      /* the files from before the update come back */
#define ADMINJOB_FORALL     L"/forall"      /* PMShell for all accounts, from the folder that follows; see place.h */
#define ADMINJOB_NOTFORALL  L"/notforall"   /* Explorer for all again */
#define ADMINJOB_ALWAYS     L"/always"      /* from now on PMShell starts as administrator without a question */

/*
 * Returns 0 if it is done. If not, the string that says why in the low word,
 * for an update with the error of the web in the high word; or
 * RIGHTS_REFUSED if the user said no.
 */
DWORD AdminJob_Do(const WCHAR *pszJob, const WCHAR *pszArg);

/* At the start: TRUE if this PMShell was started for such a thing. It is done then, and this is what to end with. */
BOOL AdminJob_WasAsked(const WCHAR *pszCommandLine, DWORD *pdwResult);
