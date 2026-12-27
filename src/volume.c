/*
 * VOLUME.C
 *   How loud the computer is.
 *
 * Copyright (c) 2026 Tamas Geczy
 * MIT License, see LICENSE.txt in the root folder
 */

#include "pmshell.h"
#include "volume.h"
#include "util.h"

#include <mmsystem.h>

#define PERCENT     100

/* ---- Windows Vista and later ---- */

/*
 * The interfaces are newer than the Windows our headers are set to, so
 * they are written out here, with only the functions that are called.
 */
typedef struct ENUMERATOR ENUMERATOR;
typedef struct DEVICE DEVICE;
typedef struct ENDPOINT ENDPOINT;
typedef HRESULT (STDMETHODCALLTYPE *PFNOTHER)(void *pThis);

typedef struct ENUMERATORVTBL {
    PFNOTHER QueryInterface, AddRef;
    ULONG   (STDMETHODCALLTYPE *Release)(ENUMERATOR *pThis);
    PFNOTHER EnumAudioEndpoints;
    HRESULT (STDMETHODCALLTYPE *GetDefaultAudioEndpoint)(ENUMERATOR *pThis, int nFlow, int nRole, DEVICE **ppDevice);
} ENUMERATORVTBL;

typedef struct DEVICEVTBL {
    PFNOTHER QueryInterface, AddRef;
    ULONG   (STDMETHODCALLTYPE *Release)(DEVICE *pThis);
    HRESULT (STDMETHODCALLTYPE *Activate)(DEVICE *pThis, REFIID riid, DWORD dwContext, void *pvParams, void **ppv);
} DEVICEVTBL;

typedef struct ENDPOINTVTBL {
    PFNOTHER QueryInterface, AddRef;
    ULONG   (STDMETHODCALLTYPE *Release)(ENDPOINT *pThis);
    PFNOTHER RegisterControlChangeNotify, UnregisterControlChangeNotify, GetChannelCount;
    PFNOTHER SetMasterVolumeLevel;
    HRESULT (STDMETHODCALLTYPE *SetMasterVolumeLevelScalar)(ENDPOINT *pThis, float fLevel, const GUID *pguidEvent);
    PFNOTHER GetMasterVolumeLevel;
    HRESULT (STDMETHODCALLTYPE *GetMasterVolumeLevelScalar)(ENDPOINT *pThis, float *pfLevel);
    PFNOTHER SetChannelVolumeLevel, SetChannelVolumeLevelScalar, GetChannelVolumeLevel, GetChannelVolumeLevelScalar;
    HRESULT (STDMETHODCALLTYPE *SetMute)(ENDPOINT *pThis, BOOL fMute, const GUID *pguidEvent);
    HRESULT (STDMETHODCALLTYPE *GetMute)(ENDPOINT *pThis, BOOL *pfMute);
    PFNOTHER GetVolumeStepInfo;
    HRESULT (STDMETHODCALLTYPE *VolumeStepUp)(ENDPOINT *pThis, const GUID *pguidEvent);
    HRESULT (STDMETHODCALLTYPE *VolumeStepDown)(ENDPOINT *pThis, const GUID *pguidEvent);
} ENDPOINTVTBL;

struct ENUMERATOR { const ENUMERATORVTBL *lpVtbl; };
struct DEVICE     { const DEVICEVTBL *lpVtbl; };
struct ENDPOINT   { const ENDPOINTVTBL *lpVtbl; };

enum { FLOW_RENDER = 0, ROLE_MULTIMEDIA = 1 };

static const CLSID c_clsidEnumerator =
    { 0xBCDE0395, 0xE52F, 0x467C, { 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E } };
static const IID c_iidEnumerator =
    { 0xA95664D2, 0x9614, 0x4F35, { 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6 } };
static const IID c_iidEndpoint =
    { 0x5CDF2C82, 0x841E, 0x4546, { 0x97, 0x22, 0x0C, 0xF7, 0x40, 0x78, 0x22, 0x9A } };

/* Asked for each time: the user may have put on headphones since. */
static ENDPOINT *GetEndpoint(void)
{
    ENUMERATOR *pEnumerator = NULL;
    DEVICE *pDevice = NULL;
    void *pvEndpoint = NULL;

    if (FAILED(CoCreateInstance(&c_clsidEnumerator, NULL, CLSCTX_INPROC_SERVER, &c_iidEnumerator, (void **)&pEnumerator)))
        return NULL;

    if (SUCCEEDED(pEnumerator->lpVtbl->GetDefaultAudioEndpoint(pEnumerator, FLOW_RENDER, ROLE_MULTIMEDIA, &pDevice)))
    {
        if (FAILED(pDevice->lpVtbl->Activate(pDevice, &c_iidEndpoint, CLSCTX_INPROC_SERVER, NULL, &pvEndpoint)))
            pvEndpoint = NULL;
        pDevice->lpVtbl->Release(pDevice);
    }

    pEnumerator->lpVtbl->Release(pEnumerator);
    return pvEndpoint;
}

