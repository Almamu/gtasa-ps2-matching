#include "Draw.h"
// the original's file works out Camera.h's constants at startup (8546d0, PC #383)
#include "../Core/Camera.h"
#include "../FrontEnd/Frontend.h"

// The number left bare in this file (PC #4452) is ms_fFOV's 45.0f to start with, as Android has it. Named since: the
// wide screen aspect ratios (Draw.h)

int32 CDraw::Drawn;
int32 CDraw::NotDrawn;
UInt8 CDraw::FadeValue;
UInt8 CDraw::FadeBlue;
UInt8 CDraw::FadeGreen;
UInt8 CDraw::FadeRed;
float CDraw::ms_fAspectRatio;
float CDraw::ms_fNearClipZ;
float CDraw::ms_fFarClipZ;
float CDraw::ms_fLODDistance;
float CDraw::ms_fFOV = 45.0f;
// Android's Draw.cpp:19-22. Nothing on PC reads them, but the original's .bss has their 8 bytes at c3ef90-c3ef97,
// ahead of ms_fLODDistance (the precompiled header lays out the last defined first), which LINK 7.0 needs (PC #3736)
extern "C" int32 gnNumSimple;
extern "C" int32 gnNumMLO;
int32 gnNumSimple;
int32 gnNumMLO;

void CDraw::SetFOV(float fFOV)
{
    ms_fFOV = fFOV;
}

float CDraw::CalculateAspectRatio()
{
    // the PS2 clears it first and doesn't test m_WideScreenOn under the widescreen setting (0x1130DC)
    ms_fAspectRatio = 0.0f;
    if (FrontEndMenuManager.m_PrefsUseWideScreen)
    {
        ms_fAspectRatio = WIDESCREEN_ASPECTRATIO;
    }
    else
    {
        if (TheCamera.m_WideScreenOn)
            ms_fAspectRatio = WIDESCREEN_BORDERS_ASPECTRATIO;
        else
            ms_fAspectRatio = DEFAULT_ASPECTRATIO;
    }

    return ms_fAspectRatio;
}
