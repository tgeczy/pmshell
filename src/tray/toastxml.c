/*
 * TOASTXML.C
 *   What is in a toast.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "toastxml.h"
#include "util.h"
#include "xml.h"

typedef IStream *(WINAPI *PFNMEMSTREAM)(const BYTE *pb, UINT cb);

/* Where the reading is. */
typedef struct READING {
    IXmlReader   *pReader;
    TOAST        *pt;
    TOASTINPUT   *pInput;       /* the one whose choices come, or NULL */
    BOOL          fBinding;     /* inside the texts that are for a toast on this Windows */
    BOOL          fHadBinding;
    BOOL          fText;
    BOOL          fLine;        /* the next text begins a line */
    WCHAR         szPictures[256];  /* what is told of them, each on a line of its own */
    PFNTOASTVALUE pfnValue;
    void         *pv;
} READING;

/* pszArgs: the name of the attribute with what the program is told. FALSE if that is too long. */
static BOOL ReadAction(IXmlReader *pReader, TOASTACTION *pa, const WCHAR *pszArgs)
{
    BOOL fWhole = Xml_GetAttribute(pReader, pszArgs, pa->szArgs, ARRAYSIZE(pa->szArgs));

    if (Xml_IsAttribute(pReader, L"activationType", L"protocol"))
        pa->nKind = TOAST_ADDRESS;
    else if (Xml_IsAttribute(pReader, L"activationType", L"background"))
        pa->nKind = TOAST_BACKGROUND;
    else if (Xml_IsAttribute(pReader, L"activationType", L"system"))
        pa->nKind = lstrcmpiW(pa->szArgs, L"snooze") == 0 ? TOAST_SNOOZE : TOAST_DISMISS;
    else
        pa->nKind = TOAST_PROGRAM;

    return fWhole;
}

static void ReadButton(READING *pr)
{
    TOASTACTION *pa = &pr->pt->aButtons[pr->pt->cButtons];

    if (pr->pt->cButtons >= TOAST_BUTTONS)
        return;

    ZeroMemory(pa, sizeof(*pa));
    if (!ReadAction(pr->pReader, pa, L"arguments"))
        return;

    Xml_GetAttribute(pr->pReader, L"content", pa->szText, ARRAYSIZE(pa->szText));
    Xml_GetAttribute(pr->pReader, L"hint-inputId", pa->szInput, ARRAYSIZE(pa->szInput));

    /* These may come without a word of their own: Windows has them in its language. */
    if (pa->szText[0] == L'\0' && (pa->nKind == TOAST_SNOOZE || pa->nKind == TOAST_DISMISS))
        /* Not Str_Load: this is on a thread of its own. */
        LoadStringW(g_hInst, pa->nKind == TOAST_SNOOZE ? IDS_TOAST_SNOOZE : IDS_TOAST_DISMISS, pa->szText,
            ARRAYSIZE(pa->szText));
    if (pa->szText[0] != L'\0')
        pr->pt->cButtons++;
}

static void ReadInput(READING *pr)
{
    TOASTINPUT *pi = Xml_IsAttribute(pr->pReader, L"type", L"selection") ? &pr->pt->choose : &pr->pt->type;

    pr->pInput = NULL;
    if (pi->szId[0] != L'\0' || !Xml_GetAttribute(pr->pReader, L"id", pi->szId, ARRAYSIZE(pi->szId)))
        return;

    Xml_GetAttribute(pr->pReader, L"title", pi->szTitle, ARRAYSIZE(pi->szTitle));
    if (pi->szTitle[0] == L'\0')
        Xml_GetAttribute(pr->pReader, L"placeHolderContent", pi->szTitle, ARRAYSIZE(pi->szTitle));
    Xml_GetAttribute(pr->pReader, L"defaultInput", pi->szValue, ARRAYSIZE(pi->szValue));
    if (pi == &pr->pt->choose)
        pr->pInput = pi;
}

