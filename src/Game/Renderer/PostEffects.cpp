#pragma auto_inline on
#include "PostEffects.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/PS2GSState.h"
#include "../RwStuff/lights.h"
#include "../RwStuff/setup.h"
#include "../skeleton/skeleton.h"
#include "../Core/Timer.h"
#include "../Peds/Ped.h"
#include "../Pipes/MBR/CustomBuildingDNPipeline.h"
#include "../Vehicles/WaterLevel.h"
#include "weather.h"
#include "color.h"
#include "clouds.h"
#include "Sprite.h"
#include "../Core/TimeCycle.h"
// specialfx.h isn't in the unit's precompiled header (precompiled_vtimer.h): its line is where the original's run has
// CSpecialFX::TriggerCameraFlash's copy (700c60), after CTimeCycle::GetHighLightMinIntensity
#include "specialfx.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Core/player.h"
#include "../Core/Camera.h"
#include "../Effects/fx.h"
#include "../Maths/Maths.h"
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <stdio.h>
#include <sys/types.h>
#include <eestruct.h>
#include <libgraph.h>
#include "../Core/General.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (854750-8547f0, PC #383)
#include "../Vehicles/handlingMgr.h"
#include "zonecull.h"
#include "../Animation/CutsceneMgr.h"
#include "../Core/Debug.h"
#include "../Core/FileMgr.h"
#include "../Core/Game.h"
#include "../Effects/fxManager.h"
#include "../FrontEnd/Frontend.h"
#include "../jpeg/jpeg.h"
#include "../Peds/PlayerPed.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Vehicles/Automobile.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Weapons/Weapon.h"
#include "../Core/CodeOverlay.h"
#include "../Core/Pad.h"
#include "../RwStuff/MemoryMgr.h"
#include "../SaveLoad/MemoryCard.h"

#include "../Core/Globals.h"
// newlib's sys/types.h (through <stdlib.h>) defines quad as quad_t, which would rename ms_imf.quad
#undef quad

// The globals with values, Android's (PostEffects.cpp:75-183) in the original's .data order (8d5088-8d5208). The others
// are .bss, defined further down. Their initial values are tuning, named by the members they set
bool CPostEffects::m_bSeamRemover = true;
Int32 CPostEffects::m_SeamRemoverMode = 1;
Int32 CPostEffects::m_SeamRemoverShiftBottomRight = 1;
// Inferred names. The exterior test reads the enable flag at 0x005138BC.
// The pass selects the green mask at 0x00513A7C and reads the offset and padding at 0x00513AC0.
bool8 gWorldFilterEnabled = true;
int32 gWorldFilterPadding = 1;
int32 CPostEffects::m_grainStrength = 64;
int32 CPostEffects::m_hilightStrength = 128;
int32 CPostEffects::m_hilightScale = 3;
int32 CPostEffects::m_hilightOffset = 2;
float CPostEffects::m_VisionFXDayNightBalance = 1.0f;
int32 CPostEffects::m_NightVisionGrainStrength = 16;
RwRGBA CPostEffects::m_NightVisionMainCol = {0, 130, 0, 255};
float CPostEffects::m_fNightVisionSwitchOnFXTime = 50.0f;
int32 CPostEffects::m_InfraredVisionGrainStrength = 24;
float CPostEffects::m_fInfraredVisionFilterRadius = 0.003f;
RwRGBAReal CPostEffects::m_fInfraredVisionHeatObjectCol = {1.0f, 0.0f, 0.0f, 1.0f};
RwRGBA CPostEffects::m_InfraredVisionCol = {110, 40, 60, 255};
RwRGBA CPostEffects::m_InfraredVisionMainCol = {100, 0, 200, 255};
int CPostEffects::m_HeatHazeFXHourOfDayStart = 10;
int CPostEffects::m_HeatHazeFXHourOfDayEnd = 19;
float CPostEffects::m_fHeatHazeFXFadeSpeed = 0.05f;
float CPostEffects::m_fHeatHazeFXInsideBuildingFadeSpeed = 0.5f;
Int32 CPostEffects::m_HeatHazeFXTypeLast = -1;
Int32 CPostEffects::m_HeatHazeFXIntensity = 150;
Int32 CPostEffects::m_HeatHazeFXSpeedMin = 6;
Int32 CPostEffects::m_HeatHazeFXSpeedMax = 10;
Int32 CPostEffects::m_HeatHazeFXScanSizeX = SCALE_HUD_X(24.0f);
Int32 CPostEffects::m_HeatHazeFXScanSizeY = SCALE_HUD_Y(24.0f);
Int32 CPostEffects::m_HeatHazeFXRenderSizeX = SCALE_HUD_X(24.0f);
Int32 CPostEffects::m_HeatHazeFXRenderSizeY = SCALE_HUD_Y(24.0f);
Int32 CPostEffects::m_DarknessFilterAlphaDefault = 170;
Int32 CPostEffects::m_DarknessFilterRadiosityIntensityLimit = 45;
// an RwRGBA, as the other colours: the original sets it up with no initialiser of its own
RwRGBA CPostEffects::m_CCTVcol = {0, 0, 0, 64};
bool CPostEffects::m_bSpeedFX = true;
Int32 CPostEffects::m_SpeedFXAlpha = 48;
bool CPostEffects::m_bSpeedFXUserFlag = true;
bool CPostEffects::m_bSpeedFXUserFlagCurrentFrame = true;
bool CPostEffects::m_bRadiosityLinearFilter = true;
bool CPostEffects::m_bRadiosityStripCopyMode = true;
Int32 CPostEffects::m_RadiosityPixelsX = DEFAULT_SCREEN_WIDTH;
Int32 CPostEffects::m_RadiosityPixelsY = DEFAULT_SCREEN_HEIGHT;
Int32 CPostEffects::m_RadiosityFilterPasses = 2;
Int32 CPostEffects::m_RadiosityRenderPasses = 1;
Int32 CPostEffects::m_RadiosityIntensityLimit = 220;
Int32 CPostEffects::m_RadiosityIntensity = 35;
Int32 CPostEffects::m_RadiosityFilterUCorrection = 2;
Int32 CPostEffects::m_RadiosityFilterVCorrection = 2;
RwUInt32 gPostEffectFogShade = 128;
RwInt32 gPostEffectFarClip = 75;
int32 CPostEffects::m_smokeyStrength = 128;
int32 CPostEffects::m_smokeyDistance = 75;
int32 CPostEffects::m_waterStrength = 64;
float CPostEffects::m_xoffset = 6.0f;
float CPostEffects::m_yoffset = 24.0f;
float CPostEffects::m_waterSpeed = 0.0015f;
float CPostEffects::m_waterFreq = 0.04f;
RwRGBA CPostEffects::m_waterCol = {64, 64, 64, 64};
bool CPostEffects::m_bWaterDepthDarkness = true;
float CPostEffects::m_fWaterFullDarknessDepth = 90.0f;
float CPostEffects::m_fWaterFXStartUnderWaterness = 0.535f;
int32 CPostEffects::m_colourLeftUOffset = 8;
int32 CPostEffects::m_colourRightUOffset = 8;
int32 CPostEffects::m_colourTopVOffset = 8;
int32 CPostEffects::m_colourBottomVOffset = 8;
float CPostEffects::m_colour1Multiplier = 1.0f;
float CPostEffects::m_colour2Multiplier = 1.0f;
float CPostEffects::SCREEN_EXTRA_MULT_CHANGE_RATE = 0.0005f;
float CPostEffects::SCREEN_EXTRA_MULT_BASE_CAP = 0.35f;
float CPostEffects::SCREEN_EXTRA_MULT_BASE_MULT = 1.0f;

// The file's .bss, from c3f860: the plain globals defined last to first (ms_imf to fDayNightBalanceParamOld),
// then the ones with an initialiser in the order they're defined (m_bSeamRemoverSeamSearchMode to gfFogRadius), the way
// cl lays out globals with an initialiser after the others (docs/decompiling.md, "The order of a file's .bss"), then
// the header constants and the globals set at startup. The members are Android's, in Android's order, with PC's
// ms_imf, m_pGrainRaster and pRasterFrontBuffer. Android has no initialisers on them; the `= 0`s stand for what the PC
// binary shows and neither binary can spell out. Nothing on PC reads m_defScreenXPosn, m_defScreenYPosn, the seam
// remover's three or m_pDmaPkt.
CPostEffects::imf CPostEffects::ms_imf;
bool CPostEffects::m_bSeamRemoverSeamSearchMode = false;
bool CPostEffects::m_bSeamRemoverDebugMode = false;
Int32 CPostEffects::m_SeamRemoverShiftTopLeft = 0;
// Inferred name. A full-screen tint is drawn when this flag is set (0x005132F0).
bool8 gPreWorldFilterTint;
bool8 gPostWorldFilterGreenMask;
int32 gPostWorldFilterScreenOffset;
RwRaster *CPostEffects::m_pGrainRaster = NULL;
bool CPostEffects::m_bGrainEnable = false;
bool CPostEffects::m_bHilightEnable = false;
bool CPostEffects::m_hilightMblur = false;
bool CPostEffects::m_bInCutscene = false;
bool CPostEffects::m_bNightVision = false;
// The PS2 startup routine (0x0065ACA0) copies this default, and m_DarknessFilterAlpha's below.
float CPostEffects::m_fNightVisionSwitchOnFXCount = m_fNightVisionSwitchOnFXTime;
bool CPostEffects::m_bInfraredVision = false;
bool CPostEffects::m_bHeatHazeFX = false;
bool CPostEffects::m_bHeatHazeMaskModeTest = false;
Int32 CPostEffects::m_HeatHazeFXType = 0;
Int32 CPostEffects::m_HeatHazeFXRandomShift = 0;
bool CPostEffects::m_bDarknessFilter = false;
// (set up by the startup routine as m_fNightVisionSwitchOnFXCount is)
Int32 CPostEffects::m_DarknessFilterAlpha = m_DarknessFilterAlphaDefault;
bool CPostEffects::m_bCCTV = false;
bool CPostEffects::m_bFog = false;
bool CPostEffects::m_bSpeedFXTestMode = false;
float CPostEffects::m_fSpeedFXManualSpeedCurrentFrame = 0.0f;
bool CPostEffects::m_bRadiosity = false;
bool CPostEffects::m_bRadiosityDebug = false;
bool CPostEffects::m_bRadiosityBypassTimeCycleIntensityLimit = false;
bool CPostEffects::m_bDisableAllPostEffect = false;
bool CPostEffects::m_bSavePhotoFromScript = false;
bool CPostEffects::m_bRainEnable = false;
// the PS2's fog override switch, shade and far clip, which Main.cpp sets (0x66C860, 0x66867C and 0x668680, among this
// file's data). RenderFogOverride and RestorePostEffectRenderState are defined below
bool gUsePostEffectFogOverride;
bool CPostEffects::m_smokeyEnable = false;
bool CPostEffects::m_waterEnable = false;
RwUInt128 *CPostEffects::m_pDmaPkt = NULL;
int32 CPostEffects::m_defScreenXPosn;
int32 CPostEffects::m_defScreenYPosn;
RwRaster *CPostEffects::pRasterFrontBuffer = NULL;
// the gallery's sprite packet, which BuildGalleryDisplayPacket builds (21 qwords) and m_pDmaPkt points to. Names
// invented
struct GallerySpritePacket
{
    RwUInt128 dmaTag;
    RwUInt128 gifTag;
    RwUInt128 frame;
    RwUInt128 xyOffset;
    RwUInt128 scissor;
    RwUInt128 test;
    RwUInt128 zWriteDisable;
    RwUInt128 ditherEnable;
    RwUInt128 clamp;
    RwUInt128 tex0;
    RwUInt128 tex1;
    RwUInt128 prim;
    RwUInt128 rgbaq;
    RwUInt128 uv0;
    RwUInt128 xyz0;
    RwUInt128 uv1;
    RwUInt128 xyz1;
    RwUInt128 restoreXYOffset;
    RwUInt128 restoreFrame;
    RwUInt128 zWriteEnable;
    RwUInt128 ditherDisable;
};
extern "C" GallerySpritePacket gGallerySpritePacket;
// a DMA packet, 64-byte aligned as the original's .bss has it (0x0086A240)
GallerySpritePacket gGallerySpritePacket __attribute__((aligned(64)));

// the filters' screen quad: two triangles. Real names unknown: Android has the literals
#define PE_QUAD_NUM_VERTICES 4  // real name unknown
#define PE_QUAD_NUM_INDICES 6  // real name unknown
static RwIm2DVertex pe_vertex[PE_QUAD_NUM_VERTICES];
static RwImVertexIndex pe_index[PE_QUAD_NUM_INDICES] = {0, 1, 2, 0, 2, 3};
// real name unknown: pe_index's six indices once more, right after it (8d5180, inside the asm's unk_8d5174), which
// nothing reads; only an external definition keeps an unread global in the object
RwImVertexIndex pe_indexCopy[PE_QUAD_NUM_INDICES] = {0, 1, 2, 0, 2, 3};

bool CPostEffects::m_bColorEnable = true;

struct fxSpeedSettings
{
    float fSpeedThreshHold;
    int nLoops;
    int nShift;
    int nShake;
};

#define NUM_FX_SPEED_VARS 7  // real name unknown: FX_SPEED_VARS' speed bands
fxSpeedSettings FX_SPEED_VARS[NUM_FX_SPEED_VARS] = {
    {0.6f, 1, 4, 0},  {0.7f, 2, 4, 0},  {0.8f, 3, 4, 0}, {0.9f, 3, 4, 0},
    {0.93f, 4, 4, 1}, {0.96f, 4, 4, 2}, {1.0f, 5, 4, 3},
};

bool TEST_SPEEDFX_OLD_VALUES = true;

static Int32 hpX[NUM_HEAT_HAZE_PARTICLES];
static Int32 hpY[NUM_HEAT_HAZE_PARTICLES];
static Int32 hpS[NUM_HEAT_HAZE_PARTICLES];


// Maths.h's DEGTORAD: libGTASA's row 5839:28 puts the multiply and the divide in one column (and 5854:28 the divide of
// Fog's negated angle) (was written out, `(...) * 3.1415927f / 180.0f`)

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's PostEffects.cpp has 64 of their 64 values as literals too, and no name
// is known for them, so they stay numbers (PC #4452).
// Its ints are Android's literals too: the members' starting strengths, alphas, hours and offsets (named where they're
// defined), colour channels with full alpha and the colour lifts clamped to 255 (night and infrared vision's 64 grey,
// the water's 184, the night vision's 8 a pass), the heat haze types' settings, the grain's reseed every 100 pixels,
// the infrared's 4 passes, a 16-bit camera raster having no stencil, and the temp buffers' 6 indices and 4 vertices a
// quad

// inlined into SetupBackBufferVertex, its one caller; its own copy (700c90) sits among the file's inline copies, so the
// original probably defined it in the class
RwRaster *CPostEffects::RasterCreatePostEffects(RwRect rect)
{
    return RwRasterCreate(rect.w, rect.h, RwRasterGetDepth(RwCameraGetRaster(Scene.camera)), rwRASTERTYPECAMERATEXTURE);
}

