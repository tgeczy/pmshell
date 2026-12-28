/*
 * JSON.C
 *   Reads what a web service answers, in JSON.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "json.h"
#include "util.h"

static const char *SkipSpace(const char *pch, const char *pchEnd)
{
    while (pch < pchEnd && (*pch == ' ' || *pch == '\t' || *pch == '\r' || *pch == '\n'))
        pch++;
    return pch;
}

/* From the opening quote to behind the closing one, or NULL. */
static const char *SkipString(const char *pch, const char *pchEnd)
{
    for (pch++; pch < pchEnd; pch++)
    {
        if (*pch == '\\')
            pch++;
        else if (*pch == '"')
            return pch + 1;
    }
    return NULL;
}

/* From the first character of a value to behind its last, or NULL. */
static const char *SkipValue(const char *pch, const char *pchEnd)
{
    const char *pchBegan = pch;
    UINT cDeep = 0;

    if (pch >= pchEnd)
        return NULL;

    if (*pch != '{' && *pch != '[' && *pch != '"')
    {
        while (pch < pchEnd && *pch != ',' && *pch != '}' && *pch != ']' && *pch != ' ' && *pch != '\r' && *pch != '\n')
            pch++;
        return pch > pchBegan ? pch : NULL;
    }

    while (pch != NULL && pch < pchEnd)
    {
        if (*pch == '"')
        {
            pch = SkipString(pch, pchEnd);
        }
        else
        {
            if (*pch == '{' || *pch == '[')
                cDeep++;
            else if (*pch == '}' || *pch == ']')
                cDeep--;
            pch++;
        }

        if (cDeep == 0)
            return pch;
    }
    return NULL;
}

BOOL Json_Open(const char *pch, DWORD cb, JSON *pjs)
{
    pjs->pch = SkipSpace(pch, pch + cb);
    pjs->pchEnd = SkipValue(pjs->pch, pch + cb);
    return pjs->pchEnd != NULL && SkipSpace(pjs->pchEnd, pch + cb) == pch + cb;
}

/* The next value inside an object or an array, from behind the bracket or the value before. */
static BOOL Next(const JSON *pjs, const char *pch, JSON *pjsOut)
{
    pch = SkipSpace(pch, pjs->pchEnd);
    if (pch < pjs->pchEnd && *pch == ',')
        pch = SkipSpace(pch + 1, pjs->pchEnd);
    if (pch >= pjs->pchEnd || *pch == '}' || *pch == ']')
        return FALSE;

    pjsOut->pch = pch;
    pjsOut->pchEnd = SkipValue(pch, pjs->pchEnd);
    return pjsOut->pchEnd != NULL;
}

BOOL Json_NextElement(const JSON *pjs, JSON *pjsElement)
{
    if (*pjs->pch != '[')
        return FALSE;
    return Next(pjs, pjsElement->pch == NULL ? pjs->pch + 1 : pjsElement->pchEnd, pjsElement);
}

BOOL Json_GetMember(const JSON *pjs, const char *pszName, JSON *pjsOut)
{
    int cchName = lstrlenA(pszName);
    const char *pch = pjs->pch + 1;
    JSON jsName;

    if (*pjs->pch != '{')
        return FALSE;

    while (Next(pjs, pch, &jsName))
    {
        pch = SkipSpace(jsName.pchEnd, pjs->pchEnd);
        if (*jsName.pch != '"' || pch >= pjs->pchEnd || *pch != ':')
            return FALSE;

        pch = SkipSpace(pch + 1, pjs->pchEnd);
        pjsOut->pch = pch;
        pjsOut->pchEnd = SkipValue(pch, pjs->pchEnd);
        if (pjsOut->pchEnd == NULL)
            return FALSE;

        if (jsName.pchEnd - jsName.pch == cchName + 2 && memcmp(jsName.pch + 1, pszName, (size_t)cchName) == 0)
            return TRUE;
        pch = pjsOut->pchEnd;
    }
    return FALSE;
}

static int HexDigit(char ch)
{
    if (ch >= '0' && ch <= '9')
        return ch - '0';
    ch |= 0x20;
    return ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : -1;
}

/* What follows a backslash, as UTF-16; moves on behind it. FALSE if it is nothing known. */
static BOOL Unescape(const char **ppch, const char *pchEnd, WCHAR *pch)
{
    static const char c_szFrom[] = "\"\\/bfnrt";
    static const char c_szTo[] = "\"\\/\b\f\n\r\t";
    const char *pchIn = *ppch;
    int i;

    if (pchIn < pchEnd && *pchIn == 'u' && pchEnd - pchIn > 4)
    {
        *pch = 0;
        for (i = 1; i <= 4; i++)
        {
            int nDigit = HexDigit(pchIn[i]);

            if (nDigit < 0)
                return FALSE;
            *pch = (WCHAR)(*pch << 4 | nDigit);
        }
        *ppch = pchIn + 5;
        return *pch != L'\0';
    }

    for (i = 0; pchIn < pchEnd && c_szFrom[i] != '\0'; i++)
    {
        if (*pchIn == c_szFrom[i])
        {
            *pch = (WCHAR)c_szTo[i];
            *ppch = pchIn + 1;
            return TRUE;
        }
    }
    return FALSE;
}

BOOL Json_GetString(const JSON *pjs, const char *pszName, WCHAR *pszOut, UINT cchOut)
{
    const char *pch;
    const char *pchEnd;
    UINT cch = 0;
    JSON js;

    pszOut[0] = L'\0';
    if (!Json_GetMember(pjs, pszName, &js) || *js.pch != '"')
        return FALSE;

    pch = js.pch + 1;
    pchEnd = js.pchEnd - 1;
    while (pch < pchEnd)
    {
        const char *pchPlain = pch;
        int cchPlain;

        while (pch < pchEnd && *pch != '\\')
            pch++;
        if (pch > pchPlain)
        {
            cchPlain = MultiByteToWideChar(CP_UTF8, 0, pchPlain, (int)(pch - pchPlain), pszOut + cch, (int)(cchOut - cch - 1));
            if (cchPlain == 0)
            {
                pch = pchPlain;     /* it does not fit */
                break;
            }
            cch += (UINT)cchPlain;
        }
        else
        {
            pch++;
            if (cch + 1 >= cchOut || !Unescape(&pch, pchEnd, &pszOut[cch]))
                break;
            cch++;
        }

        if (cch + 1 >= cchOut && pch < pchEnd)
            break;
        pszOut[cch] = L'\0';
    }

    if (pch < pchEnd)
        pszOut[0] = L'\0';
    return pch >= pchEnd;
}

BOOL Json_GetNumber(const JSON *pjs, const char *pszName, DWORD *pdwOut)
{
    const char *pch;
    DWORD dw = 0;
    JSON js;

    if (!Json_GetMember(pjs, pszName, &js))
        return FALSE;

    for (pch = js.pch; pch < js.pchEnd; pch++)
    {
        if (*pch < '0' || *pch > '9' || dw > (MAXDWORD - 9) / 10)
            return FALSE;
        dw = dw * 10 + (DWORD)(*pch - '0');
    }
    *pdwOut = dw;
    return TRUE;
}

BOOL Json_IsTrue(const JSON *pjs, const char *pszName)
{
    JSON js;

    return Json_GetMember(pjs, pszName, &js) && js.pchEnd - js.pch == 4 && memcmp(js.pch, "true", 4) == 0;
}