static void ReadChoice(READING *pr)
{
    TOASTCHOICE *pc;

    if (pr->pInput == NULL || pr->pInput->cChoices >= TOAST_CHOICES)
        return;

    pc = &pr->pInput->aChoices[pr->pInput->cChoices];
    if (Xml_GetAttribute(pr->pReader, L"id", pc->szId, ARRAYSIZE(pc->szId)) &&
        Xml_GetAttribute(pr->pReader, L"content", pc->szText, ARRAYSIZE(pc->szText)) && pc->szText[0] != L'\0')
        pr->pInput->cChoices++;
}

/* A file of the app's own is not played; the usual sound is, instead. */
static void ReadSound(READING *pr)
{
    static const WCHAR c_szEvent[] = L"ms-winsoundevent:";
    WCHAR szSource[ARRAYSIZE(c_szEvent) + NOTE_SOUND];

    pr->pt->fSilent = Xml_IsAttribute(pr->pReader, L"silent", L"true");
    if (Xml_GetAttribute(pr->pReader, L"src", szSource, ARRAYSIZE(szSource)) &&
        StrCmpNIW(szSource, c_szEvent, ARRAYSIZE(c_szEvent) - 1) == 0)
        Str_Copy(pr->pt->szSound, ARRAYSIZE(pr->pt->szSound), szSource + ARRAYSIZE(c_szEvent) - 1);
}

/* "{name}" stands for a text that is kept elsewhere. FALSE if this is none, or nobody knows it. */
static BOOL GetKept(const READING *pr, const WCHAR *psz, UINT cch, WCHAR *pszOut, UINT cchOut)
{
    WCHAR szName[TOAST_NAME];

    if (pr->pfnValue == NULL || cch < 2 || psz[0] != L'{' || psz[cch - 1] != L'}' || cch - 1 >= ARRAYSIZE(szName))
        return FALSE;

    Str_Copy(szName, cch - 1, psz + 1);
    return pr->pfnValue(pr->pv, szName, pszOut, cchOut);
}

/* One word alone is the name of a file or a number, and helps nobody. But Thai, Chinese and Japanese, which
   come after it in Unicode, are written without spaces. */
static BOOL IsDescription(const WCHAR *psz)
{
    for (; *psz != L'\0'; psz++)
    {
        if (*psz == L' ' || *psz >= 0x0E00)
            return TRUE;
    }

    return FALSE;
}

/* What a picture shows, if its program tells. */
static void ReadPicture(READING *pr)
{
    WCHAR szAlt[200];
    WCHAR szKept[200];
    WCHAR szFormat[64];
    WCHAR szLine[ARRAYSIZE(szAlt) + ARRAYSIZE(szFormat)];

    if (!pr->fBinding || !Xml_GetAttribute(pr->pReader, L"alt", szAlt, ARRAYSIZE(szAlt)))
        return;
    if (GetKept(pr, szAlt, lstrlenW(szAlt), szKept, ARRAYSIZE(szKept)))
        Str_Copy(szAlt, ARRAYSIZE(szAlt), szKept);

    StrTrimW(szAlt, L" \t\r\n");
    if (!IsDescription(szAlt) || !LoadStringW(g_hInst, IDS_TOAST_PICTURE, szFormat, ARRAYSIZE(szFormat)))
        return;

    wnsprintfW(szLine, ARRAYSIZE(szLine), szFormat, szAlt);
    if (lstrlenW(pr->szPictures) + lstrlenW(szLine) + 1 >= (int)ARRAYSIZE(pr->szPictures))
        return;
    if (pr->szPictures[0] != L'\0')
        Str_Cat(pr->szPictures, ARRAYSIZE(pr->szPictures), L"\n");
    Str_Cat(pr->szPictures, ARRAYSIZE(pr->szPictures), szLine);
}

/* After all that is written, wherever the picture stands. */
static void AddPictures(READING *pr)
{
    if (pr->szPictures[0] != L'\0' && pr->pt->szText[0] != L'\0')
        Str_Cat(pr->pt->szText, ARRAYSIZE(pr->pt->szText), L"\n");
    Str_Cat(pr->pt->szText, ARRAYSIZE(pr->pt->szText), pr->szPictures);
}

