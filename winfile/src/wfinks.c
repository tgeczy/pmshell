/********************************************************************

   wfinks.c

   The colours of the names: see wfinks.h.

   Written for PMShell; not part of Microsoft's File Manager.

   Copyright (c) 2027 Tamas Geczy
   Licensed under the MIT License.

********************************************************************/

#include "winfile.h"
#include "wfinks.h"

COLORREF
InkOf(DWORD dwAttrs)
{
   /* On white, and on black. */
   static const COLORREF s_aCompressed[]  = { RGB(0, 0, 255),  RGB(130, 170, 255) };
   static const COLORREF s_aBoth[]        = { RGB(0, 95, 150), RGB(25, 160, 255) };
   static const COLORREF s_aEncrypted[]   = { RGB(0, 110, 0),  RGB(0, 192, 0) };
   static const COLORREF s_aSeveral[]     = { RGB(155, 75, 0), RGB(255, 165, 0) };
   COLORREF rgbBack = GetSysColor(COLOR_WINDOW);
   BOOL bDark = GetRValue(rgbBack) * 3 + GetGValue(rgbBack) * 6 + GetBValue(rgbBack) < 1280;
   HIGHCONTRAST hc;

   /* Who has chosen high contrast has chosen the colours too. */
   hc.cbSize = sizeof(hc);
   if (SystemParametersInfo(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON))
      return GetSysColor(COLOR_WINDOWTEXT);

   if (dwAttrs & ATTR_COMPRESSED)
      return (dwAttrs & ATTR_HARDLINK) ? s_aBoth[bDark] : s_aCompressed[bDark];
   if (dwAttrs & ATTR_ENCRYPTED)
      return s_aEncrypted[bDark];
   if (dwAttrs & ATTR_HARDLINK)
      return s_aSeveral[bDark];
   return GetSysColor(COLOR_WINDOWTEXT);
}
