/*
 * A11Y.C
 *   What a screen reader needs from a plain Win32 list.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "a11y.h"

#include <initguid.h>
#include <oleacc.h>

/* Newer than some toolchains' headers. */
#ifndef EVENT_OBJECT_LIVEREGIONCHANGED
#define EVENT_OBJECT_LIVEREGIONCHANGED 0x8019
#endif

/*
 * The names go through the system's own annotation service, so the
 * controls stay standard ones and no accessible object of ours stands
 * between them and the screen reader.
 */
static IAccPropServices *GetAnnotationService(void)
{
    static IAccPropServices *s_pServices;

    if (s_pServices == NULL)
    {
        CoCreateInstance(&CLSID_AccPropServices, NULL, CLSCTX_INPROC_SERVER,
            &IID_IAccPropServices, (void **)&s_pServices);
    }

    return s_pServices;
}

static void SetText(HWND hwnd, MSAAPROPID propid, const WCHAR *pszText)
{
    IAccPropServices *pServices = GetAnnotationService();

    if (pServices != NULL)
        IAccPropServices_SetHwndPropStr(pServices, hwnd, (DWORD)OBJID_CLIENT, CHILDID_SELF, propid, pszText);
}

void A11y_SetName(HWND hwnd, const WCHAR *pszName)
{
    SetText(hwnd, PROPID_ACC_NAME, pszName);
}

void A11y_SetDescription(HWND hwnd, const WCHAR *pszText)
{
    SetText(hwnd, PROPID_ACC_DESCRIPTION, pszText);
}

/* ---- The default action ---- */

static const WCHAR c_szAction[] = L"PMShellAction";

static HRESULT STDMETHODCALLTYPE Action_QueryInterface(IAccPropServer *pThis, REFIID riid, void **ppv)
{
    *ppv = IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IAccPropServer) ? pThis : NULL;
    return *ppv != NULL ? S_OK : E_NOINTERFACE;
}

/* There is one for all lists, as long as the program runs, so nobody counts. */
static ULONG STDMETHODCALLTYPE Action_Count(IAccPropServer *pThis)
{
    (void)pThis;
    return 1;
}

/* To ask for this property is to ask for the action. What it opens may take long, so it is only posted. */
static HRESULT STDMETHODCALLTYPE Action_GetPropValue(IAccPropServer *pThis, const BYTE *pIdentity, DWORD cbIdentity,
    MSAAPROPID propid, VARIANT *pvar, BOOL *pfHas)
{
    IAccPropServices *pServices = GetAnnotationService();
    DWORD idObject, idChild;
    HWND hwnd;
    UINT uMsg;

    (void)pThis;
    pvar->vt = VT_EMPTY;
    *pfHas = FALSE;
    if (!IsEqualGUID(&propid, &PROPID_ACC_DODEFAULTACTION) || pServices == NULL ||
        FAILED(IAccPropServices_DecomposeHwndIdentityString(pServices, pIdentity, cbIdentity, &hwnd, &idObject,
            &idChild)) ||
        idObject != (DWORD)OBJID_CLIENT || idChild == CHILDID_SELF)
        return S_OK;

    uMsg = (UINT)(UINT_PTR)GetPropW(hwnd, c_szAction);
    *pfHas = uMsg != 0 && PostMessageW(GetParent(hwnd), uMsg, idChild - 1, (LPARAM)hwnd);
    return S_OK;
}

void A11y_SetLineAction(HWND hwndList, UINT uMsg)
{
    static IAccPropServerVtbl s_Vtbl = {
        Action_QueryInterface, Action_Count, Action_Count, Action_GetPropValue
    };
    static IAccPropServer s_Server = { &s_Vtbl };
    IAccPropServices *pServices = GetAnnotationService();
    MSAAPROPID propid = PROPID_ACC_DODEFAULTACTION;

    SetPropW(hwndList, c_szAction, (HANDLE)(UINT_PTR)uMsg);
    if (pServices != NULL)
        IAccPropServices_SetHwndPropServer(pServices, hwndList, (DWORD)OBJID_CLIENT, CHILDID_SELF, &propid, 1,
            &s_Server, ANNO_CONTAINER);
}

void A11y_NameChanged(HWND hwnd)
{
    NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, hwnd, OBJID_CLIENT, CHILDID_SELF);
}

void A11y_TellFocus(HWND hwnd)
{
    NotifyWinEvent(EVENT_OBJECT_FOCUS, hwnd, OBJID_CLIENT, CHILDID_SELF);
}

void A11y_AnnounceStatus(HWND hwndStatus)
{
    NotifyWinEvent(EVENT_OBJECT_LIVEREGIONCHANGED, hwndStatus, OBJID_CLIENT, CHILDID_SELF);
}

void A11y_ClearName(HWND hwnd)
{
    IAccPropServices *pServices = GetAnnotationService();
    MSAAPROPID apropid[2];

    /* A group has a description as well. */
    apropid[0] = PROPID_ACC_NAME;
    apropid[1] = PROPID_ACC_DESCRIPTION;
    if (pServices != NULL)
    {
        IAccPropServices_ClearHwndProps(pServices, hwnd, (DWORD)OBJID_CLIENT,
            CHILDID_SELF, apropid, ARRAYSIZE(apropid));
    }
}

void A11y_EnsureListSelection(HWND hwndList)
{
    if (ListView_GetItemCount(hwndList) > 0 &&
        ListView_GetNextItem(hwndList, -1, LVNI_SELECTED) < 0)
    {
        int iItem = ListView_GetNextItem(hwndList, -1, LVNI_FOCUSED);

        A11y_SelectListItem(hwndList, iItem < 0 ? 0 : iItem);
    }
}

void A11y_TellListItem(HWND hwndList)
{
    int iItem = ListView_GetNextItem(hwndList, -1, LVNI_FOCUSED);

    if (GetFocus() == hwndList && iItem >= 0)
        NotifyWinEvent(EVENT_OBJECT_FOCUS, hwndList, OBJID_CLIENT, iItem + 1);
}

void A11y_SelectListItem(HWND hwndList, int iItem)
{
    int cItems = ListView_GetItemCount(hwndList);

    if (cItems == 0)
        return;

    if (iItem < 0)
        iItem = 0;
    if (iItem >= cItems)
        iItem = cItems - 1;

    ListView_SetItemState(hwndList, iItem,
        LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_EnsureVisible(hwndList, iItem, FALSE);
}

void A11y_StepWhereGridEnds(HWND hwndList, UINT vkKey)
{
    int iItem = ListView_GetNextItem(hwndList, -1, LVNI_FOCUSED);
    int cItems = ListView_GetItemCount(hwndList);

    if (iItem < 0)
        return;

    /*
     * The list has not acted on the key yet. Once we have stepped it
     * will look again from the new item, and find nothing there either.
     */
    if (vkKey == VK_DOWN && iItem + 1 < cItems &&
        ListView_GetNextItem(hwndList, iItem, LVNI_BELOW) < 0)
        A11y_SelectListItem(hwndList, iItem + 1);
    else if (vkKey == VK_UP && iItem > 0 &&
        ListView_GetNextItem(hwndList, iItem, LVNI_ABOVE) < 0)
        A11y_SelectListItem(hwndList, iItem - 1);
}