// PC's front buffer is the camera raster's size rounded up to the next power of two, where Android's is 64x64. The
// quotients divide by rect.w and rect.h, not by w and h: cl converts each once and divides by its stack copy, as the
// original does, where dividing by the float locals makes it take one reciprocal of each and multiply
void CPostEffects::SetupBackBufferVertex()
{
    RwRect rect;
    RwInt32 logWidth, logHeight;

    rect.w = RwRasterGetWidth(RwCameraGetRaster(Scene.camera));
    rect.h = RwRasterGetHeight(RwCameraGetRaster(Scene.camera));
    logWidth = (RwUInt32)(log((float)rect.w) / log(2.0f));
    rect.w = (RwUInt32)pow(2.0f, (float)(logWidth + 1));
    logHeight = (RwUInt32)(log((float)rect.h) / log(2.0f));
    rect.h = (RwUInt32)pow(2.0f, (float)(logHeight + 1));

    if (pRasterFrontBuffer &&
        (rect.w != RwRasterGetWidth(pRasterFrontBuffer) || rect.h != RwRasterGetHeight(pRasterFrontBuffer)))
    {
        RwRasterDestroy(pRasterFrontBuffer);
        pRasterFrontBuffer = NULL;
    }

    if (!pRasterFrontBuffer)
    {
        rect.x = 0;
        rect.y = 0;
        pRasterFrontBuffer = RasterCreatePostEffects(rect);
        if (!pRasterFrontBuffer)
        {
            printf("Error subrastering\n");
            RwRasterDestroy(pRasterFrontBuffer);
            pRasterFrontBuffer = NULL;
        }
    }

    RwReal w = rect.w;
    RwReal h = rect.h;
    RwReal u, v, U, V;
    V = (0.5f + h) / rect.h;
    v = 0.5f / rect.h;
    U = (w + 0.5f) / rect.w;
    u = 0.5f / rect.w;
    RwReal zero = 0.0f;

    RwIm2DVertexSetScreenX(&pe_vertex[0], zero);
    RwIm2DVertexSetScreenY(&pe_vertex[0], zero);
    RwIm2DVertexSetScreenZ(&pe_vertex[0], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&pe_vertex[0], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetU(&pe_vertex[0], u, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetV(&pe_vertex[0], v, 1.0f / RwCameraGetNearClipPlane(Scene.camera));

    RwIm2DVertexSetScreenX(&pe_vertex[1], zero);
    RwIm2DVertexSetScreenY(&pe_vertex[1], h);
    RwIm2DVertexSetScreenZ(&pe_vertex[1], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&pe_vertex[1], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetU(&pe_vertex[1], u, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetV(&pe_vertex[1], V, 1.0f / RwCameraGetNearClipPlane(Scene.camera));

    RwIm2DVertexSetScreenX(&pe_vertex[2], w);
    RwIm2DVertexSetScreenY(&pe_vertex[2], h);
    RwIm2DVertexSetScreenZ(&pe_vertex[2], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&pe_vertex[2], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetU(&pe_vertex[2], U, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetV(&pe_vertex[2], V, 1.0f / RwCameraGetNearClipPlane(Scene.camera));

    RwIm2DVertexSetScreenX(&pe_vertex[3], w);
    RwIm2DVertexSetScreenY(&pe_vertex[3], zero);
    RwIm2DVertexSetScreenZ(&pe_vertex[3], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&pe_vertex[3], 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetU(&pe_vertex[3], U, 1.0f / RwCameraGetNearClipPlane(Scene.camera));
    RwIm2DVertexSetV(&pe_vertex[3], v, 1.0f / RwCameraGetNearClipPlane(Scene.camera));

    if (pRasterFrontBuffer)
    {
        ImmediateModeFilterStuffInitialize();
        HeatHazeFXInit();
    }
}

void CPostEffects::Initialise()
{
    HeatHazeFXInit();
    ImmediateModeFilterStuffInitialize();
    m_pGrainRaster = RwRasterCreate(GRAIN_RASTER_SIZE, GRAIN_RASTER_SIZE, GRAIN_RASTER_DEPTH,
                                   rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
    if (m_pGrainRaster)
    {
        const RwInt64 pixelCount = static_cast<RwInt64>(GRAIN_RASTER_SIZE) * GRAIN_RASTER_SIZE;
        Int32 i;
        RwUInt8 *pPixels = RwRasterLock(m_pGrainRaster, 0, rwRASTERLOCKWRITE);
        for (i = 0; i < pixelCount; i++, pPixels += GRAIN_PIXEL_BYTES)
        {
            pPixels[0] = pPixels[1] = pPixels[2] = pPixels[3] = rand();
        }
        RwRasterUnlock(m_pGrainRaster);
    }
}

// The PS2's video mode and display buffers (511bc0-5127a0), between Initialise and Update
// RenderWare extends its raster mode with CRT dimensions and GS buffer settings. Type name invented.
struct Ps2VideoMode
{
    RwVideoMode raster;
    RwInt32 displayWidth;
    RwInt32 displayHeight;
    RwInt32 displayDepth;
    RwInt32 displayFlags;
    RwUInt32 displayModeData;  // (SkyDisplayMode names these two in skygraphics.cpp)
    RwUInt32 displayRasterFormat;
    RwUInt8 drawBuffers;
    RwUInt8 displayBuffers;
    RwUInt8 displayMode;
    RwUInt8 reserved;
};

// RenderWare's PS2 driver keeps its double buffer (an sceGsDBuffDc, 0x008299A0) and, after it, the display registers it
// puts to the GS on each flip; the game reaches into both. Type and member names invented.
struct GsDisplayBuffer
{
    tGS_DISPFB2 dispfb;
    tGS_DISPLAY2 display;
};

struct GsDisplayState
{
    GsDisplayBuffer field[2];      // each field's DISPFB and DISPLAY
    sceGsDispEnv savedDisp[2];     // copies of the double buffer's display environments
    GsDisplayBuffer savedField[2]; // and of field
    void *chain[4];                // the DMA chains each flip sends
};

// badma.c's SkyFlipData
struct GsFlipData
{
    sceGsDBuffDc buffers;
    GsDisplayState state;
};

extern "C" GsFlipData skyDBuffDc;

void BuildGalleryDisplayPacket(GallerySpritePacket *packet, RwInt32);
extern "C" void SyncDCache(void *start, void *end);

extern "C" Ps2VideoMode *RpSkyGetDisplayMode();

extern "C" void SelectDefaultVideoMode()
{
    Ps2VideoMode *mode = RpSkyGetDisplayMode();
    mode->raster.width = DEFAULT_SCREEN_WIDTH;
    mode->raster.height = DEFAULT_SCREEN_HEIGHT;
    mode->raster.depth = 32;
    mode->raster.flags = (RwVideoModeFlag)0;
    mode->raster.format = 0;
    mode->displayWidth = DEFAULT_SCREEN_WIDTH;
    mode->displayHeight = 512;
    mode->displayDepth = 16;
    mode->displayFlags = rwVIDEOMODEINTERLACE;
    mode->displayRasterFormat = 0;
    mode->drawBuffers = 1;
    mode->displayBuffers = 1;
    mode->displayMode = 0;
    mode->reserved = 0;
    RwEngineSetVideoMode(-1);
}

// Called by RsRwInitialize once the engine has started (0x0039B770): points the flip's four DMA chains at the gallery
// packet, keeps each field's DISPFB and DISPLAY, then sets each read circuit up (the second field's buffer a line
// down, half alpha, both circuits on), widens the display for the 640 and 832 wide modes and keeps copies of it all.
// The chains are set last to first, as basky.c's device start clears them (0x00511D08), and before the copies; each
// circuit's ALP is set with its other PMODE bits: the game reloads m_pDmaPkt before the copies' second loads and
// stores the ALP bytes after the first copies (0x00511CA8, 0x00511CD8). With the ALP stores and the chains between
// the two fields' copies 109 instructions differ; with only the ALP stores moved, 4 (2026-12-22). Name invented
extern "C" void InitialiseDisplayBuffers()
{
    BuildGalleryDisplayPacket(&gGallerySpritePacket, 21);

    CPostEffects::m_pDmaPkt = reinterpret_cast<RwUInt128 *>(&gGallerySpritePacket);
    skyDBuffDc.state.chain[3] = CPostEffects::m_pDmaPkt;
    skyDBuffDc.state.chain[2] = CPostEffects::m_pDmaPkt;
    skyDBuffDc.state.chain[1] = CPostEffects::m_pDmaPkt;
    skyDBuffDc.state.chain[0] = CPostEffects::m_pDmaPkt;
    skyDBuffDc.state.field[0].display = skyDBuffDc.buffers.disp[0].display;
    skyDBuffDc.state.field[0].dispfb = skyDBuffDc.buffers.disp[0].dispfb;
    skyDBuffDc.state.field[1].display = skyDBuffDc.buffers.disp[1].display;
    skyDBuffDc.state.field[1].dispfb = skyDBuffDc.buffers.disp[1].dispfb;

    skyDBuffDc.buffers.disp[0].dispfb.DBY = 1;
    skyDBuffDc.buffers.disp[0].display.DH = skyDBuffDc.buffers.disp[0].display.DH - 1;
    skyDBuffDc.buffers.disp[0].pmode.ALP = 0x80;
    skyDBuffDc.buffers.disp[0].pmode.EN1 = 1;
    skyDBuffDc.buffers.disp[0].pmode.EN2 = 1;
    skyDBuffDc.buffers.disp[1].dispfb.DBY = 1;
    skyDBuffDc.buffers.disp[1].display.DH = skyDBuffDc.buffers.disp[1].display.DH - 1;
    skyDBuffDc.buffers.disp[1].pmode.ALP = 0x80;
    skyDBuffDc.buffers.disp[1].pmode.EN1 = 1;
    skyDBuffDc.buffers.disp[1].pmode.EN2 = 1;

    Ps2VideoMode *mode = RpSkyGetDisplayMode();
    if (mode->displayWidth == 832)
    {
        RwInt32 width = mode->displayWidth * 3 - 1;
        RwInt32 x = 3196 - (width + 1);
        skyDBuffDc.buffers.disp[0].display.MAGH = 2;
        skyDBuffDc.buffers.disp[0].display.DW = width;
        skyDBuffDc.buffers.disp[0].display.DX = x;
        skyDBuffDc.buffers.disp[1].display.MAGH = 2;
        skyDBuffDc.buffers.disp[1].display.DW = width;
        skyDBuffDc.buffers.disp[1].display.DX = x;
        skyDBuffDc.state.field[0].display.MAGH = 2;
        skyDBuffDc.state.field[0].display.DW = width;
        skyDBuffDc.state.field[0].display.DX = x;
        skyDBuffDc.state.field[1].display.MAGH = 2;
        skyDBuffDc.state.field[1].display.DW = width;
        skyDBuffDc.state.field[1].display.DX = x;
    }
    if (mode->displayWidth == 640)
    {
        RwInt32 width = mode->displayWidth * 4 - 1;
        RwInt32 x = 3196 - (width + 1);
        skyDBuffDc.buffers.disp[0].display.MAGH = 3;
        skyDBuffDc.buffers.disp[0].display.DW = width;
        skyDBuffDc.buffers.disp[0].display.DX = x;
        skyDBuffDc.buffers.disp[1].display.MAGH = 3;
        skyDBuffDc.buffers.disp[1].display.DW = width;
        skyDBuffDc.buffers.disp[1].display.DX = x;
        skyDBuffDc.state.field[0].display.MAGH = 3;
        skyDBuffDc.state.field[0].display.DW = width;
        skyDBuffDc.state.field[0].display.DX = x;
        skyDBuffDc.state.field[1].display.MAGH = 3;
        skyDBuffDc.state.field[1].display.DW = width;
        skyDBuffDc.state.field[1].display.DX = x;
    }

    skyDBuffDc.state.savedDisp[0] = skyDBuffDc.buffers.disp[0];
    skyDBuffDc.state.savedDisp[1] = skyDBuffDc.buffers.disp[1];
    skyDBuffDc.state.savedField[0] = skyDBuffDc.state.field[0];
    skyDBuffDc.state.savedField[1] = skyDBuffDc.state.field[1];
    // flushed through the next 128-byte cache line, as BuildGalleryDisplayPacket does
    const RwUInt32 endAddress = reinterpret_cast<RwUInt32>(&skyDBuffDc.state + 1);
    SyncDCache(&skyDBuffDc, reinterpret_cast<void *>(endAddress + 127));

    CPostEffects::m_defScreenXPosn = skyDBuffDc.buffers.disp[0].display.DX;
    CPostEffects::m_defScreenYPosn = skyDBuffDc.buffers.disp[0].display.DY;
}

void SetDisplayOffset(RwInt32 x, RwInt32 y)
{
    const RwInt32 adjustedX = x + CPostEffects::m_defScreenXPosn;
    RwInt32 adjustedY;
    if (adjustedX < 0 || (adjustedY = y + CPostEffects::m_defScreenYPosn) < 0)
        return;

    skyDBuffDc.buffers.disp[1].display.DX = adjustedX;
    skyDBuffDc.buffers.disp[0].display.DX = adjustedX;
    skyDBuffDc.state.savedDisp[1].display.DX = adjustedX;
    skyDBuffDc.state.savedDisp[0].display.DX = adjustedX;
    skyDBuffDc.state.field[0].display.DX = adjustedX;
    skyDBuffDc.state.field[1].display.DX = adjustedX;
    skyDBuffDc.state.savedField[0].display.DX = adjustedX;
    skyDBuffDc.state.savedField[1].display.DX = adjustedX;

    skyDBuffDc.buffers.disp[1].display.DY = adjustedY;
    skyDBuffDc.buffers.disp[0].display.DY = adjustedY;
    skyDBuffDc.state.savedDisp[1].display.DY = adjustedY;
    skyDBuffDc.state.savedDisp[0].display.DY = adjustedY;
    skyDBuffDc.state.field[0].display.DY = adjustedY;
    skyDBuffDc.state.field[1].display.DY = adjustedY;
    skyDBuffDc.state.savedField[0].display.DY = adjustedY;
    skyDBuffDc.state.savedField[1].display.DY = adjustedY;
}

extern "C" RwRaster *RpSkyGetDisplayBufferRaster();
extern "C" RwInt32 GetRasterGsBufferInfo(RwRaster *pRaster, RwInt32 *pBufferWidth, RwInt32 *pPixelFormat);
extern "C" void SyncDCache(void *start, void *end);
extern "C" RwInt64 skyZbuf_1; // GS ZBUF_1 shadow.
extern long skyXyoffset_1;         // GS XYOFFSET_1 shadow.
#include <sky2.h>

static inline RwUInt128 PackGalleryRegister(RwUInt64 address, RwUInt64 value)
{
    RwUInt128 packed;
    // TODO(#964) Uses the shared MAKE128 quadword packing primitive.
    MAKE128(packed, address, value);
    return packed;
}

// Inferred name. The display setup at 0x00511C74 passes the fixed packet capacity, 21 quadwords.
void BuildGalleryDisplayPacket(GallerySpritePacket *packet, RwInt32)
{
    RwRaster *galleryRaster = GetGalleryRaster();
    RwRaster *displayRaster = RpSkyGetDisplayBufferRaster();
    RwInt32 galleryWidth, galleryFormat, displayWidth, displayFormat;
    const RwUInt32 galleryBasePointer = GetRasterGsBufferInfo(galleryRaster, &galleryWidth, &galleryFormat);
    const RwUInt32 displayBasePointer = GetRasterGsBufferInfo(displayRaster, &displayWidth, &displayFormat);

    const RwInt32 numRegisters = 19;
    const RwInt64 zWriteMask = RwInt64(1) << 32;
    const RwUInt32 dmaEnd = 7u << 28;
    packet->dmaTag = PackGalleryRegister(0, dmaEnd | (numRegisters + 1));
    packet->gifTag = PackGalleryRegister(SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(numRegisters, 1, 0, 0, SCE_GIF_PACKED, 1));
    packet->frame = PackGalleryRegister(SCE_GS_FRAME_1, SCE_GS_SET_FRAME(displayBasePointer, displayWidth >> 6, displayFormat, 0));
    packet->xyOffset = PackGalleryRegister(SCE_GS_XYOFFSET_1, SCE_GS_SET_XYOFFSET(0, 0));
    packet->scissor = PackGalleryRegister(SCE_GS_SCISSOR_1, SCE_GS_SET_SCISSOR(0, 0x7FFF, 0, 0x7FFF));
    packet->test = PackGalleryRegister(SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    packet->zWriteDisable = PackGalleryRegister(SCE_GS_ZBUF_1, skyZbuf_1 | zWriteMask);
    packet->ditherEnable = PackGalleryRegister(SCE_GS_DTHE, SCE_GS_SET_DTHE(1));
    packet->clamp = PackGalleryRegister(SCE_GS_CLAMP_1, SCE_GS_SET_CLAMP(2, 2, 0, 639, 0, 447));
    packet->tex0 = PackGalleryRegister(
        SCE_GS_TEX0_1, SCE_GS_SET_TEX0(galleryBasePointer, galleryWidth >> 6, galleryFormat, 10, 10, 0, 1, 0, 0, 0, 0, 0));
    packet->tex1 = PackGalleryRegister(SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0));
    packet->prim = PackGalleryRegister(SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));
    packet->rgbaq = PackGalleryRegister(SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(128, 128, 128, 128, 0));
    packet->uv0 = PackGalleryRegister(SCE_GS_UV, SCE_GS_SET_UV(0, 0));
    packet->xyz0 = PackGalleryRegister(SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
    packet->uv1 = PackGalleryRegister(SCE_GS_UV, SCE_GS_SET_UV(640 * 16, 447 * 16));
    packet->xyz1 = PackGalleryRegister(SCE_GS_XYZ2, SCE_GS_SET_XYZ(640 * 16, 512 * 16, 0));
    packet->restoreXYOffset = PackGalleryRegister(SCE_GS_XYOFFSET_1, skyXyoffset_1);
    const RwUInt32 galleryFrame = galleryBasePointer | ((galleryFormat << 24) | ((galleryWidth >> 6) << 16));
    packet->restoreFrame = PackGalleryRegister(SCE_GS_FRAME_1, galleryFrame);
    packet->zWriteEnable = PackGalleryRegister(SCE_GS_ZBUF_1, skyZbuf_1 & ~zWriteMask);
    packet->ditherDisable = PackGalleryRegister(SCE_GS_DTHE, SCE_GS_SET_DTHE(0));

    // The retail flush extends through the next 128-byte cache line (0x00512748).
    const RwUInt32 endAddress = reinterpret_cast<RwUInt32>(packet + 1);
    SyncDCache(packet, reinterpret_cast<void *>(endAddress + 127));
}

void CPostEffects::Update()
{
    if (CWeather::Rain > 0.0f)
        m_bRainEnable = true;
    else
        m_bRainEnable = false;
}

void CPostEffects::DoScreenModeDependentInitializations()
{
    ImmediateModeFilterStuffInitialize();
    HeatHazeFXInit();
}

// The immediate-mode filter uses a full-screen triangle and a separate quad.
void CPostEffects::ImmediateModeFilterStuffInitialize()
{
    RwUInt8 r, g, b, a;

    ms_imf.uMinTri = 0.0f;
    ms_imf.vMinTri = 0.0f;
    ms_imf.screenZ = 3276.0f;
    ms_imf.recipCameraZ = 1.0f / 6.0f;
    ms_imf.uMaxTri = 2.0f;
    ms_imf.vMaxTri = 2.0f;
    ms_imf.pRasterDrawBuffer = GetGalleryRaster();
    ms_imf.sizeDrawBufferX = RwRasterGetWidth(ms_imf.pRasterDrawBuffer);
    ms_imf.sizeDrawBufferY = RwRasterGetHeight(ms_imf.pRasterDrawBuffer);

    RwReal fScreenSizeX = (RwReal)ms_imf.sizeDrawBufferX;
    RwReal fScreenSizeY = (RwReal)ms_imf.sizeDrawBufferY;

    RwIm2DVertexSetScreenX(&ms_imf.triangle[0], 0.0f);
    RwIm2DVertexSetScreenY(&ms_imf.triangle[0], 0.0f);
    RwIm2DVertexSetScreenZ(&ms_imf.triangle[0], ms_imf.screenZ);
    RwIm2DVertexSetU(&ms_imf.triangle[0], ms_imf.uMinTri, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.triangle[0], ms_imf.vMinTri, ms_imf.recipCameraZ);
    RwIm2DVertexSetRecipCameraZ(&ms_imf.triangle[0], ms_imf.recipCameraZ);

    RwIm2DVertexSetScreenX(&ms_imf.triangle[1], 2.0f * fScreenSizeX);
    RwIm2DVertexSetScreenY(&ms_imf.triangle[1], 0.0f);
    RwIm2DVertexSetScreenZ(&ms_imf.triangle[1], ms_imf.screenZ);
    RwIm2DVertexSetU(&ms_imf.triangle[1], ms_imf.uMaxTri, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.triangle[1], ms_imf.vMinTri, ms_imf.recipCameraZ);
    RwIm2DVertexSetRecipCameraZ(&ms_imf.triangle[1], ms_imf.recipCameraZ);

    RwIm2DVertexSetScreenX(&ms_imf.triangle[2], 0.0f);
    RwIm2DVertexSetScreenY(&ms_imf.triangle[2], 2.0f * fScreenSizeY);
    RwIm2DVertexSetScreenZ(&ms_imf.triangle[2], ms_imf.screenZ);
    RwIm2DVertexSetU(&ms_imf.triangle[2], ms_imf.uMinTri, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.triangle[2], ms_imf.vMaxTri, ms_imf.recipCameraZ);
    RwIm2DVertexSetRecipCameraZ(&ms_imf.triangle[2], ms_imf.recipCameraZ);

    r = 0;
    g = 200;
    b = 0;
    a = 255;

    RwIm2DVertexSetScreenX(&ms_imf.quad[0], 0.0f);
    RwIm2DVertexSetScreenY(&ms_imf.quad[0], 0.0f);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[0], ms_imf.screenZ);
    RwIm2DVertexSetU(&ms_imf.quad[0], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[0], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetRecipCameraZ(&ms_imf.quad[0], ms_imf.recipCameraZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[0], r, g, b, a);

    RwIm2DVertexSetScreenX(&ms_imf.quad[1], 0.0f);
    RwIm2DVertexSetScreenY(&ms_imf.quad[1], 0.0f);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[1], ms_imf.screenZ);
    RwIm2DVertexSetU(&ms_imf.quad[1], 1.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[1], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetRecipCameraZ(&ms_imf.quad[1], ms_imf.recipCameraZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[1], r, g, b, a);

    RwIm2DVertexSetScreenX(&ms_imf.quad[2], 0.0f);
    RwIm2DVertexSetScreenY(&ms_imf.quad[2], 0.0f);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[2], ms_imf.screenZ);
    RwIm2DVertexSetU(&ms_imf.quad[2], 0.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[2], 1.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetRecipCameraZ(&ms_imf.quad[2], ms_imf.recipCameraZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[2], r, g, b, a);

    RwIm2DVertexSetScreenX(&ms_imf.quad[3], 0.0f);
    RwIm2DVertexSetScreenY(&ms_imf.quad[3], 0.0f);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[3], ms_imf.screenZ);
    RwIm2DVertexSetU(&ms_imf.quad[3], 1.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[3], 1.0f, ms_imf.recipCameraZ);
    RwIm2DVertexSetRecipCameraZ(&ms_imf.quad[3], ms_imf.recipCameraZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[3], r, g, b, a);

    DrawQuadSetDefaultUVs();
}

void CPostEffects::ImmediateModeRenderStatesStore()
{
    RwRenderStateGet(rwRENDERSTATESRCBLEND, &ms_imf.blendSrc);
    RwRenderStateGet(rwRENDERSTATEDESTBLEND, &ms_imf.blendDst);
    RwRenderStateGet(rwRENDERSTATEFOGENABLE, &ms_imf.bFog);
    RwRenderStateGet(rwRENDERSTATECULLMODE, &ms_imf.cullMode);
    RwRenderStateGet(rwRENDERSTATEZTESTENABLE, &ms_imf.bZTest);
    RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, &ms_imf.bZWrite);
    RwRenderStateGet(rwRENDERSTATESHADEMODE, &ms_imf.shadeMode);
    RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE, &ms_imf.bVertexAlpha);
    RwRenderStateGet(rwRENDERSTATETEXTUREADDRESS, &ms_imf.textureAddress);
    RwRenderStateGet(rwRENDERSTATETEXTUREFILTER, &ms_imf.textureFilter);
}

void CPostEffects::ImmediateModeRenderStatesSet()
{
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);
}

void CPostEffects::ImmediateModeRenderStatesReStore()
{
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)ms_imf.blendSrc);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)ms_imf.blendDst);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)ms_imf.bFog);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)ms_imf.cullMode);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)ms_imf.bZTest);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)ms_imf.bZWrite);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)ms_imf.shadeMode);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)ms_imf.bVertexAlpha);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)ms_imf.textureAddress);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)ms_imf.textureFilter);
}

