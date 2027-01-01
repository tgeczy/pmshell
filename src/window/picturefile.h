/*
 * PICTUREFILE.H
 *   Reads a picture of the user's own, BMP or JPEG, which are those that
 *   Windows can load from 2000 on with nothing added.
 *
 * Copyright (c) 2027 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

/*
 * The picture, made smaller if it is much larger than a screen. *psize is
 * how large it is now. The caller deletes it. NULL if the file is not there,
 * is on another computer, or is no such picture.
 */
HBITMAP PictureFile_Load(const WCHAR *pszFile, SIZE *psize);

/* How large the picture in these bytes says it is. FALSE if it is none, or larger than anybody has. */
BOOL PictureFile_ReadSize(const BYTE *pb, DWORD cb, SIZE *psize);
