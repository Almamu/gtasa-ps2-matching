// The vehicle and building PS2 pipelines' shared GS state code (508da0-509100), the file after
// CustomCarEnvMapPipeline.cpp's: the skinned vehicle's clip mode (CarFXRenderer.cpp's atomic setup), the
// environment-map post-mesh's GS state restore, the vehicle bridge's texture state, and the retail named mesh
// instance callback. (name invented)
#include <rwcore.h>
#include <rpworld.h>
#include <rpskin.h>
#include <rphanim.h>
#include <eekernel.h>
#include <eestruct.h>
#include "../RwStuff/PS2GSState.h"

struct rwPS2AllPipeData;

extern "C" RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwInt32 count);
extern RwUInt128 *_rwDMAPktPtr;
extern long skyFogcol;
extern long skyAlpha_1;
// the GS state the environment-map bridges keep (CustomCarEnvMapPipeline.cpp's, BuildingEnvMapPipelinePS2.cpp's)
extern long gEnvMapSavedTest1;
extern long gEnvMapSavedAlpha1;
extern long gEnvMapSavedFogCol;

// The Sky camera plugin is registered at 0x0035B068. Its six clipping planes start at 0x60.
struct PS2CameraExtension
{
    RwUInt8 reserved0[0x60];
    RwFrustumPlane frustumPlanes[6];
};

extern RwInt32 skyCameraExt;

enum
{
    rpATOMICPRIVATEWORLDBOUNDDIRTY = 1,
    PS2_ATOMIC_CLIP = 1,
    PS2_ATOMIC_NO_CLIP = 2,
};

// The skinned vehicle setup refreshes its world sphere before selecting its VU clip mode (0x00510110).
// The function name is inferred.
void SetSkinnedAtomicClipMode(RpAtomic *atomic, RwInt32 *clipMode)
{
    *clipMode = PS2_ATOMIC_NO_CLIP;

    const RwMatrix *matrices = RpHAnimHierarchyGetMatrixArray(RpSkinAtomicGetHAnimHierarchy(atomic));
    atomic->worldBoundingSphere.center = matrices[0].pos;
    atomic->worldBoundingSphere.radius = atomic->boundingSphere.radius;

    const RwMatrix *ltm = RwFrameGetLTM(RpAtomicGetFrame(atomic));
    RwV3d localCenter;
    RwV3dTransformVector(&localCenter, &atomic->boundingSphere.center, ltm);
    RwV3dAdd(&atomic->worldBoundingSphere.center, &atomic->worldBoundingSphere.center, &localCenter);
    rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) & ~rpATOMICPRIVATEWORLDBOUNDDIRTY);

    const RwSphere *sphere = &atomic->worldBoundingSphere;
    const PS2CameraExtension *extension = reinterpret_cast<const PS2CameraExtension *>(
        static_cast<const RwUInt8 *>(RWSRCGLOBAL(curCamera)) + skyCameraExt);
    const RwFrustumPlane *plane = extension->frustumPlanes;
    const RwV3d &center = sphere->center;
    RwInt32 planesLeft = sizeof(extension->frustumPlanes) / sizeof(*plane);
    while (planesLeft--)
    {
        RwReal distance = RwV3dDotProduct(&center, &plane->plane.normal);
        distance -= plane->plane.distance;
        if (distance > -sphere->radius)
        {
            *clipMode = PS2_ATOMIC_CLIP;
            break;
        }
        ++plane;
    }
}

// The environment-map post-mesh callbacks (VehicleEnvMapPostMesh, BuildingDNEnvMapPostMesh) put back the GS state
// their bridges saved: TEST_1, ALPHA_1 and FOGCOL, set in Sky's shadows and sent to the GS in one A+D packet.
// Name invented.
void RestoreEnvMapGSState()
{
    skyTest_1 = gEnvMapSavedTest1;
    skyAlpha_1 = gEnvMapSavedAlpha1;
    skyFogcol = gEnvMapSavedFogCol;

    const RwInt32 numRegs = 3;
    if (_rwDMAOpenVIFPkt(0x80000000u, numRegs + 1))
    {
        RwUInt128 *pDma = _rwDMAPktPtr;
        RwUInt128 ltmp;
        MAKE128(ltmp, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(numRegs, 1, 0, 0, SCE_GIF_PACKED, 1));
        *pDma++ = ltmp;
        MAKE128(ltmp, SCE_GS_ALPHA_1, skyAlpha_1);
        *pDma++ = ltmp;
        MAKE128(ltmp, SCE_GS_TEST_1, skyTest_1);
        *pDma++ = ltmp;
        MAKE128(ltmp, SCE_GS_FOGCOL, skyFogcol);
        *pDma++ = ltmp;
        _rwDMAPktPtr = pDma;
    }
}

extern "C" void _rpMeshPS2AllTex1FilterSetup(RwTextureFilterMode mode); // Updates the Sky TEX1 filter bits.

static const RwUInt32 SKY_RASTER_PIXEL_FORMAT_MASK = 0x0F00;
static const long GS_PRIM_TEXTURE_ENABLE = 0x10;
static const long GS_TEST_ALPHA_ENABLE = 0x01;
static const long GS_CLAMP_U = 0x01;
static const long GS_CLAMP_V = 0x04;

static inline RwRaster *GetVehicleTextureRaster(RwTexture *texture)
{
    RwRaster *raster = NULL;
    if (texture)
        raster = RwTextureGetRaster(texture);
    return raster;
}

static inline void SetVehicleTextureSampling(RwTexture *texture)
{
    if (texture)
    {
        _rpMeshPS2AllTex1FilterSetup(RwTextureGetFilterMode(texture));
        skyClamp_1 = 0;
        if (RwTextureGetAddressingU(texture) == rwTEXTUREADDRESSCLAMP)
            skyClamp_1 |= GS_CLAMP_U;
        if (RwTextureGetAddressingV(texture) == rwTEXTUREADDRESSCLAMP)
            skyClamp_1 |= GS_CLAMP_V;
    }
}

// The material bridge updates texture sampling and alpha test at 0x00500010. Name invented.
void SetVehiclePipelineTextureState(RwTexture *texture)
{
    if (texture)
    {
        RwRaster *raster = GetVehicleTextureRaster(texture);
        skyAlphaTex = FALSE;
        if (raster)
        {
            const RwUInt32 format = raster->cFormat & (SKY_RASTER_PIXEL_FORMAT_MASK >> 8);
            skyAlphaTex |= (format == (rwRASTERFORMAT1555 >> 8)) | (format == (rwRASTERFORMAT8888 >> 8));
        }
        if (raster)
            skyPrim_State |= GS_PRIM_TEXTURE_ENABLE;
        else
            skyPrim_State &= ~GS_PRIM_TEXTURE_ENABLE;
        SetVehicleTextureSampling(texture);
        if (skyAlphaTex)
            skyTest_1 |= GS_TEST_ALPHA_ENABLE;
        else
            skyTest_1 &= ~GS_TEST_ALPHA_ENABLE;
    }
}

// The retail callback for named mesh instancing returns FALSE at 0x005090C0.
extern "C" RwBool DebugPipelineMeshInstance(rwPS2AllPipeData *, const char *)
{
    return FALSE;
}