static inline bool ShouldRenderWorldFilter()
{
    if (!gWorldFilterEnabled)
        return false;
    if (CGame::currArea != AREA_MAIN_MAP || FindPlayerPed()->GetAreaCode() != AREA_MAIN_MAP)
        return false;
    return true;
}

void CPostEffects::DrawQuad(RwReal xPos, RwReal yPos, RwReal xSize, RwReal ySize, RwUInt8 r, RwUInt8 g, RwUInt8 b,
                            RwUInt8 a, RwRaster *pRaster)
{
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pRaster);

    RwIm2DVertexSetScreenX(&ms_imf.quad[0], xPos);
    RwIm2DVertexSetScreenY(&ms_imf.quad[0], yPos);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[0], ms_imf.screenZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[0], r, g, b, a);

    RwIm2DVertexSetScreenX(&ms_imf.quad[1], xPos + xSize);
    RwIm2DVertexSetScreenY(&ms_imf.quad[1], yPos);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[1], ms_imf.screenZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[1], r, g, b, a);

    RwIm2DVertexSetScreenX(&ms_imf.quad[2], xPos);
    RwIm2DVertexSetScreenY(&ms_imf.quad[2], yPos + ySize);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[2], ms_imf.screenZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[2], r, g, b, a);

    RwIm2DVertexSetScreenX(&ms_imf.quad[3], xPos + xSize);
    RwIm2DVertexSetScreenY(&ms_imf.quad[3], yPos + ySize);
    RwIm2DVertexSetScreenZ(&ms_imf.quad[3], ms_imf.screenZ);
    RwIm2DVertexSetIntRGBA(&ms_imf.quad[3], r, g, b, a);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, ms_imf.quad, PE_QUAD_NUM_VERTICES);
}

void CPostEffects::DrawQuadSetUVs(RwReal u1, RwReal v1, RwReal u2, RwReal v2, RwReal u3, RwReal v3, RwReal u4,
                                  RwReal v4)
{
    RwIm2DVertexSetU(&ms_imf.quad[0], u1, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[0], v1, ms_imf.recipCameraZ);
    RwIm2DVertexSetU(&ms_imf.quad[1], u2, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[1], v2, ms_imf.recipCameraZ);
    RwIm2DVertexSetU(&ms_imf.quad[2], u4, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[2], v4, ms_imf.recipCameraZ);
    RwIm2DVertexSetU(&ms_imf.quad[3], u3, ms_imf.recipCameraZ);
    RwIm2DVertexSetV(&ms_imf.quad[3], v3, ms_imf.recipCameraZ);
}

void CPostEffects::DrawQuadSetPixelUVs(RwReal u1, RwReal v1, RwReal u2, RwReal v2, RwReal u3, RwReal v3, RwReal u4,
                                       RwReal v4)
{
    RwReal oosx = 1.0f / ms_imf.sizeDrawBufferX;
    RwReal oosy = 1.0f / ms_imf.sizeDrawBufferY;
    DrawQuadSetUVs(u1 * oosx, v1 * oosy, u2 * oosx, v2 * oosy, u3 * oosx, v3 * oosy, u4 * oosx, v4 * oosy);
}

void CPostEffects::DrawQuadSetDefaultUVs()
{
    DrawQuadSetUVs(0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f);
}

void CPostEffects::Close()
{
    RwRasterDestroy(m_pGrainRaster);
    if (pRasterFrontBuffer)
    {
        RwRasterDestroy(pRasterFrontBuffer);
        pRasterFrontBuffer = NULL;
    }
}

void CPostEffects::ScriptResetForEffects()
{
    m_bNightVision = false;
    m_bInfraredVision = false;
    m_bHeatHazeFX = false;
    m_bDarknessFilter = false;
    m_bCCTV = false;
    CWaterLevel::ScriptWaterFogToggle(true);
}

void CPostEffects::ScriptNightVisionSwitch(bool n)
{
    if (n)  // the whole register tested on the PS2
    {
        m_bInfraredVision = false;  // stored first on the PS2 (513228)
        m_bNightVision = true;
    }
    else
        m_bNightVision = false;
}

void CPostEffects::ScriptInfraredVisionSwitch(bool n)
{
    if (n)  // the whole register tested on the PS2
    {
        m_bNightVision = false;  // stored first on the PS2 (513258)
        m_bInfraredVision = true;
    }
    else
        m_bInfraredVision = false;
}

void CPostEffects::ScriptHeatHazeFXSwitch(bool n)
{
    m_bHeatHazeFX = n;
}

void CPostEffects::ScriptDarknessFilterSwitch(bool n, Int32 alpha)
{
    m_bDarknessFilter = n;
    if (alpha == -1)
        m_DarknessFilterAlpha = m_DarknessFilterAlphaDefault;
    else
    {
        // two tests on the PS2 (5132b0)
        if (alpha < 0)
            alpha = 0;
        if (alpha > 255)
            alpha = 255;
        m_DarknessFilterAlpha = alpha;
    }
}

void RenderPreWorldFilter()
{
    if (gPreWorldFilterTint)
    {
        CPostEffects::ImmediateModeRenderStatesStore();
        CPostEffects::ImmediateModeRenderStatesSet();
        CPostEffects::DrawQuad(0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT, 64, 255, 0, 255, NULL);
        CPostEffects::ImmediateModeRenderStatesReStore();
    }

    if (ShouldRenderWorldFilter())
    {
        CPostEffects::ImmediateModeRenderStatesStore();
        CPostEffects::ImmediateModeRenderStatesSet();

        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);

        const float screenZ = CPostEffects::ms_imf.screenZ;
        CPostEffects::ms_imf.screenZ = RwIm2DGetFarScreenZ();
        CPostEffects::DrawQuad(0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 0, 255, NULL);
        CPostEffects::ms_imf.screenZ = screenZ;

        CPostEffects::ImmediateModeRenderStatesReStore();
    }
}