static void ReadElement(READING *pr, const WCHAR *pszName)
{
    BOOL fEmpty = IXmlReader_IsEmptyElement(pr->pReader);

    if (lstrcmpiW(pszName, L"toast") == 0)
        ReadAction(pr->pReader, &pr->pt->open, L"launch");
    else if (lstrcmpiW(pszName, L"action") == 0)
        ReadButton(pr);
    else if (lstrcmpiW(pszName, L"input") == 0)
        ReadInput(pr);
    else if (lstrcmpiW(pszName, L"selection") == 0)
        ReadChoice(pr);
    else if (lstrcmpiW(pszName, L"audio") == 0)
        ReadSound(pr);
    else if (lstrcmpiW(pszName, L"image") == 0)
        ReadPicture(pr);
    else if (lstrcmpiW(pszName, L"text") == 0)
        pr->fText = pr->fLine = pr->fBinding && !fEmpty;
    else if (lstrcmpiW(pszName, L"binding") == 0 && !fEmpty &&
        (!pr->fHadBinding || Xml_IsAttribute(pr->pReader, L"template", L"ToastGeneric")))
    {
        /* One made the way of Windows 8 may stand before it, with the same words. */
        pr->pt->szText[0] = pr->szPictures[0] = L'\0';
        pr->fBinding = pr->fHadBinding = TRUE;
    }
}

static void ReadText(READING *pr)
{
    WCHAR szValue[ARRAYSIZE(pr->pt->szText)];
    const WCHAR *psz = NULL;
    UINT cch = 0;

    if (!pr->fText || FAILED(IXmlReader_GetValue(pr->pReader, &psz, &cch)) || cch == 0)
        return;

    if (GetKept(pr, psz, cch, szValue, ARRAYSIZE(szValue)))
        psz = szValue;

    if (pr->fLine && pr->pt->szText[0] != L'\0')
        Str_Cat(pr->pt->szText, ARRAYSIZE(pr->pt->szText), L"\n");
    pr->fLine = FALSE;
    Str_Cat(pr->pt->szText, ARRAYSIZE(pr->pt->szText), psz);
}

static BOOL ReadAll(READING *pr)
{
    const WCHAR *pszName;
    XmlNodeType nType;
    HRESULT hr;

    while ((hr = IXmlReader_Read(pr->pReader, &nType)) == S_OK)
    {
        switch (nType)
        {
        case XmlNodeType_Element:
            if (SUCCEEDED(IXmlReader_GetLocalName(pr->pReader, &pszName, NULL)))
                ReadElement(pr, pszName);
            break;

        case XmlNodeType_EndElement:
            if (FAILED(IXmlReader_GetLocalName(pr->pReader, &pszName, NULL)))
                break;
            if (lstrcmpiW(pszName, L"text") == 0)
                pr->fText = FALSE;
            else if (lstrcmpiW(pszName, L"binding") == 0)
                pr->fBinding = FALSE;
            else if (lstrcmpiW(pszName, L"input") == 0)
                pr->pInput = NULL;
            break;

        case XmlNodeType_Text:
        case XmlNodeType_CDATA:
            ReadText(pr);
            break;

        default:
            break;
        }
    }

    return hr == S_FALSE;
}

BOOL ToastXml_Read(const void *pvXml, UINT cbXml, TOAST *pt, PFNTOASTVALUE pfnValue, void *pv)
{
    PFNMEMSTREAM pfnStream = (PFNMEMSTREAM)(void *)GetProcAddress(
        GetModuleHandleW(L"shlwapi.dll"), "SHCreateMemStream");
    READING reading;
    IStream *pStream = pfnStream != NULL ? pfnStream(pvXml, cbXml) : NULL;
    BOOL fRead = FALSE;

    ZeroMemory(pt, sizeof(*pt));
    ZeroMemory(&reading, sizeof(reading));
    reading.pt = pt;
    reading.pfnValue = pfnValue;
    reading.pv = pv;

    if (pStream == NULL)
        return FALSE;

    reading.pReader = Xml_Open(pStream);
    if (reading.pReader != NULL)
    {
        fRead = ReadAll(&reading);
        AddPictures(&reading);
        IXmlReader_Release(reading.pReader);
    }

    IStream_Release(pStream);
    return fRead;
}