/*
 * Windows knows how large a step is. As with Explorer on Windows 7, up and
 * down also turn the sound on again. Headphones that set their loudness
 * themselves stay where they are.
 */
static BOOL PressNew(int nKey, VOLUME *pv)
{
    ENDPOINT *pEndpoint = GetEndpoint();
    float fLevel = 0;
    BOOL fMuted = FALSE;
    BOOL fDone;

    if (pEndpoint == NULL)
        return FALSE;

    fDone = SUCCEEDED(pEndpoint->lpVtbl->GetMute(pEndpoint, &fMuted));
    if (nKey == VOLUME_UP)
        pEndpoint->lpVtbl->VolumeStepUp(pEndpoint, NULL);
    else if (nKey == VOLUME_DOWN)
        pEndpoint->lpVtbl->VolumeStepDown(pEndpoint, NULL);
    if (nKey != VOLUME_ASK)
        pEndpoint->lpVtbl->SetMute(pEndpoint, nKey == VOLUME_MUTE && !fMuted, NULL);

    /* What it is now, whatever was asked for. */
    fDone = fDone && SUCCEEDED(pEndpoint->lpVtbl->GetMasterVolumeLevelScalar(pEndpoint, &fLevel)) &&
        SUCCEEDED(pEndpoint->lpVtbl->GetMute(pEndpoint, &pv->fMuted));
    pv->uPercent = min((UINT)(int)(fLevel * PERCENT + 0.5f), PERCENT);
    pEndpoint->lpVtbl->Release(pEndpoint);
    return fDone;
}

/* ---- Windows XP ---- */

#define CHANNELS_MAX    8
#define LEVELS          65535
#define STEP_OLD        4       /* that of Explorer there, as measured */

typedef MMRESULT (WINAPI *MIXERGETLINEPROC)(HMIXEROBJ hmx, MIXERLINEW *pml, DWORD fdw);
typedef MMRESULT (WINAPI *MIXERGETCONTROLSPROC)(HMIXEROBJ hmx, MIXERLINECONTROLSW *pmlc, DWORD fdw);
typedef MMRESULT (WINAPI *MIXERDETAILSPROC)(HMIXEROBJ hmx, MIXERCONTROLDETAILS *pmcd, DWORD fdw);

static MIXERGETLINEPROC     s_pfnGetLine;
static MIXERGETCONTROLSPROC s_pfnGetControls;
static MIXERDETAILSPROC     s_pfnGetDetails;
static MIXERDETAILSPROC     s_pfnSetDetails;

static BOOL LoadMixer(void)
{
    HMODULE hmod = LoadLibraryW(L"winmm.dll");

    if (hmod == NULL)
        return FALSE;

    s_pfnGetLine = (MIXERGETLINEPROC)(void *)GetProcAddress(hmod, "mixerGetLineInfoW");
    s_pfnGetControls = (MIXERGETCONTROLSPROC)(void *)GetProcAddress(hmod, "mixerGetLineControlsW");
    s_pfnGetDetails = (MIXERDETAILSPROC)(void *)GetProcAddress(hmod, "mixerGetControlDetailsW");
    s_pfnSetDetails = (MIXERDETAILSPROC)(void *)GetProcAddress(hmod, "mixerSetControlDetails");
    return s_pfnGetLine != NULL && s_pfnGetControls != NULL && s_pfnGetDetails != NULL && s_pfnSetDetails != NULL;
}