void RenderPostWorldFilter()
{
    if (ShouldRenderWorldFilter())
    {
        CPostEffects::ImmediateModeRenderStatesStore();
        CPostEffects::ImmediateModeRenderStatesSet();

        int32 red, green, blue, alpha;
        alpha = blue = green = red = 255;
        if (!gPostWorldFilterGreenMask)
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        else
        {
            red = 0;
            blue = 0;
        }

        CPostEffects::DrawQuad(gPostWorldFilterScreenOffset, gPostWorldFilterScreenOffset,
                               CPostEffects::ms_imf.sizeDrawBufferX + gWorldFilterPadding,
                               CPostEffects::ms_imf.sizeDrawBufferY + gWorldFilterPadding,
                               red, green, blue, alpha, CPostEffects::ms_imf.pRasterDrawBuffer);

        CPostEffects::ImmediateModeRenderStatesReStore();
    }
}

void CPostEffects::ScriptCCTVSwitch(bool n)
{
    m_bCCTV = n;
}

void RenderFogOverride(RwInt32 shade);
void RestorePostEffectRenderState();

// The PS2's: the camera's update is ended for the effects, which mostly send their own GS packets, and begun again at
// the end; no front buffer copy. The fog comes first, the colour filter is always on, the water has no green lift,
// and RenderFogOverride and RestorePostEffectRenderState (0x515DEC, 0x515DF8) follow the CCTV. A photo goes to the
// gallery when L1 is held or the script asks (0x515E20), compressed by JPEG.PM into FrontEndMenuManager's buffer
void CPostEffects::Render()
{
    if (m_bDisableAllPostEffect)
        return;

    static float extraMultiplierLocal = SCREEN_EXTRA_MULT_BASE_CAP;
    static Int32 currentStrength;
    float extraMultiplier = 1.0f;
    float normalMultiplier;
    float multiplier;

    if (m_bFog)
        Fog();

    (RwCameraEndUpdate)(Scene.camera);

    RwRGBA col = {CTimeCycle::GetPostFx1Red(), CTimeCycle::GetPostFx1Green(), CTimeCycle::GetPostFx1Blue(),
                  CTimeCycle::GetPostFx1Alpha()};
    RwRGBA col2 = {CTimeCycle::GetPostFx2Red(), CTimeCycle::GetPostFx2Green(), CTimeCycle::GetPostFx2Blue(),
                   CTimeCycle::GetPostFx2Alpha()};
    // libGTASA's unused fogcol (DWARF line 2640): the PS2 copies its initialiser (0x6686CC) to the stack
    RwRGBA fogcol = {127, 127, 127, 0};

    if (m_bNightVision)
    {
        col.red = 64;
        col.green = 64;
        col.blue = 64;
        col2.red = 64;
        col2.green = 64;
        col2.blue = 64;
    }
    if (m_bInfraredVision)
    {
        col.red = 64;
        col.green = 64;
        col.blue = 64;
        col2.red = 64;
        col2.green = 64;
        col2.blue = 64;
    }

    col.red *= gfLaRiotsLightMult;
    col.green *= gfLaRiotsLightMult;
    col.blue *= gfLaRiotsLightMult;

    if (FindPlayerPed())
    {
        float extraMultiplierChangeRate = SCREEN_EXTRA_MULT_CHANGE_RATE * CTimer::GetTimeStep();
        if (CMaths::Abs(FindPlayerPed()->GetLightingFromCol(false) - extraMultiplierLocal) <
            extraMultiplierChangeRate)
            extraMultiplierLocal = FindPlayerPed()->GetLightingFromCol(false);
        else if (FindPlayerPed()->GetLightingFromCol(false) > extraMultiplierLocal)
            extraMultiplierLocal += extraMultiplierChangeRate;
        else
            extraMultiplierLocal -= extraMultiplierChangeRate;

        if (extraMultiplierLocal > SCREEN_EXTRA_MULT_BASE_CAP)
            extraMultiplierLocal = SCREEN_EXTRA_MULT_BASE_CAP;
        extraMultiplier =
            SCREEN_EXTRA_MULT_BASE_MULT * (1.0f - extraMultiplierLocal / SCREEN_EXTRA_MULT_BASE_CAP) + 1.0f;
    }

    // the PS2 scales through CMaths::MultNorm, the second pass by 1, its 1.0f loaded once ahead of the first (0x5141A0)
    normalMultiplier = 1.0f;
    multiplier = m_colour1Multiplier * extraMultiplier;
    col.red = MAX(MIN(CMaths::MultNorm(col.red, multiplier), 255.0f), 0.0f);
    col.green = MAX(MIN(CMaths::MultNorm(col.green, multiplier), 255.0f), 0.0f);
    col.blue = MAX(MIN(CMaths::MultNorm(col.blue, multiplier), 255.0f), 0.0f);
    multiplier = m_colour2Multiplier * extraMultiplier;
    col2.red = MAX(MIN(CMaths::MultNorm(col2.red, multiplier), 255.0f), 0.0f);
    col2.green = MAX(MIN(CMaths::MultNorm(col2.green, multiplier), 255.0f), 0.0f);
    col2.blue = MAX(MIN(CMaths::MultNorm(col2.blue, multiplier), 255.0f), 0.0f);

    col.red = MAX(MIN(CMaths::MultNorm(col.red, normalMultiplier), 255.0f), 0.0f);
    col.green = MAX(MIN(CMaths::MultNorm(col.green, normalMultiplier), 255.0f), 0.0f);
    col.blue = MAX(MIN(CMaths::MultNorm(col.blue, normalMultiplier), 255.0f), 0.0f);
    col2.red = MAX(MIN(CMaths::MultNorm(col2.red, normalMultiplier), 255.0f), 0.0f);
    col2.green = MAX(MIN(CMaths::MultNorm(col2.green, normalMultiplier), 255.0f), 0.0f);
    col2.blue = MAX(MIN(CMaths::MultNorm(col2.blue, normalMultiplier), 255.0f), 0.0f);

    ColourFilter(col, col2);

    if (m_bDarknessFilter && !m_bNightVision && !m_bInfraredVision)
    {
        DarknessFilter(m_DarknessFilterAlpha);
        Radiosity(m_DarknessFilterRadiosityIntensityLimit, 0, 2, 255);
    }

    if (m_bSpeedFXTestMode)
        SpeedFXManualSpeedForThisFrame(1.0f);

    if (m_bSpeedFX && m_bSpeedFXUserFlag && m_bSpeedFXUserFlagCurrentFrame)
    {
        CVehicle *pVehicle = FindPlayerVehicle();
        bool bUseSpeedFX = true;

        if (m_fSpeedFXManualSpeedCurrentFrame == 0.0f)
        {
            if (pVehicle)
            {
                Int32 vehicleType = pVehicle->GetVehicleType();
                if (vehicleType == VEHICLE_TYPE_PLANE || vehicleType == VEHICLE_TYPE_HELI ||
                    vehicleType == VEHICLE_TYPE_BOAT || vehicleType == VEHICLE_TYPE_TRAIN)
                    bUseSpeedFX = false;
                else if (vehicleType == VEHICLE_TYPE_CAR)
                {
                    CAutomobile *pCar = (CAutomobile *)pVehicle;
                    if ((pVehicle->hFlagsLocal & HF_NOS_INSTALLED) && pCar->m_fTyreTemp < 0.0f)
                    {
                        float fFwdSpeed = DotProduct(pCar->GetMoveSpeed(), pCar->GetMatrix().GetForward());
                        if (fFwdSpeed > 0.2f)
                        {
                            fFwdSpeed = fFwdSpeed * 2.0f * (pCar->GetGasPedal() + 1.0f);
                            if (fFwdSpeed > 1.0f)
                                fFwdSpeed = 1.0f;
                            SpeedFXManualSpeedForThisFrame(fFwdSpeed);
                            goto manualSpeed;
                        }
                    }
                }
            }
            else
                bUseSpeedFX = false;
            if (CCutsceneMgr::IsCutsceneRunning())
                bUseSpeedFX = false;
            if (bUseSpeedFX)
                SpeedFX(FindPlayerSpeed().Magnitude());
        }
        else
        {
        manualSpeed:
            SpeedFX(m_fSpeedFXManualSpeedCurrentFrame);
        }
    }

    m_fSpeedFXManualSpeedCurrentFrame = 0.0f;
    m_bSpeedFXUserFlagCurrentFrame = true;
    m_bInCutscene = false;
    if (CCutsceneMgr::IsCutsceneRunning() || CCutsceneMgr::IsCutsceneProcessing())
        m_bInCutscene = true;

    if (m_bNightVision)
    {
        if (!m_bInCutscene)
        {
            NightVision(m_NightVisionMainCol);
            Grain(m_NightVisionGrainStrength, true);
        }
    }
    else
        m_fNightVisionSwitchOnFXCount = m_fNightVisionSwitchOnFXTime;

    if (m_bInfraredVision && !m_bInCutscene)
    {
        InfraredVision(m_InfraredVisionCol, m_InfraredVisionMainCol);
        Grain(m_InfraredVisionGrainStrength, true);
    }

    if (m_bRadiosity && !m_bDarknessFilter)
    {
        if (!m_bRadiosityBypassTimeCycleIntensityLimit)
            Radiosity(CTimeCycle::GetHighLightMinIntensity(), m_RadiosityFilterPasses, m_RadiosityRenderPasses,
                      m_RadiosityIntensity);
        else
            Radiosity(m_RadiosityIntensityLimit, m_RadiosityFilterPasses, m_RadiosityRenderPasses,
                      m_RadiosityIntensity);
    }

    if (m_bRainEnable || currentStrength)
    {
        if (currentStrength < CWeather::Rain * 128.0f)
            currentStrength++;
        if (currentStrength > CWeather::Rain * 128.0f)
            currentStrength--;
        currentStrength = MAX(0, currentStrength);
        if (!CCullZones::CamNoRain() && !CCullZones::PlayerNoRain() && CWeather::UnderWaterness <= 0.0f &&
            CGame::currArea == AREA_MAIN_MAP && TheCamera.GetPosition().z <= WEATHER_NO_RAIN_HEIGHT)
            Grain(currentStrength / 4, true);
    }

    if (m_bGrainEnable)
        Grain(m_grainStrength, true);

    if (m_bHeatHazeFX || CWeather::HeatHaze > 0.0f || g_fxMan.m_foundHeatHazeInfo ||
        CWeather::UnderWaterness >= GetWaterFXStartUnderWaterness())
    {
        if (m_bHeatHazeFX)
            HeatHazeFX(1.0f, false);
        else if (CWeather::UnderWaterness >= GetWaterFXStartUnderWaterness())
            HeatHazeFX(1.0f, false);
        else if (CWeather::HeatHaze > 0.0f)
            HeatHazeFX(CWeather::HeatHazeFXControl, false);
        else if (g_fxMan.m_foundHeatHazeInfo)
            HeatHazeFX(1.0f, true);
    }

    if (m_waterEnable || CWeather::UnderWaterness >= GetWaterFXStartUnderWaterness())
    {
        float fDarknessMult = 1.0f;

        if (m_bWaterDepthDarkness)
        {
            float fCurrentDepth = CWeather::WaterDepth;
            if (fCurrentDepth > m_fWaterFullDarknessDepth)
                fCurrentDepth = m_fWaterFullDarknessDepth;

            fDarknessMult = 1.0f - fCurrentDepth / m_fWaterFullDarknessDepth;
        }

        RwRGBA col;
        col.red = m_waterCol.red * fDarknessMult;
        col.green = m_waterCol.green * fDarknessMult;
        col.blue = m_waterCol.blue * fDarknessMult;

        UnderWaterRipple(col, m_xoffset, m_yoffset, m_waterStrength, m_waterSpeed, m_waterFreq);
    }

    if (m_bCCTV)
        CCTV();

    if (gUsePostEffectFogOverride)
        RenderFogOverride(gPostEffectFogShade);

    RestorePostEffectRenderState();

    static bool8 done_wait_one_frame;
    static bool8 m_SavePhotoInGallery;
    if (!done_wait_one_frame && CWeapon::ms_bTakePhoto)
    {
        if (CPad::GetPad(0)->GetLeftShoulder1() || m_bSavePhotoFromScript)
            m_SavePhotoInGallery = true;
        done_wait_one_frame = true;
    }
    else if (done_wait_one_frame && CWeapon::ms_bTakePhoto)
    {
        done_wait_one_frame = false;
        CTimer::Suspend();
        if (m_SavePhotoInGallery)
        {
            RwCameraShowRaster(Scene.camera, NULL, 0);
            LoadCodeOverlay("jpeg.pm", _overlay_load);
            unsigned int size = MC_GALLERY_PICTURE_SIZE;
            FrontEndMenuManager.gallery_image_buffer = (char *)CMemoryMgr::Malloc(MC_GALLERY_PICTURE_SIZE, 0);
            JPegCompressScreenToBuffer(TheCamera.m_pRwCamera, &FrontEndMenuManager.gallery_image_buffer, &size);
            ForgetCodeOverlay();
            FrontEndMenuManager.m_bEnteredViaGallery = true;
            FrontEndMenuManager.m_bActivateMenuNextFrame = true;
        }
        CTimer::Resume();
        if (!FrontEndMenuManager.m_bActivateMenuNextFrame)
            CSpecialFX::TriggerCameraFlash();
        m_SavePhotoInGallery = false;
        CWeapon::ms_bTakePhoto = false;
        m_bSavePhotoFromScript = false;
    }

    RsCameraBeginUpdate(Scene.camera);
}

// after the photo-saving function's statics, where the PS2 original's .sbss has them
// with an initialiser, after pRasterFrontBuffer (see the file's .bss above): the original has gfFogAngle first
static float gfFogAngle = 0.0f;
// real name unknown: an unread dword between the two (c402e0); only an external definition keeps it in the object
int32 postEffectsUnreferencedWord = 0;
static float gfFogRadius = 0.0f;
static float fDayNightBalanceParamOld;

extern "C" RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwInt32 count);
extern "C" RwInt32 GetRasterGsBufferInfo(RwRaster *pRaster, RwInt32 *pBufferWidth, RwInt32 *pPixelFormat);
extern RwUInt128 *_rwDMAPktPtr;
extern RwInt16 gPostEffectRegisterCount; // the registers appended to the open GIF packet (name invented)
extern "C" RwInt32 GetZBufferGsBufferInfo(RwInt32 *pPixelFormat);
extern "C" RwInt64 skyZbuf_1;
extern long skyFogcol;
extern long skyAlpha_1;

// TODO(#964) Uses the shared MAKE128 quadword packing primitive.
#define APPEND_POST_EFFECT_REGISTER(packet, address, value) \
    do \
    { \
        RwUInt128 packed; \
        MAKE128(packed, address, value); \
        *(packet)++ = packed; \
        ++gPostEffectRegisterCount; \
    } while (0)

// Restore the GS state cached by Sky after CPostEffects::Render (0x00515DF8). The name is inferred.
void RestorePostEffectRenderState()
{
    const RwInt32 registerCount = 4;
    if (_rwDMAOpenVIFPkt(0x80000000u, registerCount + 1))
    {
        RwUInt128 *packet = _rwDMAPktPtr;
        RwUInt128 word;
        MAKE128(word, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(registerCount, 1, 0, 0, SCE_GIF_PACKED, 1));
        *packet++ = word;
        gPostEffectRegisterCount = 0;

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEST_1, skyTest_1);

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, skyAlpha_1);

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FOGCOL, skyFogcol);

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ZBUF_1, skyZbuf_1);
        _rwDMAPktPtr = packet;
    }
}

