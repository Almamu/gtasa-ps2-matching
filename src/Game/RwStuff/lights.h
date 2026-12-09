// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include <rpworld.h>

#include "../Core/dma.h"

extern RpLight *pAmbient;
extern RpLight *pDirect;
// real name unknown: pExtraDirectionals' size, the extra directional lights AddAnExtraDirectionalLight fills
#define NUM_EXTRA_DIRECTIONALS 6  // real name unknown
// the extra directionals AddAnExtraDirectionalLight takes on the main map (an interior takes all of them). Real name
// unknown: Android has the literal
#define NUM_EXTRA_DIRECTIONALS_MAIN_MAP 4  // real name unknown
// SetAmbientColoursToIndicateRoadGroup's debug colours, a road group's number wrapping round them. Real name unknown
#define NUM_ROAD_GROUP_COLOURS 7  // real name unknown

extern RpLight *pExtraDirectionals[NUM_EXTRA_DIRECTIONALS];
extern RwRGBAReal AmbientLightColourForFrame;
extern RwRGBAReal AmbientLightColourForFrame_PedsCarsAndObjects;
extern RwRGBAReal DirectionalLightColourForFrame;

void SetLightsWithTimeOfDayColour(RpWorld *world);
void LightsEnable(RwBool enable);
RpWorld *LightsDestroy(RpWorld *world);
void WorldReplaceNormalLightsWithScorched(RpWorld *world, float Darkness);
void WorldReplaceScorchedLightsWithNormal(RpWorld *world);
void AddAnExtraDirectionalLight(RpWorld *world, float DirX, float DirY, float DirZ, float R, float G, float B);
void RemoveExtraDirectionalLights(RpWorld *world);
void SetAmbientAndDirectionalColours(float Mult);
void SetFlashyColours(float Mult);
void SetFlashyColours_Mild(float Mult);
void SetBrightMarkerColours(float Mult);
void ReSetAmbientAndDirectionalColours();
void DeActivateDirectional();
void ActivateDirectional();
void SetAmbientColoursToIndicateRoadGroup(Int32 Number);
void SetFullAmbient();
void SetAmbientColours();
void SetAmbientColours(RwRGBAReal *pRgba);
void SetDirectionalColours(RwRGBAReal *pRgba);
void SetLightColoursForPedsCarsAndObjects(float Mult);
void SetLightsForInfraredVisionHeatObjects();
void StoreAndSetLightsForInfraredVisionHeatObjects();
void RestoreLightsForInfraredVisionHeatObjects();
void SetLightsForInfraredVisionDefaultObjects();
// PS2 only, real name unknown (0x3AAE90): sets a flag (0x667CE0) of the PS2's own pipeline code (0x3A9A90 clears it,
// 0x3A9AD0 skips its matrix upload while it's set). Called before the lights change: every SetupLighting and
// RemoveLighting (0x270310-0x270AA0), CRenderer::RenderFadingInEntities (0x26FB30), RenderFadingInUnderwaterEntities
// (0x26FBB0), CVisibilityPlugins::RenderReallyDrawLastObjects (0x292910), C3dMarkers' rendering
void FlagPipelineLightsChanged();
void SetLightsForNightVision();