/* The volume or the mute switch of the speakers; adwValues has one value for each channel. */
static BOOL Exchange(DWORD dwType, DWORD *adwValues, UINT *pcChannels, BOOL fSet)
{
    MIXERLINEW line;
    MIXERLINECONTROLSW controls;
    MIXERCONTROLW control;
    MIXERCONTROLDETAILS details;

    if (!LoadMixer())
        return FALSE;

    ZeroMemory(&line, sizeof(line));
    line.cbStruct = sizeof(line);
    line.dwComponentType = MIXERLINE_COMPONENTTYPE_DST_SPEAKERS;
    if (s_pfnGetLine(NULL, &line, MIXER_GETLINEINFOF_COMPONENTTYPE) != MMSYSERR_NOERROR)
        return FALSE;

    ZeroMemory(&control, sizeof(control));
    control.cbStruct = sizeof(control);
    ZeroMemory(&controls, sizeof(controls));
    controls.cbStruct = sizeof(controls);
    controls.dwLineID = line.dwLineID;
    controls.dwControlType = dwType;
    controls.cControls = 1;
    controls.cbmxctrl = sizeof(control);
    controls.pamxctrl = &control;
    if (s_pfnGetControls(NULL, &controls, MIXER_GETLINECONTROLSF_ONEBYTYPE) != MMSYSERR_NOERROR)
        return FALSE;

    /* One value for all of them may be all there is. */
    *pcChannels = (control.fdwControl & MIXERCONTROL_CONTROLF_UNIFORM) ? 1 : line.cChannels;
    if (*pcChannels == 0 || *pcChannels > CHANNELS_MAX)
        return FALSE;

    ZeroMemory(&details, sizeof(details));
    details.cbStruct = sizeof(details);
    details.dwControlID = control.dwControlID;
    details.cChannels = *pcChannels;
    details.cbDetails = sizeof(DWORD);
    details.paDetails = adwValues;
    return (fSet ? s_pfnSetDetails : s_pfnGetDetails)(NULL, &details, 0) == MMSYSERR_NOERROR;
}

static DWORD GetLoudest(const DWORD *adwValues, UINT cChannels)
{
    DWORD dwMost = 0;
    UINT i;

    for (i = 0; i < cChannels; i++)
        dwMost = max(dwMost, adwValues[i]);

    return dwMost;
}

static BOOL GetOld(VOLUME *pv)
{
    DWORD adwValues[CHANNELS_MAX];
    UINT cChannels;

    if (!Exchange(MIXERCONTROL_CONTROLTYPE_VOLUME, adwValues, &cChannels, FALSE))
        return FALSE;
    pv->uPercent = (GetLoudest(adwValues, cChannels) * PERCENT + LEVELS / 2) / LEVELS;

    /* Not every device has the switch. */
    pv->fMuted = Exchange(MIXERCONTROL_CONTROLTYPE_MUTE, adwValues, &cChannels, FALSE) && adwValues[0] != 0;
    return TRUE;
}

/* The one side may be louder than the other, and stays so. */
static BOOL SetOld(const VOLUME *pv)
{
    DWORD adwValues[CHANNELS_MAX];
    DWORD dwNew = pv->uPercent * LEVELS / PERCENT;
    DWORD dwMost;
    UINT cChannels;
    UINT i;

    if (!Exchange(MIXERCONTROL_CONTROLTYPE_VOLUME, adwValues, &cChannels, FALSE))
        return FALSE;

    dwMost = GetLoudest(adwValues, cChannels);
    for (i = 0; i < cChannels; i++)
        adwValues[i] = dwMost > 0 ? (DWORD)MulDiv((int)adwValues[i], (int)dwNew, (int)dwMost) : dwNew;
    if (!Exchange(MIXERCONTROL_CONTROLTYPE_VOLUME, adwValues, &cChannels, TRUE))
        return FALSE;

    for (i = 0; i < CHANNELS_MAX; i++)
        adwValues[i] = pv->fMuted ? 1 : 0;
    Exchange(MIXERCONTROL_CONTROLTYPE_MUTE, adwValues, &cChannels, TRUE);
    return TRUE;
}

/* Always to a multiple of the step. The mute switch stays as it is but for its own key. */
void Volume_StepOld(VOLUME *pv, int nKey)
{
    switch (nKey)
    {
    case VOLUME_UP:
        pv->uPercent = min((pv->uPercent / STEP_OLD + 1) * STEP_OLD, PERCENT);
        break;

    case VOLUME_DOWN:
        pv->uPercent = pv->uPercent > 0 ? (pv->uPercent - 1) / STEP_OLD * STEP_OLD : 0;
        break;

    case VOLUME_MUTE:
        pv->fMuted = !pv->fMuted;
        break;
    }
}

static BOOL PressOld(int nKey, VOLUME *pv)
{
    if (!GetOld(pv) || nKey == VOLUME_ASK)
        return GetOld(pv);

    Volume_StepOld(pv, nKey);
    return SetOld(pv);
}

/* ---- Whichever it is ---- */

BOOL Volume_Press(int nKey, VOLUME *pv)
{
    return Windows_IsAtLeast(6, 0) ? PressNew(nKey, pv) : PressOld(nKey, pv);
}