void CPostEffects::NightVision(RwRGBA colour)
{
    RwRaster *pDrawBuffer = ms_imf.pRasterDrawBuffer;

    if (m_fNightVisionSwitchOnFXCount > 0.0f)
    {
        m_fNightVisionSwitchOnFXCount -= CTimer::GetTimeStep();
        if (m_fNightVisionSwitchOnFXCount <= 0.0f)
            m_fNightVisionSwitchOnFXCount = 0.0f;

        if ((RwCameraBeginUpdate)(Scene.camera))
        {
            ImmediateModeRenderStatesStore();
            ImmediateModeRenderStatesSet();
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

            Int32 fxLoop = m_fNightVisionSwitchOnFXCount;
            for (Int32 i = 0; i < fxLoop; i++)
                DrawQuad(0.0f, 0.0f, ms_imf.sizeDrawBufferX, ms_imf.sizeDrawBufferY, 8, 8, 8, 255, pDrawBuffer);

            ImmediateModeRenderStatesReStore();
            (RwCameraEndUpdate)(Scene.camera);
        }
    }

    SetFilterMainColour(pDrawBuffer, colour);
}

void CPostEffects::NightVisionSetLights()
{
    // a return on the PS2 (516360, 516b50)
    if (!m_bNightVision || m_bInCutscene)
        return;
    SetLightsForNightVision();
}

void CPostEffects::InfraredVision(RwRGBA colour, RwRGBA colourMain)
{
    const RwUInt8 red = colour.red;
    const RwUInt8 green = colour.green;
    const RwUInt8 blue = colour.blue;

    if ((RwCameraBeginUpdate)(Scene.camera))
    {
        RwRaster *pDrawBuffer = ms_imf.pRasterDrawBuffer;

        ImmediateModeRenderStatesStore();
        ImmediateModeRenderStatesSet();

        const float shift = m_fInfraredVisionFilterRadius;
        const float shiftU[4] = {-shift, shift, shift, -shift};
        const float shiftV[4] = {-shift, -shift, shift, shift};

        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, ms_imf.pRasterDrawBuffer);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

        RwIm2DVertexSetIntRGBA(&ms_imf.triangle[0], red, green, blue, 255);
        RwIm2DVertexSetIntRGBA(&ms_imf.triangle[1], red, green, blue, 255);
        RwIm2DVertexSetIntRGBA(&ms_imf.triangle[2], red, green, blue, 255);

        for (Int32 i = 0; i < 4; i++)
        {
            RwIm2DVertexSetU(&ms_imf.triangle[0], ms_imf.uMinTri + shiftU[i], ms_imf.recipCameraZ);
            RwIm2DVertexSetV(&ms_imf.triangle[0], ms_imf.vMinTri + shiftV[i], ms_imf.recipCameraZ);
            RwIm2DVertexSetU(&ms_imf.triangle[1], ms_imf.uMaxTri + shiftU[i], ms_imf.recipCameraZ);
            RwIm2DVertexSetV(&ms_imf.triangle[1], ms_imf.vMinTri + shiftV[i], ms_imf.recipCameraZ);
            RwIm2DVertexSetU(&ms_imf.triangle[2], ms_imf.uMinTri + shiftU[i], ms_imf.recipCameraZ);
            RwIm2DVertexSetV(&ms_imf.triangle[2], ms_imf.vMaxTri + shiftV[i], ms_imf.recipCameraZ);
            RwIm2DRenderTriangle(ms_imf.triangle, 3, 0, 1, 2);
        }

        ImmediateModeRenderStatesReStore();
        (RwCameraEndUpdate)(Scene.camera);

        SetFilterMainColour(pDrawBuffer, colourMain);
    }
}

void CPostEffects::InfraredVisionSetLightsForHeatObjects()
{
    if (m_bInfraredVision && !m_bInCutscene)
        SetLightsForInfraredVisionHeatObjects();
}

void CPostEffects::InfraredVisionStoreAndSetLightsForHeatObjects(CPed *pPed)
{
    if (!m_bInfraredVision || m_bInCutscene)
        return;

    RwRGBAReal fOriginalColor = m_fInfraredVisionHeatObjectCol;

    if (pPed->GetPedState() == PED_DEAD)
    {
        Int32 deathTime = CTimer::GetTimeInMilliseconds() - pPed->m_nTimeOfDeath;
        if (deathTime < 0)
            deathTime = -deathTime;
        float fColorChanger = deathTime / INFRARED_DEATH_FADE_TIME;
        m_fInfraredVisionHeatObjectCol.red -= fColorChanger;
        if (m_fInfraredVisionHeatObjectCol.red < 0.0f)
            m_fInfraredVisionHeatObjectCol.red = 0.0f;
        m_fInfraredVisionHeatObjectCol.green = 0.0f;
        m_fInfraredVisionHeatObjectCol.blue += fColorChanger;
        if (m_fInfraredVisionHeatObjectCol.blue > 1.0f)
            m_fInfraredVisionHeatObjectCol.blue = 1.0f;
    }

    StoreAndSetLightsForInfraredVisionHeatObjects();
    m_fInfraredVisionHeatObjectCol = fOriginalColor;
}

void CPostEffects::InfraredVisionRestoreLightsForHeatObjects()
{
    // a return on the PS2 (516b30)
    if (!m_bInfraredVision || m_bInCutscene)
        return;
    RestoreLightsForInfraredVisionHeatObjects();
}

void CPostEffects::InfraredVisionSetLightsForDefaultObjects()
{
    // a return on the PS2 (516360, 516b50)
    if (!m_bInfraredVision || m_bInCutscene)
        return;
    SetLightsForInfraredVisionDefaultObjects();
}

void CPostEffects::HeatHazeFXInit()
{
    if (m_HeatHazeFXType == m_HeatHazeFXTypeLast)
        return;

    // each type's intensity and speed range: tuning, as Android writes it
    switch (m_HeatHazeFXType)
    {
    case 0:
        m_HeatHazeFXIntensity = 80;
        m_HeatHazeFXRandomShift = 0;
        m_HeatHazeFXSpeedMin = 12;
        m_HeatHazeFXSpeedMax = 18;
        m_HeatHazeFXScanSizeX = SCALE_HUD_X(47.0f);
        m_HeatHazeFXScanSizeY = SCALE_HUD_Y(47.0f);
        m_HeatHazeFXRenderSizeX = SCALE_HUD_X(50.0f);
        m_HeatHazeFXRenderSizeY = SCALE_HUD_Y(50.0f);
        break;
    case 1:
        m_HeatHazeFXIntensity = 32;
        m_HeatHazeFXRandomShift = 0;
        m_HeatHazeFXSpeedMin = 6;
        m_HeatHazeFXSpeedMax = 10;
        m_HeatHazeFXScanSizeX = SCALE_HUD_X(100.0f);
        m_HeatHazeFXScanSizeY = SCALE_HUD_Y(52.0f);
        m_HeatHazeFXRenderSizeX = SCALE_HUD_X(100.0f);
        m_HeatHazeFXRenderSizeY = SCALE_HUD_Y(60.0f);
        break;
    case 2:
        m_HeatHazeFXIntensity = 32;
        m_HeatHazeFXRandomShift = 0;
        m_HeatHazeFXSpeedMin = 4;
        m_HeatHazeFXSpeedMax = 8;
        m_HeatHazeFXScanSizeX = SCALE_HUD_X(70.0f);
        m_HeatHazeFXScanSizeY = SCALE_HUD_Y(70.0f);
        m_HeatHazeFXRenderSizeX = SCALE_HUD_X(80.0f);
        m_HeatHazeFXRenderSizeY = SCALE_HUD_Y(80.0f);
        break;
    case 3:
        m_HeatHazeFXIntensity = 150;
        m_HeatHazeFXRandomShift = 0;
        m_HeatHazeFXSpeedMin = 5;
        m_HeatHazeFXSpeedMax = 8;
        m_HeatHazeFXScanSizeX = SCALE_HUD_X(60.0f);
        m_HeatHazeFXScanSizeY = SCALE_HUD_Y(24.0f);
        m_HeatHazeFXRenderSizeX = SCALE_HUD_X(62.0f);
        m_HeatHazeFXRenderSizeY = SCALE_HUD_Y(24.0f);
        break;
    case 4:
        m_HeatHazeFXIntensity = 150;
        m_HeatHazeFXRandomShift = 1;
        m_HeatHazeFXSpeedMin = 5;
        m_HeatHazeFXSpeedMax = 8;
        m_HeatHazeFXScanSizeX = SCALE_HUD_X(60.0f);
        m_HeatHazeFXScanSizeY = SCALE_HUD_Y(24.0f);
        m_HeatHazeFXRenderSizeX = SCALE_HUD_X(62.0f);
        m_HeatHazeFXRenderSizeY = SCALE_HUD_Y(24.0f);
        break;
    }

    m_HeatHazeFXTypeLast = m_HeatHazeFXType;

    for (Int32 i = 0; i < NUM_HEAT_HAZE_PARTICLES; i++)
    {
        // the PS2's fixed screen size (516d4c: 640, 448)
        hpX[i] = CGeneral::GetRandomNumberInRange(0, DEFAULT_SCREEN_WIDTH - m_HeatHazeFXScanSizeX);
        hpY[i] = CGeneral::GetRandomNumberInRange(0, DEFAULT_SCREEN_HEIGHT - m_HeatHazeFXScanSizeY);
        hpS[i] = CGeneral::GetRandomNumberInRange(m_HeatHazeFXSpeedMin, m_HeatHazeFXSpeedMax);
    }
}

// The PS2's heat haze (0x00516E70): the gallery raster copied into the depth buffer as one sprite, then each haze
// particle drawn back from the copy as a sprite, blended in by the intensity. In the alpha mask mode the effects are
// drawn first over a black quad, and the GS's destination alpha test limits the copy to the mask they leave. The PS2 has
// no stencil, and its screen is the fixed 640x448 (PC reads the front buffer's size)
void CPostEffects::HeatHazeFX(float fIntensity, bool bAlphaMaskMode)
{
    if (bAlphaMaskMode)
    {
        RwRGBA colDummy = {0, 0, 0, 0};
        RwCameraClear(Scene.camera, &colDummy, rwCAMERACLEARZ);
        if ((RwCameraBeginUpdate)(Scene.camera))
        {
            ImmediateModeRenderStatesStore();
            ImmediateModeRenderStatesSet();
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
            DrawQuad(0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 0, 255, NULL);
            g_fx.Render(TheCamera.m_pRwCamera, true);
            ImmediateModeRenderStatesReStore();
            (RwCameraEndUpdate)(Scene.camera);
        }
        else
            return;
    }
    else
        m_bHeatHazeMaskModeTest = false;

    if (fIntensity < 0.0f)
        fIntensity = 0.0f;
    if (fIntensity > 1.0f)
        fIntensity = 1.0f;

    HeatHazeFXInit();

    RwRaster *raster = GetGalleryRaster();
    RwInt32 width, format, depthFormat;
    const RwInt32 basePointer = GetRasterGsBufferInfo(raster, &width, &format);
    const RwInt32 depthBasePointer = GetZBufferGsBufferInfo(&depthFormat);
    const RwInt32 galleryBasePointer = GetRasterGsBufferInfo(raster, &width, &format);
    RwUInt32 numSpriteRegisters = 1 + NUM_HEAT_HAZE_PARTICLES * 4;
    if (m_bHeatHazeMaskModeTest)
        numSpriteRegisters = 3;
    const RwUInt32 registerCount = numSpriteRegisters + 19;
    if (!_rwDMAOpenVIFPkt(0x80000000u, registerCount + 1))
        return;

    RwUInt128 *packet = _rwDMAPktPtr;
    RwUInt128 word;
    MAKE128(word, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(registerCount, 1, 0, 0, SCE_GIF_PACKED, 1));
    *packet++ = word;
    gPostEffectRegisterCount = 0;

    if (!bAlphaMaskMode)
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    else
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 4, 0, 0, 1, 0, 1, 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ZBUF_1, skyZbuf_1 | (RwUInt64(1) << 32));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYOFFSET_1, SCE_GS_SET_XYOFFSET(0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PABE, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_COLCLAMP, 1);

    // the gallery into the depth buffer, in the gallery's format (depthFormat is asked for but not used)
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1,
                                SCE_GS_SET_FRAME(depthBasePointer >> 5, width >> 6, format, 0xFF000000));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEXFLUSH, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(galleryBasePointer, width >> 6, format, 10, 10, 0, 1, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0));
    if (!m_bHeatHazeMaskModeTest)
    {
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(8, 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(width * 16 + 8, DEFAULT_SCREEN_HEIGHT * 16 + 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2,
                                    SCE_GS_SET_XYZ(DEFAULT_SCREEN_WIDTH * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
    }
    else
    {
        // the mask test mode: a red sprite instead of the copy
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 0, 0, 0, 0, 1, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(255, 0, 0, 255, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(255, 0, 0, 255, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2,
                                    SCE_GS_SET_XYZ(DEFAULT_SCREEN_WIDTH * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
    }

    // and the particles back into the gallery, blended in by the intensity
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1,
                                SCE_GS_SET_FRAME(basePointer >> 5, width >> 6, format, 0xFF000000));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEXFLUSH, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(depthBasePointer, width >> 6, format, 10, 10, 0, 1, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
    Int32 intensity = m_HeatHazeFXIntensity * fIntensity;
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 1, 2, 1, intensity >> 1));

    if (!m_bHeatHazeMaskModeTest)
    {
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0));

        Int32 numHeatParticles = NUM_HEAT_HAZE_PARTICLES;
        Int32 scanSizeX = m_HeatHazeFXScanSizeX;
        Int32 scanSizeY = m_HeatHazeFXScanSizeY;
        Int32 renderSizeX = m_HeatHazeFXRenderSizeX;
        Int32 renderSizeY = m_HeatHazeFXRenderSizeY;
        Int32 renderCenterShiftX = (renderSizeX - scanSizeX) / 2;
        Int32 renderCenterShiftY = (renderSizeY - scanSizeY) / 2;

        for (Int32 i = 0; i < numHeatParticles; i++)
        {
            Int32 scanX = hpX[i];
            Int32 scanY = hpY[i];
            Int32 renderX = scanX - renderCenterShiftX;
            Int32 renderY = scanY - renderCenterShiftY;

            if (m_HeatHazeFXRandomShift > 0)
            {
                renderX += CGeneral::GetRandomNumberInRange(-m_HeatHazeFXRandomShift, m_HeatHazeFXRandomShift);
                renderY += CGeneral::GetRandomNumberInRange(-m_HeatHazeFXRandomShift, m_HeatHazeFXRandomShift);
            }

            if (renderX < 0)
            {
                renderX = 0;
                scanX += renderCenterShiftX;
            }
            if (renderX > DEFAULT_SCREEN_WIDTH - renderSizeX)
            {
                renderX = DEFAULT_SCREEN_WIDTH - renderSizeX;
                scanX -= renderCenterShiftX;
            }
            if (renderY < 0)
            {
                renderY = 0;
                scanY += renderCenterShiftY;
            }
            if (renderY > DEFAULT_SCREEN_HEIGHT - renderSizeY)
            {
                renderY = DEFAULT_SCREEN_HEIGHT - renderSizeY;
                scanY -= renderCenterShiftY;
            }

            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(scanX * 16 + 8, scanY * 16 + 8));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(renderX * 16, renderY * 16, 0));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV,
                                        SCE_GS_SET_UV((scanX + scanSizeX) * 16 + 8, (scanY + scanSizeY) * 16 + 8));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2,
                                        SCE_GS_SET_XYZ((renderX + renderSizeX) * 16, (renderY + renderSizeY) * 16, 0));

            hpY[i] -= (Int32)(hpS[i] * (CTimer::GetTimeStep() / 2.0f));
            if (hpY[i] < 0)
            {
                hpX[i] = CGeneral::GetRandomNumberInRange(0, DEFAULT_SCREEN_WIDTH - scanSizeX);
                hpY[i] = DEFAULT_SCREEN_HEIGHT - scanSizeY;
                hpS[i] = CGeneral::GetRandomNumberInRange(m_HeatHazeFXSpeedMin, m_HeatHazeFXSpeedMax);
            }
        }
    }
    else
    {
        // and the mask test mode's whole-screen sprite. Its corner is an int, not SCE_GS_SET_XYZ's u_long: the game
        // builds it again here (0x00517AA0) where the u_long the two sprites above leave in a register would be reused
        // TODO(#1460): the int corner stops Metrowerks reusing the earlier sprites' u_long constant
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 0, 0, 0, 0, 1, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2,
                                    DEFAULT_SCREEN_WIDTH * 16 | DEFAULT_SCREEN_HEIGHT * 16 << 16);
    }
    _rwDMAPktPtr = packet;
}

