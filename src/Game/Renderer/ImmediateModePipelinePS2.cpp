// The immediate mode 3D pipeline (3c6500-3c6800), which draws the water: its atomic setup and render function, with
// the material pipeline's VU program table, the mesh's material and the clusters ImmediateModePipelines_overlay.cpp
// (INIT.PM) creates its pipelines with, as SpritePipelinePS2.cpp has the sprite pipelines'. (name invented)
#include <rpworld.h>

#include "PS2Im3D.h"
#include "PS2Im3DAtomicSetup.h"
#include "../RwStuff/PS2MaterialPipeline.h"

extern const RwUInt32 vu_005CBD60[];

// the material pipeline's VU program table (32 slots, the first 16 the default program to begin with, which the init
// overlay's pipeline function sets) and the immediate-mode mesh's material (untextured white, alpha 254)
const RwUInt32 *gImmediateMode3DVU1Programs[32] = {
    vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60,
    vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60
};
RpMaterial gImmediateMode3DMeshMaterial = { NULL, { 255, 255, 255, 254 }, NULL, { 1.0f, 1.0f, 1.0f }, 1, 0 };

// The instancing callback consumes the same 96-byte packet for every water shape (0x003C5B40).
struct PS2WaterInstancePacket
{
    RwReal positionAndExtents[4];
    RwReal textureOriginAndStep[4];
    RwRGBA colour;
    RwUInt32 pad[3];
    RwReal baseHeights[4];
    RwReal smallWaveAmplitudes[4];
    RwReal largeWaveAmplitudes[4];
};

// the identity matrix PS2WaterRender draws with when given none (0x66C490, name invented)
static RwMatrix *gPS2WaterIdentityMatrix;
// the immediate mode pipelines (ImmediateModePipelines_overlay.cpp creates them)
RxPipeline *gImmediateMode3DMaterialPipeline;
RxPipeline *gImmediateMode3DAtomicPipeline;
// the next packet PS2WaterInstance (PS2WaterPacketBuffer.cpp) takes (0x66C49C, name invented)
const PS2WaterInstancePacket *gPS2WaterNextPacket;

enum PS2WaterShape
{
    WATER_SHAPE_FLAT_TRIANGLE = 1,
    WATER_SHAPE_DETAILED_TRIANGLE,
    WATER_SHAPE_FLAT_RECTANGLE,
    WATER_SHAPE_DETAILED_RECTANGLE
};

enum PS2WaterProgram
{
    WATER_FLAT_TRIANGLE_PROGRAM,
    WATER_DETAILED_TRIANGLE_PROGRAM,
    WATER_FLAT_RECTANGLE_PROGRAM,
    WATER_DETAILED_RECTANGLE_PROGRAM
};
PS2WaterProgram gPS2WaterProgram = WATER_FLAT_RECTANGLE_PROGRAM;  // (0x667D68)

// the material pipeline's clusters (ImmediateModePipelines_overlay.cpp sets them up)
PS2MaterialCluster gImmediateMode3DXyzwCluster;
PS2MaterialCluster gImmediateMode3DRgbaCluster;
PS2MaterialCluster gImmediateMode3DUser1Cluster;
PS2MaterialCluster gImmediateMode3DUser2Cluster;
PS2MaterialCluster gImmediateMode3DUser3Cluster;

RwBool ImmediateMode3DAtomicSetup(rwPS2AllPipeData *pObject, RwMatrix **pMatrix)
{
    return SetupPS2ImmediateModeAtomic(pObject, pMatrix, &gImmediateMode3DMeshMaterial);
}

// 0x003C6720, name invented
RwBool PS2WaterRender(const PS2WaterInstancePacket *packets, RwUInt32 count,
    RwMatrix *pMatrix, PS2WaterShape shape)
{
    if (gPS2WaterIdentityMatrix == NULL)
    {
        gPS2WaterIdentityMatrix = RwMatrixCreate();
        RwMatrixSetIdentity(gPS2WaterIdentityMatrix);
    }
    if (pMatrix == NULL)
        pMatrix = gPS2WaterIdentityMatrix;

    if (packets)
    {
        RwBool clip = RpSkyGetTrueTLClipper();
        gPS2WaterNextPacket = packets;
        PS2Im3DPool *pPool = _rwIm3DGetPool();
        pPool->elements = (void *)gPS2WaterNextPacket;
        pPool->stride = sizeof(PS2WaterInstancePacket);
        pPool->stash.ltm = pMatrix;
        pPool->stash.flags = 0;
        pPool->stash.pipeline = gImmediateMode3DAtomicPipeline;
        pPool->stash.primType = rwPRIMTYPETRILIST;
        pPool->stash.indices = NULL;
        pPool->numElements = count;
        pPool->stash.numIndices = count;
        pPool->stash.numVerts = count;

        switch (shape)
        {
        case WATER_SHAPE_DETAILED_TRIANGLE:
            gPS2WaterProgram = WATER_DETAILED_TRIANGLE_PROGRAM;
            break;
        case WATER_SHAPE_FLAT_TRIANGLE:
            gPS2WaterProgram = WATER_FLAT_TRIANGLE_PROGRAM;
            break;
        case WATER_SHAPE_DETAILED_RECTANGLE:
            gPS2WaterProgram = WATER_DETAILED_RECTANGLE_PROGRAM;
            break;
        case WATER_SHAPE_FLAT_RECTANGLE:
            gPS2WaterProgram = WATER_FLAT_RECTANGLE_PROGRAM;
            break;
        }
        RpSkySelectTrueTLClipper(FALSE);
        RxPipelineExecute(gImmediateMode3DAtomicPipeline, &pPool->stash, TRUE);
        RpSkySelectTrueTLClipper(clip);
        return TRUE;
    }
    return FALSE;
}
