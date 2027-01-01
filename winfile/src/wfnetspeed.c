/********************************************************************

   wfnetspeed.c

   How fast, and how long: see wfnetspeed.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfnetspeed.h"

#include <shlwapi.h>

#define LOOKS_MAX       16          /* seconds: a server that hesitates does not throw the numbers about */
#define LOOKS_MIN       3

static struct { DWORD dwTime, cb; } s_aLooks[LOOKS_MAX];
static INT s_cLooks;

VOID
NetSpeedBegin(VOID)
{
   s_cLooks = 0;
}

VOID
NetSpeedLook(LONG cbMoved)
{
   if (s_cLooks == LOOKS_MAX)
      MoveMemory(&s_aLooks[0], &s_aLooks[1], --s_cLooks * sizeof(s_aLooks[0]));
   s_aLooks[s_cLooks].dwTime = GetTickCount();
   s_aLooks[s_cLooks++].cb = (DWORD)cbMoved;
}

/* Bits a second, or 0. */
static ULONGLONG
Speed(VOID)
{
   DWORD dwTime;

   if (s_cLooks < LOOKS_MIN)
      return 0;
   dwTime = s_aLooks[s_cLooks - 1].dwTime - s_aLooks[0].dwTime;
   return dwTime ? (ULONGLONG)(s_aLooks[s_cLooks - 1].cb - s_aLooks[0].cb) * 8000 / dwTime : 0;
}

static VOID
Append(LPWSTR psz, INT cch, UINT ids, INT n1, INT n2)
{
   WCHAR szFormat[128], sz[160];

   if (!LoadString(hAppInstance, ids, szFormat, COUNTOF(szFormat)))
      return;
   wnsprintfW(sz, COUNTOF(sz), szFormat, n1, n2);
   StrCatBuffW(psz, L", ", cch);
   StrCatBuffW(psz, sz, cch);
}

VOID
NetSpeedWords(ULONGLONG cbDone, ULONGLONG cbAll, LPWSTR psz, INT cch)
{
   WCHAR szDone[40], szAll[40], szFormat[128];
   ULONGLONG cBits = Speed(), cMinutes;

   StrFormatByteSizeW((LONGLONG)cbDone, szDone, COUNTOF(szDone));
   StrFormatByteSizeW((LONGLONG)cbAll, szAll, COUNTOF(szAll));
   LoadString(hAppInstance, cbAll ? IDS_NET_SAVEDOF : IDS_NET_SAVED, szFormat, COUNTOF(szFormat));
   wnsprintfW(psz, cch, szFormat, szDone, szAll);
   if (!cBits)
      return;

   if (cBits >= 1000000000)
      Append(psz, cch, IDS_JOB_GBPS, (INT)(cBits / 1000000000), (INT)(cBits / 100000000 % 10));
   else if (cBits >= 1000000)
      Append(psz, cch, IDS_JOB_MBPS, (INT)(cBits / 1000000), (INT)(cBits / 100000 % 10));
   else
      Append(psz, cch, IDS_JOB_KBPS, (INT)((cBits + 999) / 1000), 0);

   if (cbAll <= cbDone)
      return;
   cMinutes = ((cbAll - cbDone) * 8 / cBits + 59) / 60;
   if (cMinutes <= 1)
      Append(psz, cch, IDS_JOB_SOON, 0, 0);
   else if (cMinutes < 60)
      Append(psz, cch, IDS_JOB_MINUTES, (INT)cMinutes, 0);
   else if (cMinutes < 120)
      Append(psz, cch, IDS_JOB_HOUR, (INT)cMinutes - 60, 0);
   else if (cMinutes < 100 * 60)
      Append(psz, cch, IDS_JOB_HOURS, (INT)(cMinutes / 60), (INT)(cMinutes % 60));
}