// The PS2's radiosity, drawn as GS sprites: the gallery copied into the depth buffer (scaled down to the radiosity
// size, or 1:1 in 32-pixel-wide strips), halved filterPasses times there with bilinear filtering, darkened by
// intensityLimit, then laid back over the gallery renderPasses times, blended in by intensity. On the PS2 (0x00517B80)
// the strip loops count with a j of their own and the filter and pass loops with i, declared ahead of the packet
// pointer: the filter loop's counter is then i's first live range and takes t8 after the packet's s5 (0x518024)
void CPostEffects::Radiosity(Int32 intensityLimit, Int32 filterPasses, Int32 renderPasses, Int32 intensity)
{
    Int32 i;
    RwUInt128 *packet;
    Int32 downsampleSizeX = m_RadiosityPixelsX;
    Int32 downsampleSizeY = m_RadiosityPixelsY;
    Int32 downsampleSizeLastX;
    Int32 downsampleSizeLastY;
    Int32 finalSizeX = downsampleSizeX;
    Int32 finalSizeY = downsampleSizeY;
    RwRaster *pRaster = GetGalleryRaster();
    RwInt32 width, format, depthFormat;
    const RwInt32 frameBasePointer = GetRasterGsBufferInfo(pRaster, &width, &format);
    const RwInt32 depthBasePointer = GetZBufferGsBufferInfo(&depthFormat);
    const RwInt32 basePointer = GetRasterGsBufferInfo(pRaster, &width, &format);
    const RwInt32 numStrips = DEFAULT_SCREEN_WIDTH / 32;

    RwInt32 setupRegisters, filterRegisters, renderRegisters;
    RwUInt32 stripRegisters = 0;
    if (!m_bRadiosityStripCopyMode)
    {
        filterRegisters = filterPasses * 4 + 4;
        setupRegisters = 19;
        renderRegisters = renderPasses * 4 + 6;
    }
    else
    {
        filterRegisters = filterPasses * 4 + 4;
        setupRegisters = 15 + numStrips * 4;
        renderRegisters = 6;
        // TODO(#1460): the unsigned strip count keeps the game's (renderPasses * 4) * 20, which Metrowerks would fold
        // into renderPasses * 80
        stripRegisters = renderPasses * 4 * (RwUInt32)numStrips;

    }
    if (filterPasses == 0)
        filterRegisters = 0;
    if (renderPasses == 0)
        renderRegisters = 0;
    const RwUInt32 registerCount = setupRegisters + filterRegisters + renderRegisters;
    if (!_rwDMAOpenVIFPkt(0x80000000u, registerCount + 1))
        return;

    packet = _rwDMAPktPtr;
    RwUInt128 word;
    MAKE128(word, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(registerCount, 1, 0, 0, SCE_GIF_PACKED, 1));
    *packet++ = word;
    gPostEffectRegisterCount = 0;

    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ZBUF_1, skyZbuf_1 | (RwUInt64(1) << 32));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYOFFSET_1, SCE_GS_SET_XYOFFSET(0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PABE, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_COLCLAMP, 1);

    // the gallery into the depth buffer
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1,
                                SCE_GS_SET_FRAME(depthBasePointer >> 5, width >> 6, format, 0xFF000000));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEXFLUSH, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(basePointer, width >> 6, format, 10, 10, 0, 1, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));
    if (!m_bRadiosityStripCopyMode)
    {
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(8, 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(width * 16 + 8, DEFAULT_SCREEN_HEIGHT * 16 + 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(downsampleSizeX * 16, downsampleSizeY * 16, 0));
    }
    else
    {
        for (Int32 j = 0; j < numStrips; j++)
        {
            RwInt32 x = j * 32;
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(x * 16 + 8, 8));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(x * 16, 0, 0));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV((j + 1) * 32 * 16 + 8, DEFAULT_SCREEN_HEIGHT * 16 + 8));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ((j + 1) * 32 * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
        }
    }

    // halved in place, filtered
    if (filterPasses > 0)
    {
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEXFLUSH, 0);
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                    SCE_GS_SET_TEX0(depthBasePointer, width >> 6, format, 10, 10, 0, 1, 0, 0, 0, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));
        for (i = 0; i < filterPasses; i++)
        {
            downsampleSizeLastX = downsampleSizeX;
            downsampleSizeLastY = downsampleSizeY;
            downsampleSizeX /= 2;
            downsampleSizeY /= 2;
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV,
                                        SCE_GS_SET_UV(m_RadiosityFilterUCorrection * 16 + 8, m_RadiosityFilterVCorrection * 16 + 8));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV,
                                        SCE_GS_SET_UV(downsampleSizeLastX * 16 + 8, downsampleSizeLastY * 16 + 8));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2,
                                        SCE_GS_SET_XYZ((downsampleSizeX + 1) * 16, (downsampleSizeY + 1) * 16, 0));
        }
    }

    // cut down by intensityLimit
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(1, 0, 2, 1, 0x80));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(intensityLimit, intensityLimit, intensityLimit, 0x80, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2,
                                SCE_GS_SET_XYZ((downsampleSizeX + 1) * 16, (downsampleSizeY + 1) * 16, 0));

    // and back over the gallery
    if (renderPasses > 0)
    {
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1,
                                    SCE_GS_SET_FRAME(frameBasePointer >> 5, width >> 6, format, 0xFF000000));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEXFLUSH, 0);
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                    SCE_GS_SET_TEX0(depthBasePointer, width >> 6, format, 10, 10, 0, 1, 0, 0, 0, 0, 0));
        if (m_bRadiosityLinearFilter)
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
        else
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0));
        if (m_bRadiosityDebug)
        {
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(255, 255, 255, 255, 0));
        }
        else
        {
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 2, 1, intensity >> 1));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0));
        }

        finalSizeX = downsampleSizeX;
        finalSizeY = downsampleSizeY;
        if (!m_bRadiosityStripCopyMode)
        {
            for (i = 0; i < renderPasses; i++)
            {
                APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(8, 8));
                APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
                APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(finalSizeX * 16 + 8, finalSizeY * 16 + 8));
                APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(width * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
            }
        }
    }
    _rwDMAPktPtr = packet;

    // in strips, in a packet of its own
    if (renderPasses > 0 && m_bRadiosityStripCopyMode)
    {
        if (!_rwDMAOpenVIFPkt(0x80000000u, stripRegisters + 1))
            return;

        RwUInt128 *stripPacket = _rwDMAPktPtr;
        MAKE128(word, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(stripRegisters, 1, 0, 0, SCE_GIF_PACKED, 1));
        *stripPacket++ = word;
        gPostEffectRegisterCount = 0;

        for (i = 0; i < renderPasses; i++)
        {
            for (Int32 j = 0; j < numStrips; j++)
            {
                RwInt32 x = j * 32;
                APPEND_POST_EFFECT_REGISTER(stripPacket, SCE_GS_UV, SCE_GS_SET_UV(j * (finalSizeX / numStrips) * 16 + 8, 8));
                APPEND_POST_EFFECT_REGISTER(stripPacket, SCE_GS_XYZ2, SCE_GS_SET_XYZ(x * 16, 0, 0));
                APPEND_POST_EFFECT_REGISTER(stripPacket, SCE_GS_UV,
                                            SCE_GS_SET_UV((j + 1) * (finalSizeX / numStrips) * 16 + 8, finalSizeY * 16 + 8));
                APPEND_POST_EFFECT_REGISTER(stripPacket, SCE_GS_XYZ2,
                                            SCE_GS_SET_XYZ((j + 1) * 32 * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
            }
        }
        _rwDMAPktPtr = stripPacket;
    }
}

void CPostEffects::DarknessFilter(Int32 alpha)
{
    if ((RwCameraBeginUpdate)(Scene.camera))
    {
        ImmediateModeRenderStatesStore();
        ImmediateModeRenderStatesSet();
        DrawQuad(0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 0, alpha, NULL);
        ImmediateModeRenderStatesReStore();
        (RwCameraEndUpdate)(Scene.camera);
    }
}

void CPostEffects::CCTV()
{
    RwRaster *raster = GetGalleryRaster();
    RwInt32 width, colorFormat, depthFormat;
    // The retail setup queries the gallery and depth raster formats before reserving the scanline packet (0x0051896C).
    GetRasterGsBufferInfo(raster, &width, &colorFormat);
    GetZBufferGsBufferInfo(&depthFormat);
    GetRasterGsBufferInfo(raster, &width, &colorFormat);

    const RwInt32 lineHeight = 2;
    const RwInt32 numLines = DEFAULT_SCREEN_HEIGHT / (lineHeight * 2);
    const RwInt32 registerCount = 8 + 4 * numLines;
    RwInt32 y = 0;
    if (!_rwDMAOpenVIFPkt(0x80000000u, registerCount + 1))
        return;

    RwUInt128 *packet = _rwDMAPktPtr;
    RwUInt128 word;
    MAKE128(word, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(registerCount, 1, 0, 0, SCE_GIF_PACKED, 1));
    *packet++ = word;
    gPostEffectRegisterCount = 0;

    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ZBUF_1, skyZbuf_1 | (RwUInt64(1) << 32));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYOFFSET_1, SCE_GS_SET_XYOFFSET(0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PABE, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_COLCLAMP, 1);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEXFLUSH, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 1, 2, 1, (m_CCTVcol.alpha >> 1)));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 1, 0, 0));

    for (RwInt32 line = 0; line < numLines; line++)
    {
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ,
                                    SCE_GS_SET_RGBAQ(m_CCTVcol.red, m_CCTVcol.green, m_CCTVcol.blue, 255, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, y * 16, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ,
                                    SCE_GS_SET_RGBAQ(m_CCTVcol.red, m_CCTVcol.green, m_CCTVcol.blue, 255, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(DEFAULT_SCREEN_WIDTH * 16, (y + lineHeight) * 16, 0));
        y += lineHeight * 2;
    }
    _rwDMAPktPtr = packet;
}

void CPostEffects::Fog()
{
    RwRaster *pRaster = RwTextureGetRaster(CClouds::ms_vc.pTexture[CClouds::V_CLOUD_TEXTURE_1]);

    ImmediateModeRenderStatesStore();
    ImmediateModeRenderStatesSet();
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

    float cx = SCREEN_WIDTH * 0.5f;
    float cy = SCREEN_HEIGHT * 0.5f;
    float sx = SCREEN_WIDTH / 1.5f;
    float sy = SCREEN_HEIGHT / 1.5f;
    float fAlpha = 11.0f;
    // TODO(#325) Magnitude uses the existing PS2 square-root primitive.
    float fSpeed = FindPlayerSpeed().Magnitude();
    float fFadeSpeed = CTimer::GetTimeStep() / 4.0f;
    float fMaxMoveRadius = 160.0f;

    if (fSpeed > 0.06f)
    {
        gfFogRadius += fFadeSpeed;
        if (gfFogRadius > fMaxMoveRadius)
            gfFogRadius = fMaxMoveRadius;
    }
    else
    {
        gfFogRadius -= fFadeSpeed;
        if (gfFogRadius < 0.0f)
            gfFogRadius = 0.0f;
    }

    Int32 alpha = fAlpha;
    Int32 r = CTimeCycle::GetFogRed(), g = CTimeCycle::GetFogGreen(), b = CTimeCycle::GetFogBlue();
    Int32 fxLoop = 10;

    for (Int32 i = 0; i < fxLoop; i++)
    {
        float radX = cx * 0.5f + gfFogRadius;
        float radY = cy * 0.5f + gfFogRadius;
        float offset = i * 36.0f;
        float x = cx + radX * CMaths::Cos(PI * (gfFogAngle + offset) / 180.0f);
        float y = cy + radY * CMaths::Sin(PI * (gfFogAngle + offset) / 180.0f);
        DrawQuad(x - sx * 0.5f, y - sy * 0.5f, sx, sy, r, g, b, alpha, pRaster);
    }

    for (Int32 i = 0; i < fxLoop; i++)
    {
        float radX = cx * 0.7f + gfFogRadius;
        float radY = cy * 0.7f + gfFogRadius;
        float offset = i * 36.0f;
        float x = cx + radX * CMaths::Cos(PI * -(gfFogAngle + offset) / 180.0f);
        float y = cy + radY * CMaths::Sin(PI * -(gfFogAngle + offset) / 180.0f);
        DrawQuad(x - sx * 0.5f, y - sy * 0.5f, sx, sy, r, g, b, alpha, pRaster);
    }

    gfFogAngle += CTimer::GetTimeStep() / 6.0f;

    ImmediateModeRenderStatesReStore();
}

