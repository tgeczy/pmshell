/*
 * STOCKICON.H
 *   Windows' own pictures, for what it has a well-known one of: a warning,
 *   an error, a drive that can be unplugged. They look the way this Windows
 *   looks. What only PMShell has keeps the pictures of PMShell.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/* By Windows' numbers for them, SHSTOCKICONID. */
#define STOCK_DRIVE     7       /* one that can be unplugged */
#define STOCK_WARNING   78
#define STOCK_INFO      79
#define STOCK_ERROR     80

/*
 * In just the size that is asked for; to be destroyed with DestroyIcon. NULL
 * if this Windows has none: before Windows Vista that is all but the last
 * three. Then it is time for a picture of our own.
 */
HICON StockIcon_Load(int nWhat, int cx);
