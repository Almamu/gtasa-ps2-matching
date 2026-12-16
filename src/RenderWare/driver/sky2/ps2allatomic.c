#include <rpworld.h>
#include "../../src/pipe/p2/p2nodetypes.h"
#include <eetypes.h>

#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))

struct rwPS2AllPipeData;
typedef RwBool (*SkyAtomicCallback)(struct rwPS2AllPipeData *, RwMatrix **);

/* The PS2All.csl node stores its setup and finalize callbacks at 0x10 and 0x14. */
typedef struct SkyAtomicNodeData
{
    RwUInt8 flags[16]; /* set up by the node's pipelineNodeInit (0x00391A48-0x00391AD0); meanings unknown */
    SkyAtomicCallback setup;
    SkyAtomicCallback finalize;
    RxPipeline *materialPipeline;
    RwUInt32 vifOffset;  /* the VU1 data's offset (0x3D0 by default) */
    RwUInt32 vifSize;    /* and the rest of the 0x3F0 qwords (0x20) */
    RwUInt128 *gifTag;   /* the quadword aligned GIF tag in the rest of the data */
    RwUInt8 storage[0x58 - 0x28];
} SkyAtomicNodeData;

enum SkyAtomicCallbackType
{
    SKY_ATOMIC_SETUP_CALLBACK = 1,
    SKY_ATOMIC_FINALIZE_CALLBACK = 2
};

/* The Sky node definition at 0x00601330 remains in the driver data. */
extern RxNodeDefinition D_00601330;

RxNodeDefinition *RxNodeDefinitionGetPS2Atomic(void)
{
    return &D_00601330;
}

RxPipelineNode *RxPS2AtomicSetSetupCallback(RxPipelineNode *node, RwUInt32 callbackType,
                                          SkyAtomicCallback callback)
{
    SkyAtomicNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    switch (callbackType)
    {
        case SKY_ATOMIC_SETUP_CALLBACK:
            /* Setup is mandatory. The finalize callback can be cleared. */
            if (!callback)
                return NULL;
            data->setup = callback;
            return node;
        case SKY_ATOMIC_FINALIZE_CALLBACK:
            data->finalize = callback;
            return node;
        default:
            return NULL;
    }
}

RxPipelineNode *RxPS2AtomicSetMaterialPipeline(RxPipelineNode *node, RxPipeline *materialPipeline)
{
    SkyAtomicNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    data->materialPipeline = materialPipeline;
    return node;
}

/* Sets where the node's VU1 data goes (0x3D0 and the 0x20 qwords after it by default) and rebuilds the GIF tag that
 * points at it. Name invented. */
RxPipelineNode *func_003919A0(RxPipelineNode *node, RwUInt32 vifOffset)
{
    SkyAtomicNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    if (!vifOffset)
    {
        data->vifOffset = 0x3D0;
        data->vifSize = 0x20;
    }
    else
    {
        data->vifOffset = vifOffset;
        data->vifSize = 0x3F0 - vifOffset;
    }

    {
        RwUInt128 ltmp;
        u_long tmp = ((u_long)((data->vifOffset + 4) | 0x6C010000) << 32) | 0x01000404;

        MAKE128(ltmp, tmp, 0L);
        *data->gifTag = ltmp;
    }

    return node;
}

/* RenderWare's PS2All pipeline data (nodePS2All.h), as ps2allmaterial.c has it */
typedef struct rwPS2AllPipeData
{
    void *objPvtData;
    void *matPvtData;
    void *sourceObject;
    RpMeshHeader *meshHeader;
    RwMeshCache *meshCache;
    RwUInt32 objInstance;
    RwUInt32 objIdentifier;
    RwReal spExtra;
    RwInt32 numMorphTargets;
    RwUInt32 fastMorphing;
    RwUInt8 transType;
    RwUInt8 primType;
    RwUInt8 matModulate;
    RwUInt8 vu1CodeIndex;
    const RpMesh *mesh;
    RwResEntry **cacheEntryRef;
    RwUInt32 meshInstance;
    RwUInt32 meshIdentifier;
    const RwSurfaceProperties *surfProps;
    RwTexture *texture;
    RwRGBA matCol;
} RxPS2AllPipeData;

/* The instance data's header after its resource entry (ps2allpipe.h's rwPS2AllResEntryHeader, the members used here) */
typedef struct SkyResEntryHeader
{
    RwInt32 refCnt;
    RwInt32 clrCnt;
    RwUInt128 *data;
    RwUInt32 numVerts;
    RwUInt32 objIdentifier;
    RwUInt32 meshIdentifier;
} SkyResEntryHeader;

#define rxINSTANCEINPUTDATACHANGE 0x08 /* rwPS2AllInstanceFlags: the mesh changed */
#define rpMESHHEADERTRIFAN 0x0002     /* RpMeshHeaderFlags, as ps2allmaterial.c has it */

/* RpMeshPS2AllTestNumVertsMacro: a mesh whose vertex count isn't its instance data's is reinstanced (a fan's indices
 * expanded to a list's: three for each triangle after the first two) */
#define SkyMeshTestNumVertsMacro(_p2apd)                                                                               \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        SkyResEntryHeader *_header = (SkyResEntryHeader *)(*(_p2apd)->cacheEntryRef + 1);                              \
        RwUInt32 _numVerts = (_p2apd)->mesh->numIndices;                                                               \
                                                                                                                       \
        if ((_p2apd)->meshHeader->flags & rpMESHHEADERTRIFAN)                                                          \
            _numVerts = (_numVerts - 2) * 3;                                                                           \
        if (_numVerts != _header->numVerts)                                                                            \
            (_p2apd)->meshInstance |= rxINSTANCEINPUTDATACHANGE;                                                       \
    }                                                                                                                  \
    MACRO_STOP

/* RpMeshPS2AllTestMeshIDMacro: so is one whose mesh header flags changed since it was instanced */
#define SkyMeshTestMeshIDMacro(_p2apd)                                                                                 \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        SkyResEntryHeader *_header = (SkyResEntryHeader *)(*(_p2apd)->cacheEntryRef + 1);                              \
                                                                                                                       \
        (_p2apd)->meshIdentifier = (_p2apd)->meshHeader->flags;                                                        \
        if ((_p2apd)->meshIdentifier != _header->meshIdentifier)                                                       \
            (_p2apd)->meshInstance |= rxINSTANCEINPUTDATACHANGE;                                                       \
    }                                                                                                                  \
    MACRO_STOP

/* The default mesh instance test (RpMeshPS2AllMeshInstanceTestCallBack): the game's pipelines call it too. Near-miss:
 * the game works the instance header out before it loads the mesh and then the mesh header (0x00393E1C-0x00393E30),
 * this schedules the mesh header's flags first; the rest is the game's. */
RwBool func_00393E18(RxPS2AllPipeData *ps2AllPipeData)
{
    SkyMeshTestNumVertsMacro(ps2AllPipeData);
    if (ps2AllPipeData->meshInstance & rxINSTANCEINPUTDATACHANGE)
        return TRUE;
    SkyMeshTestMeshIDMacro(ps2AllPipeData);
    return TRUE;
}
