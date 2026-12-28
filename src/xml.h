/*
 * XML.H
 *   Reads XML, with the reader that is part of Windows.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#pragma once

#include <xmllite.h>

/* A reader at the start of the stream, which may be let go after that; NULL if there is none. */
IXmlReader *Xml_Open(IStream *pStream);

/* At an element: "" if it has no such attribute. FALSE if it is too long for the place, and so of no use. */
BOOL Xml_GetAttribute(IXmlReader *pReader, const WCHAR *pszName, WCHAR *pszOut, UINT cchOut);
BOOL Xml_IsAttribute(IXmlReader *pReader, const WCHAR *pszName, const WCHAR *pszValue);