// The PS2's speed blur: the gallery copied into the depth buffer, then drawn back over itself fxLoop times at
// m_SpeedFXAlpha, its UVs pushed out by shift a pass and shaken by speedFXShake, as 20 32-pixel-wide sprites (one
// screen-wide sprite when looking left or right)
void CPostEffects::SpeedFX(float speed)
{
    bool bDrawFXAsStrips = true;
    bool bLeftView = false;
    bool bRightView = false;
    if (TheCamera.Cams[TheCamera.ActiveCam].DirectionWasLooking == LOOKING_LEFT)
    {
        bLeftView = true;
        bDrawFXAsStrips = false;
    }
    if (TheCamera.Cams[TheCamera.ActiveCam].DirectionWasLooking == LOOKING_RIGHT)
    {
        bDrawFXAsStrips = false;
        bRightView = true;
    }

    RwUInt32 stripWidth = DEFAULT_SCREEN_WIDTH;
    Int32 numStrips = 1;
    if (bDrawFXAsStrips)
    {
        stripWidth = 32;
        numStrips = DEFAULT_SCREEN_WIDTH / 32;
    }

    Int32 fxLoop = 0, shift = 0, speedFXShake = 0;
    for (int i = NUM_FX_SPEED_VARS - 1; i >= 0; i--)
    {
        if (speed >= FX_SPEED_VARS[i].fSpeedThreshHold)
        {
            fxLoop = FX_SPEED_VARS[i].nLoops;
            shift = FX_SPEED_VARS[i].nShift;
            speedFXShake = FX_SPEED_VARS[i].nShake;
            break;
        }
    }

    if (bLeftView || bRightView)
    {
        shift = shift / 2;
        speedFXShake = 0;
    }

    if (fxLoop <= 0)
        return;

    RwInt32 width, format, depthFormat;
    RwRaster *pRaster = GetGalleryRaster();
    const RwInt32 basePointer = GetRasterGsBufferInfo(pRaster, &width, &format);
    const RwInt32 depthBasePointer = GetZBufferGsBufferInfo(&depthFormat);
    const RwInt32 basePointer2 = GetRasterGsBufferInfo(pRaster, &width, &format);
    const RwUInt32 registerCount = numStrips * (fxLoop * 4) + 20;
    if (!_rwDMAOpenVIFPkt(0x80000000u, registerCount + 1))
        return;

    RwUInt128 *packet = _rwDMAPktPtr;
    RwUInt128 word;
    MAKE128(word, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(registerCount, 1, 0, 0, SCE_GIF_PACKED, 1));
    *packet++ = word;
    gPostEffectRegisterCount = 0;

    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ZBUF_1, skyZbuf_1 | (RwUInt64(1) << 32));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYOFFSET_1, SCE_GS_SET_XYOFFSET(0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PABE, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_COLCLAMP, 1);

    // the gallery into the depth buffer
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1,
                                SCE_GS_SET_FRAME(depthBasePointer >> 5, width >> 6, format, 0xFF000000));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEXFLUSH, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(basePointer2, width >> 6, format, 10, 10, 0, 1, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(8, 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(width * 16 + 8, DEFAULT_SCREEN_HEIGHT * 16 + 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2,
                                SCE_GS_SET_XYZ((DEFAULT_SCREEN_WIDTH + 1) * 16, (DEFAULT_SCREEN_HEIGHT + 1) * 16, 0));

    // and back over the gallery, blurred
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1, SCE_GS_SET_FRAME(basePointer >> 5, width >> 6, format, 0xFF000000));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEXFLUSH, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(depthBasePointer, width >> 6, format, 10, 10, 0, 1, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 1, 2, 1, m_SpeedFXAlpha >> 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0));

    Int32 sizeU = DEFAULT_SCREEN_WIDTH;
    Int32 sizeX = DEFAULT_SCREEN_WIDTH;
    Int32 fv1uShift = shift;
    Int32 fv2uShift = shift;
    Int32 fv1vShift = shift;
    Int32 fv2vShift = shift;
    for (Int32 i = 0; i < fxLoop; i++)
    {
        Int32 fU1Rand = 0;
        Int32 fV1Rand = 0;
        Int32 fU2Rand = 0;
        Int32 fV2Rand = 0;
        if (speedFXShake > 0)
        {
            fU1Rand = CGeneral::GetRandomNumberInRange(-speedFXShake, speedFXShake);
            fV1Rand = CGeneral::GetRandomNumberInRange(-speedFXShake, speedFXShake);
            fU2Rand = CGeneral::GetRandomNumberInRange(-speedFXShake, speedFXShake);
            fV2Rand = CGeneral::GetRandomNumberInRange(-speedFXShake, speedFXShake);
        }
        if (bLeftView)
        {
            fv1uShift = 0;
            fU1Rand = 0;
            fU2Rand = 0;
            fv1vShift = 0;
            fV1Rand = 0;
            fv2vShift = 0;
            fV2Rand = 0;
        }
        if (bRightView)
        {
            fU1Rand = 0;
            fv2uShift = 0;
            fU2Rand = 0;
            fv1vShift = 0;
            fV1Rand = 0;
            fv2vShift = 0;
            fV2Rand = 0;
        }

        if (!bDrawFXAsStrips)
        {
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV,
                                        SCE_GS_SET_UV((fU1Rand + fv1uShift) * 16 + 8, (fV1Rand + fv1vShift) * 16 + 8));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV,
                                        SCE_GS_SET_UV((fU2Rand + (sizeU - fv2uShift)) * 16 + 8,
                                                      (fV2Rand + (DEFAULT_SCREEN_HEIGHT - fv2vShift)) * 16 + 8));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2,
                                        SCE_GS_SET_XYZ(sizeX * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
        }
        else
        {
            Int32 x = 0;
            sizeU = stripWidth;
            sizeX = stripWidth;
            for (Int32 j = 0; j < numStrips; j++)
            {
                if (j == 0)
                {
                    Int32 u1 = fU1Rand;
                    if (u1 < 0)
                        u1 = 0;
                    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV,
                                                SCE_GS_SET_UV((x + u1) * 16 + 8, (fV1Rand + fv1vShift) * 16 + 8));
                    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(x * 16, 0, 0));
                    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV,
                                                SCE_GS_SET_UV((fU2Rand + (x + sizeU)) * 16 + 8,
                                                              (fV2Rand + (DEFAULT_SCREEN_HEIGHT - fv2vShift)) * 16 + 8));
                    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2,
                                                SCE_GS_SET_XYZ((x + sizeX) * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
                }
                else if (j == numStrips - 1)
                {
                    Int32 u2 = fU2Rand;
                    if (u2 > 0)
                        u2 = 0;
                    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV,
                                                SCE_GS_SET_UV((x + fU1Rand) * 16 + 8, (fV1Rand + fv1vShift) * 16 + 8));
                    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(x * 16, 0, 0));
                    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV,
                                                SCE_GS_SET_UV((u2 + (x + sizeU)) * 16 + 8,
                                                              (fV2Rand + (DEFAULT_SCREEN_HEIGHT - fv2vShift)) * 16 + 8));
                    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2,
                                                SCE_GS_SET_XYZ((x + sizeX) * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
                }
                else
                {
                    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV,
                                                SCE_GS_SET_UV((fU1Rand + x) * 16 + 8, (fV1Rand + fv1vShift) * 16 + 8));
                    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(x * 16, 0, 0));
                    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV,
                                                SCE_GS_SET_UV((fU2Rand + (x + sizeU)) * 16 + 8,
                                                              (fV2Rand + (DEFAULT_SCREEN_HEIGHT - fv2vShift)) * 16 + 8));
                    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2,
                                                SCE_GS_SET_XYZ((x + sizeX) * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
                }
                x += stripWidth;
            }
        }
        fv1uShift += shift;
        fv1vShift += shift;
        fv2uShift += shift;
        fv2vShift += shift;
    }
    _rwDMAPktPtr = packet;
}

void CPostEffects::FilterFX_StoreAndSetDayNightBalance()
{
    if (!m_bInCutscene)
    {
        fDayNightBalanceParamOld = cbrGetDayNightBalanceParam();
        cbrSetDayNightBalanceParam(m_VisionFXDayNightBalance);
    }
}

void CPostEffects::FilterFX_RestoreDayNightBalance()
{
    if (!m_bInCutscene)
        cbrSetDayNightBalanceParam(fDayNightBalanceParamOld);
}

bool CPostEffects::IsVisionFXActive()
{
    if (m_bInCutscene)
        return false;
    if (m_bNightVision || m_bInfraredVision)
        return true;
    return false;
}

void CPostEffects::SetFilterMainColour(RwRaster *pRaster, RwRGBA colour)
{
    RwInt32 width, format;
    const RwUInt32 basePointer = GetRasterGsBufferInfo(pRaster, &width, &format);
    const RwInt32 registerCount = 12;
    if (_rwDMAOpenVIFPkt(0x80000000u, registerCount + 1))
    {
        RwUInt128 *packet = _rwDMAPktPtr;
        RwUInt128 word;
        MAKE128(word, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(registerCount, 1, 0, 0, SCE_GIF_PACKED, 1));
        *packet++ = word;
        gPostEffectRegisterCount = 0;

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ZBUF_1, skyZbuf_1 | (RwUInt64(1) << 32));

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYOFFSET_1, SCE_GS_SET_XYOFFSET(0, 0));

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PABE, 0);

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 0, 1, 0));

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                    SCE_GS_SET_TEX0(basePointer, width >> 6, format, 10, 10, 1, 0, 0, 0, 0, 0, 1));

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(colour.red, colour.green, colour.blue, colour.alpha, 0));

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(8, 8));

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(width * 16 + 8, DEFAULT_SCREEN_HEIGHT * 16 + 8));

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(width * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
        _rwDMAPktPtr = packet;
    }
}

#undef APPEND_POST_EFFECT_REGISTER


#define APPEND_POST_EFFECT_REGISTER(packet, address, value) \
    do \
    { \
        RwUInt128 packed; \
        MAKE128(packed, address, value); \
        *(packet)++ = packed; \
        ++gPostEffectRegisterCount; \
    } while (0)

// The PS2's colour filter, drawn into the gallery raster in 32-pixel-wide sprites, 20 across the screen: the gallery
// copied into the depth buffer at half brightness, then copied back tinted by col1 (no alpha, the copy added to itself)
// and blended over with col2 through the colour offsets' UVs
void CPostEffects::ColourFilter(RwRGBA col1, RwRGBA col2)
{
    RwInt32 width, format, depthFormat;
    const RwUInt32 basePointer = GetRasterGsBufferInfo(GetGalleryRaster(), &width, &format);
    const RwUInt32 depthBasePointer = GetZBufferGsBufferInfo(&depthFormat);
    const RwInt32 numStrips = DEFAULT_SCREEN_WIDTH / 32;
    const RwUInt32 registerCount = 186 + (width >> 5) * 4;
    if (!_rwDMAOpenVIFPkt(0x80000000u, registerCount + 1))
        return;

    RwUInt128 *packet = _rwDMAPktPtr;
    RwUInt128 word;
    MAKE128(word, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(registerCount, 1, 0, 0, SCE_GIF_PACKED, 1));
    *packet++ = word;
    gPostEffectRegisterCount = 0;

    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ZBUF_1, skyZbuf_1 | (RwUInt64(1) << 32));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYOFFSET_1, SCE_GS_SET_XYOFFSET(0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PABE, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_SCISSOR_1, SCE_GS_SET_SCISSOR(0, width - 1, 0, DEFAULT_SCREEN_HEIGHT - 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_COLCLAMP, 1);
    // a clamp setting sent to register 1 (RGBAQ), as the game has it (0x0051A280): the RGBAQ below overrides it
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_CLAMP(2, 2, 0, width - 1, 0, DEFAULT_SCREEN_HEIGHT - 1));

    // the gallery into the depth buffer, at half brightness
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1,
                                SCE_GS_SET_FRAME(depthBasePointer >> 5, width >> 6, depthFormat, 0xFF000000));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(basePointer, width >> 6, format, 10, 10, 0, 1, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 2, 2, 0x80));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(127, 127, 127, 0, 0));
    for (RwInt32 i = 0; i < numStrips; i++)
    {
        RwInt32 x = i * 32;
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(x * 16 + 8, 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(x * 16, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV((i + 1) * 32 * 16 + 8, DEFAULT_SCREEN_HEIGHT * 16 + 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ((i + 1) * 32 * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
    }

    // back into the gallery, tinted by col1
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1, SCE_GS_SET_FRAME(basePointer >> 5, width >> 6, format, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(depthBasePointer, width >> 6, depthFormat, 10, 10, 0, 0, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 2, 2, 0x80));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(col1.red, col1.green, col1.blue, 0, 0));
    for (RwInt32 i = 0; i < numStrips; i++)
    {
        RwInt32 x = i * 32;
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(x * 16 + 8, 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(x * 16, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV((i + 1) * 32 * 16 + 8, DEFAULT_SCREEN_HEIGHT * 16 + 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ((i + 1) * 32 * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
    }

    // and blended over with col2, through the offsets
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1, SCE_GS_SET_FRAME(basePointer >> 5, width >> 6, format, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(depthBasePointer, width >> 6, depthFormat, 10, 10, 0, 0, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 2, 1, col2.alpha));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(col2.red, col2.green, col2.blue, 0, 0));
    const RwInt32 numColumns = width >> 5;
    for (RwInt32 i = 0; i < numColumns; i++)
    {
        RwInt32 x = i * 32;
        float left = (float)i / numColumns;
        float right = (float)(i + 1) / numColumns;
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV,
                                    SCE_GS_SET_UV(x * 16 + 8 + (m_colourLeftUOffset * (1.0f - left) + m_colourRightUOffset * left),
                                                  m_colourTopVOffset + 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(x * 16, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV,
                                    SCE_GS_SET_UV((i + 1) * 32 * 16 + 8 + (m_colourLeftUOffset * (1.0f - right) + m_colourRightUOffset * right),
                                                  m_colourBottomVOffset + DEFAULT_SCREEN_HEIGHT * 16 + 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ((i + 1) * 32 * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
    }

    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, 0);
    _rwDMAPktPtr = packet;
}

// The PS2's grain: when update is set, VU0's random number generator fills the grain raster's alpha with noise (masked
// by strengthMask), then the raster is tiled over the gallery raster as one sprite, its colour kept and its alpha the
// noise's
void CPostEffects::Grain(int32 strengthMask, bool update)
{
    RwInt32 width, format;
    const RwUInt32 basePointer = GetRasterGsBufferInfo(GetGalleryRaster(), &width, &format);

    if (update)
    {
        RwUInt8 *pPixels = RwRasterLock(m_pGrainRaster, 0, rwRASTERLOCKWRITE);
        u_long128 seed = rand();
        u_long128 *pSeed = &seed;
        // The noise is written in assembly, as the original's is: its loop counts with addi, which neither compiler
        // emits (0x0051A978)
        asm volatile
        {
            lqc2 vf1, 0(pSeed)
            vrinit R, vf1x
            vrget.x vf1, R
        }
        RwInt32 count = GRAIN_RASTER_SIZE * GRAIN_RASTER_SIZE;
        RwUInt8 **ppPixels = &pPixels;
        int32 *pMask = &strengthMask;
        RwInt32 *pCount = &count;
        asm volatile
        {
            lw t0, 0(ppPixels)
            lb t1, 0(pMask)
            lw t2, 0(pCount)
        loop:
            vrnext.x vf1, R
            qmfc2.ni t3, vf1
            and t3, t3, t1
            sb t3, 3(t0)
            addi t0, t0, 4
            addi t2, t2, -1
            bnez t2, loop
        }
        RwRasterUnlock(m_pGrainRaster);
    }

    skyTexCacheRasterLock(m_pGrainRaster, TRUE);
    const RwInt32 grainBasePointer = GetRasterTex0BasePointer(m_pGrainRaster);
    const RwInt32 registerCount = 14;
    if (_rwDMAOpenVIFPkt(0x80000000u, registerCount + 1))
    {
        RwUInt128 *packet = _rwDMAPktPtr;
        RwUInt128 word;
        MAKE128(word, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(registerCount, 1, 0, 0, SCE_GIF_PACKED, 1));
        *packet++ = word;
        gPostEffectRegisterCount = 0;

        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ZBUF_1, skyZbuf_1 | (RwUInt64(1) << 32));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYOFFSET_1, SCE_GS_SET_XYOFFSET(0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PABE, 0);
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1, SCE_GS_SET_FRAME(basePointer >> 5, width >> 6, format, 0xFF000000));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                    SCE_GS_SET_TEX0(grainBasePointer, 1, format, 6, 6, 1, 1, 0, 0, 0, 0, 1));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_CLAMP_1, SCE_GS_SET_CLAMP(0, 0, 0, 0, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(1, 2, 0, 1, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(8, 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV((width >> 1) * 16 + 8, DEFAULT_SCREEN_HEIGHT * 16 + 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(width * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
        _rwDMAPktPtr = packet;
        skyTexCacheRasterLock(m_pGrainRaster, FALSE);
    }
}

// The PS2's ripple: the gallery copied into the depth buffer at half brightness in 32-pixel-wide sprites, then drawn
// back as a triangle strip of rows yoffset apart, each row's U shifted by a sine wave, blended in by strength.
void CPostEffects::UnderWaterRipple(RwRGBA col, float xoffset, float yoffset, int32 strength, float speed, float freq)
{
    RwInt32 width, format, depthFormat;
    const RwInt32 basePointer = GetRasterGsBufferInfo(GetGalleryRaster(), &width, &format);
    const RwUInt32 depthBasePointer = GetZBufferGsBufferInfo(&depthFormat);
    const RwInt32 rowHeight = yoffset;
    const RwUInt32 registerCount = (width >> 5) * 4 + 20 + (DEFAULT_SCREEN_HEIGHT / rowHeight + 1) * 4;

    if (!_rwDMAOpenVIFPkt(0x80000000u, registerCount + 1))
        return;

    RwUInt128 *packet = _rwDMAPktPtr;
    RwUInt128 word;
    MAKE128(word, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(registerCount, 1, 0, 0, SCE_GIF_PACKED, 1));
    *packet++ = word;
    gPostEffectRegisterCount = 0;

    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ZBUF_1, skyZbuf_1 | (RwUInt64(1) << 32));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYOFFSET_1, SCE_GS_SET_XYOFFSET(0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PABE, 0);

    // the gallery into the depth buffer, at half brightness
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1,
                                SCE_GS_SET_FRAME(depthBasePointer >> 5, width >> 6, depthFormat, 0xFF000000));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(basePointer, width >> 6, format, 10, 10, 0, 1, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 2, 2, 0x80));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(127, 127, 127, 0, 0));
    const RwInt32 numStrips = width >> 5;
    for (RwInt32 i = 0; i < numStrips; i++)
    {
        RwInt32 x = i * 32;
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(x * 16, 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(x * 16, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV((i + 1) * 32 * 16, DEFAULT_SCREEN_HEIGHT * 16));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ((i + 1) * 32 * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
    }

    // and back into the gallery, rippled
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1, SCE_GS_SET_FRAME(basePointer >> 5, width >> 6, format, 0xFF000000));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(depthBasePointer, width >> 6, depthFormat, 10, 10, 0, 0, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(4, 0, 1, 0, 1, 0, 1, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 2, 0, strength >> 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(col.red, col.green, col.blue, strength, 0));

    RwInt32 y;
    RwInt32 screenY = 0;
    float xofs;
    for (y = 0; y < DEFAULT_SCREEN_HEIGHT; y += yoffset, screenY += (RwInt32)yoffset)
    {
        xofs = xoffset * CMaths::Sin(y * freq + speed * CTimer::GetTimeInMilliseconds());
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV((RwInt32)(xoffset + xofs) * 16 + 8, screenY * 16 + 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, screenY * 16, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV((RwInt32)(width + xofs - xoffset) * 16 + 8, screenY * 16 + 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(width * 16, screenY * 16, 0));
    }

    // the last row's offset isn't scaled by xoffset, as on the PC
    xofs = CMaths::Sin(y * freq + speed * CTimer::GetTimeInMilliseconds());
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV((RwInt32)(xoffset + xofs) * 16 + 8, y * 16 + 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, y * 16, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV((RwInt32)(width + xofs - xoffset) * 16 + 8, y * 16 + 8));
    // TODO(#1586): the `(long)` steers the register numbering: the last row's V and Y shifts take each other's
    // registers without it. Both are first-sweep values, so the game's V shift was numbered after its Y shift. Written
    // the same in both XYZ2s, the Y shift becomes an optimiser temporary, made after the V shift's (IRO_CommonSubs
    // remakes it on its second pass). With the cast the two trees differ, so the optimiser doesn't share them. The
    // first XYZ2's shift then goes straight into its pcpyld operand temporary, which is numbered ahead of the V shift,
    // and the back end's local CSE merges the second one into it. The original's form isn't known
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(width * 16, (long)(y * 16), 0));
    _rwDMAPktPtr = packet;
}

// The PS2's fog override (0x0051B400, name invented): Render calls it with gPostEffectFogShade while
// gUsePostEffectFogOverride is set. The depth buffer is drawn over the gallery through 16-bit views, the gallery copied
// into the depth buffer at half size and scaled back over itself, then strips of it, dropping at random speeds and
// swaying sideways, are blended in from the sides inwards, each fainter than the last, and the screen is faded by
// shade. Matched 2026-12-22 by three things the game's registers showed: drop is the counter of every loop over the
// drops, the zeroing one included (IRO_SplitLifetimes keeps that first web as drop and gives the later two webs
// numbers above the strength-reduced offset, so the drops' loop pops the counter first: s0, s1), the grey is worked
// out by `grey *= 0.1f` (the game's `mul.s` takes the shade first, which the op-assignment keeps; it also gives
// fadeShade two more references, 7, so when simplify sticks at the strips halfWidth is the cheapest per neighbour
// (27 / 54) and fadeShade stays for the last sweep: halfWidth t9, fadeShade s3, numDrops s5, tools/mwcc-regalloc.py
// --explain), and the strip's right edge is written out in its XYZ2 (`width - x` then hoisted after
// the first UV's x * 16 + 8, as in the game's preheader at 0x0051C34C)
static RwInt32 *gpFogOverrideStripY;  // real name unknown: each strip's drop, counting down from 72
static RwInt32 *gpFogOverrideStripX;  // real name unknown: each strip's random narrowing
static RwInt32 gFogOverrideFlicker;  // real name unknown: set here, read nowhere
RwInt16 gPostEffectRegisterCount;  // declared with the packet macro above; the file's last .sbss variable
static float gfFogOverrideShift = 3.0f;  // real name unknown: the strips' sideways sway, between -3 and 4
static float gfFogOverrideShiftSpeed = 0.1f;  // real name unknown

void RenderFogOverride(RwInt32 shade)
{
    RwInt32 drop;  // declared here, not in its loop: that numbers it with the function's locals (0x0051BEF0 on)
    // TODO(#1566): the PS2 copies shade before the first call (0x0051B428) and decrements the copy after the second
    // (0x0051B45C), keeping shade itself for the strips; only a copy declared first and pre-decremented into fade gives
    // that: `fade = shade - 1` has no copy, and a plain `fadeShade--;` is moved down to fade's uses at the end
    RwInt32 fadeShade = shade;
    RwInt32 width, format, depthFormat;
    const RwInt32 basePointer = GetRasterGsBufferInfo(GetGalleryRaster(), &width, &format);
    const RwUInt32 depthBasePointer = GetZBufferGsBufferInfo(&depthFormat);
    const RwInt32 fade = --fadeShade;
    const RwInt32 numStrips = (width / 2 - 32) / 128 + 1;
    const RwUInt32 registerCount = (width >> 4) * 4 + 62 + numStrips * 37;
    if (!_rwDMAOpenVIFPkt(0x80000000u, registerCount + 1))
        return;

    RwUInt128 *packet = _rwDMAPktPtr;
    RwUInt128 word;
    MAKE128(word, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(registerCount, 1, 0, 0, SCE_GIF_PACKED, 1));
    *packet++ = word;
    gPostEffectRegisterCount = 0;

    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ZBUF_1, skyZbuf_1 | (RwUInt64(1) << 32));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYOFFSET_1, SCE_GS_SET_XYOFFSET(0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PABE, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_SCISSOR_1, SCE_GS_SET_SCISSOR(0, width - 1, 0, DEFAULT_SCREEN_HEIGHT - 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_COLCLAMP, 1);

    // the depth buffer, read as PSMZ16S, over the gallery written as PSMCT16S (FBMSK 0x3FFF), in 16-pixel columns
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1, SCE_GS_SET_FRAME(basePointer >> 5, width >> 6, 10 /* PSMCT16S */, 0x3FFF));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEXFLUSH, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_SCISSOR_1, SCE_GS_SET_SCISSOR(0, width - 1, 0, DEFAULT_SCREEN_HEIGHT * 2 - 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEXA, SCE_GS_SET_TEXA(0, 0, 0x80));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(depthBasePointer, width >> 6, 58 /* PSMZ16S */, 10, 10, 1, 1, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 2, 2, 0x40));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0));
    const RwInt32 numColumns = width >> 4;
    for (RwInt32 i = 0; i < numColumns; i++)
    {
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(i * 16 * 16 + 8, 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(i * 16 * 16 + 8 * 16, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(i * 16 * 16 + 8 * 16 + 8, DEFAULT_SCREEN_HEIGHT * 2 * 16 + 8));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(i * 16 * 16 + 16 * 16, DEFAULT_SCREEN_HEIGHT * 2 * 16, 0));
    }

    // the gallery into the depth buffer, at half size
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_SCISSOR_1, SCE_GS_SET_SCISSOR(0, width - 1, 0, DEFAULT_SCREEN_HEIGHT - 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1,
                                SCE_GS_SET_FRAME(depthBasePointer >> 5, width >> 6, format, 0xFF000000));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEXFLUSH, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(basePointer, width >> 6, format, 10, 10, 0, 1, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(8, 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(width * 16 + 8, DEFAULT_SCREEN_HEIGHT * 16 + 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(width / 2 * 16, DEFAULT_SCREEN_HEIGHT / 2 * 16, 0));

    // back into the gallery, scaled up again over it: shifted a pixel down and right, then a pixel up and left
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1, SCE_GS_SET_FRAME(basePointer >> 5, width >> 6, format, 0xFF000000));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEXFLUSH, 0);
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(depthBasePointer, width >> 6, format, 10, 10, 1, 1, 0, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(1, 0, 1, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 1, 0, 1, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(1 * 16 + 8, 1 * 16 + 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(2 * 16, 2 * 16, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(width / 2 * 16 + 8, DEFAULT_SCREEN_HEIGHT / 2 * 16 + 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ((width + 1) * 16 + 16, (DEFAULT_SCREEN_HEIGHT + 2) * 16, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(1 * 16 + 8, 1 * 16 + 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(width / 2 * 16 + 8, DEFAULT_SCREEN_HEIGHT / 2 * 16 + 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(width * 16 - 16, (DEFAULT_SCREEN_HEIGHT - 1) * 16, 0));

    // a dim grey blended over the gallery, then the gallery modulated by itself
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_FRAME_1, SCE_GS_SET_FRAME(basePointer >> 5, width >> 6, format, 0xFF000000));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 1, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(1, 0, 2, 2, 0x20));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(16, 16, 16, 32, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(8, 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(width * 16 + 8, DEFAULT_SCREEN_HEIGHT * 16 + 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(width * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 1, 0, 1, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(basePointer, width >> 6, format, 10, 10, 1, 0, 0, 0, 0, 0, 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(255, 255, 255, 128, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(8, 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(width * 16 + 8, DEFAULT_SCREEN_HEIGHT * 16 + 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(width * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
    const RwInt32 numDrops = width / 32 / 2 + 1;
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX0_1,
                                SCE_GS_SET_TEX0(basePointer, width >> 6, format, 10, 10, 1, 0, 0, 0, 0, 0, 1));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0));

    gfFogOverrideShift += gfFogOverrideShiftSpeed;
    if (gfFogOverrideShift > 4.0f || gfFogOverrideShift < -3.0f)
        gfFogOverrideShiftSpeed = -gfFogOverrideShiftSpeed;

    if (gpFogOverrideStripY == NULL)
    {
        gpFogOverrideStripY = new RwInt32[numDrops];
        gpFogOverrideStripX = new RwInt32[numDrops];
        for (drop = 0; drop < numDrops; drop++)
        {
            gpFogOverrideStripY[drop] = 0;
            gpFogOverrideStripX[drop] = 0;
        }
    }

    for (drop = 0; drop < numDrops; drop++)
    {
        gpFogOverrideStripY[drop] -= rand() & 11;
        if (gpFogOverrideStripY[drop] < 0)
        {
            gpFogOverrideStripY[drop] = 72;
            gpFogOverrideStripX[drop] = rand() & 10;
            if (drop == 0)
                gFogOverrideFlicker = (gFogOverrideFlicker & 1) + (rand() & 1);
        }
    }

    // the strips, from the sides in, each darker than the last, counted by drop again: the game keeps a counter going
    // next to the strips' pointers (0x0051BF7C, 0x0051C18C), which a strip index of its own doesn't leave
    drop = 0;
    RwInt32 halfWidth = width / 2;
    for (RwInt32 x = 32; x < halfWidth; x += 128)
    {
        shade = MIN(MAX(64, shade - 48), 255);
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(4, 0, 1, 0, 1, 0, 1, 0, 0));
        APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 2, 0, shade >> 1));
        for (RwInt32 y = 0; y < DEFAULT_SCREEN_HEIGHT; y += 72)
        {
            // the strip's row: y / 72, strength-reduced into the counter the game starts in the preheader (0x0051C338)
            RwInt32 row = y / 72;
            RwInt32 shift;
            if ((row & 1) == 0)
                shift = -gfFogOverrideShift;
            else
                shift = (row & 1) * gfFogOverrideShift;
            // TODO(#1569): the game keeps the if/else above as statements, its else arm a padded label (0x0051C040).
            // Metrowerks' IR optimiser (RebuildCondExpressions) turns it into `shift = cond ? a : b`, which has no
            // label and so no padding, unless some use of shift is the right side of an op-assignment, as left's is;
            // the original's form for that isn't known
            RwInt32 left = x;
            left -= shift;
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(100, 100, 100, shade, 0));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(x * 16 + 8, (y + gpFogOverrideStripY[drop]) * 16 + 8));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2,
                                        SCE_GS_SET_XYZ((left + 1) * 16, (y + gpFogOverrideStripY[drop]) * 16, 0x1000));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV,
                                        SCE_GS_SET_UV((width - x - gpFogOverrideStripX[drop]) * 16 + 8,
                                                      (y + gpFogOverrideStripY[drop]) * 16 + 8));
            APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2,
                                        SCE_GS_SET_XYZ((width - x - shift + 1 - gpFogOverrideStripX[drop]) * 16,
                                                       (y + gpFogOverrideStripY[drop]) * 16, 0x1000));
        }
        drop++;
    }

    // and the screen faded by shade
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 0, 0, 1, 0, 0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 2, 2, 1, fade));
    RwInt32 grey = fade;
    grey *= 0.1f;
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(grey, grey, grey, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(8, 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_UV, SCE_GS_SET_UV(width * 16 + 8, DEFAULT_SCREEN_HEIGHT * 16 + 8));
    APPEND_POST_EFFECT_REGISTER(packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ(width * 16, DEFAULT_SCREEN_HEIGHT * 16, 0));
    _rwDMAPktPtr = packet;
}

#undef APPEND_POST_EFFECT_REGISTER

void CPostEffects::UnderWaterRippleFadeToFX()
{
}
