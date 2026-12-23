#include "ps2allmat.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/sky2/ps2allim3d.c#2 $";

/* How the Im3D instance callback walks a primitive's vertices (name invented): vertex k of the expanded list is
 * indices[v << a[state]] + (v << b[state]), v then steps on and the state moves to the next one in `next` (two bits a
 * state). A shift of 0xFF drops the term (the index is 16 bits), and the unindexed primitives read the zero at the
 * table's start: a list is the vertices in turn, a fan is the first vertex before each pair. */
static const struct
{
    RwImVertexIndex zero;
    RwUInt8 listNext, listFirst, listA[1], listB[1], listStep[1];
    RwUInt8 fanNext, fanFirst, fanA[3], fanB[3], fanStep[3];
} SkyIm3DIndexTable = {0, 0x00, 0, {0xFF}, {0x00}, {1}, 0x09, 1, {0xFF, 0xFF, 0xFF}, {0xFF, 0x00, 0x00}, {0, 1, 0}};

/* The mesh header Im3D renders from (one mesh) and its material (names invented) */
SkyIm3DMeshHeader skyIm3DMeshHeader = {{0, 1, 0, 0, 0}, {NULL, 0, NULL}};
RpMaterial skyIm3DMaterial = {NULL, {255, 255, 255, 254}, NULL, {1.0f, 1.0f, 1.0f}, 1, 0};

/* Im3D's mesh cache: a single entry, and two words after it that nothing refers to (names invented) */
RwMeshCache skyIm3DMeshCache = {1, {NULL}};
RwUInt32 skyIm3DUnused0 = 0;
RwUInt32 skyIm3DUnused1 = 0;

/* The Im3D material pipelines' object setup callback (0x00604C80). Name invented. */
RwBool SkyIm3DObjectSetupCallBack(RxPS2AllPipeData *ps2AllPipeData, RwMatrix **transform)
{
    PS2Im3DStash *stash = ps2AllPipeData->sourceObject;
    SkyFrustumTestResult inFrustum;

    SkyIm3DPS2AllGetMeshHeaderMeshCacheMacro(stash, ps2AllPipeData);
    SkyIm3DPS2AllGatherObjMetricsMacro(stash);
    SkyIm3DPS2AllObjInstanceTestMacro(ps2AllPipeData);
    SkyIm3DPS2AllTransformSetupMacro(stash, transform);
    SkyIm3DPS2AllFrustumTestMacro(stash, &inFrustum);
    RpAtomicPS2AllPrimTypeTransTypeSetupMacro(ps2AllPipeData, inFrustum);
    ps2AllPipeData->matModulate = TRUE;

    return TRUE;
}

/* The Im3D material pipelines' bridge callback: uploads the material and its state, then the instance data. Name
 * invented. Each block is one of RenderWare's bridge statement macros (RpMeshPS2AllStartVIFUploadMacro and on, as
 * DefaultPipelinePS2.cpp's bridge has them), whose MACRO_START/MACRO_STOP keep the scheduler within each.
 */
RwBool SkyIm3DPS2AllBridgeCallBack(RxPS2AllPipeData *ps2AllPipeData)
{
    /* start the VIF uploads */
    MACRO_START
    {
        RwUInt32 numInitialQW = 10;
        RwUInt32 numExtraQW = 1;

        _rwDMAOpenVIFPkt(0, numInitialQW + 2 + numExtraQW);
        {
            RwUInt128 ltmp;
            u_long tmp = (1 << 28) | (u_long)numInitialQW;

            MAKE128(ltmp, 0L, tmp);
            ADD_TO_PKT(ltmp);
        }
    }
    MACRO_STOP;

    /* the GIF tag */
    MACRO_START
    {
        u_long tmp;
        RwUInt128 ltmp;
        RwUInt32 prim;

        tmp = ((u_long)0x6C0103FA << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);

        skyVertexAlpha = ps2AllPipeData->matCol.alpha != 255;
        if (skyVertexAlpha | skyAlphaTex)
            skyPrim_State |= 0x40;
        else
            skyPrim_State &= ~0x40;

        prim = (RwUInt32)skyPrim_State | ps2AllPipeData->primType;
        tmp = ((u_long *)&gifTag128)[0] & ~((u_long)0x7FF << 47);
        tmp |= (u_long)(prim & 0x7FF) << 47;
        MAKE128(ltmp, ((u_long *)&gifTag128)[1], tmp);
        gifTag128 = ltmp;
        ADD_TO_PKT(ltmp);
    }
    MACRO_STOP;

    /* the material colour */
    MACRO_START
    {
        RwUInt128 ltmp;
        u_long tmp = ((u_long)0x6C0103FB << 32) | 0x01000404;
        RwReal colScale;

        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);

        if (skyPrim_State & 0x10)
            colScale = 128.1f / (255.0f * 255.0f);
        else
            colScale = 1.0f / 255.0f;
        SkyUploadMatColour(&ps2AllPipeData->matCol, colScale);
    }
    MACRO_STOP;

    /* the surface properties */
    MACRO_START
    {
        RwUInt128 ltmp;
        u_long tmp = ((u_long)0x6C0103FC << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);

        SkyUploadSurfaceProperties(ps2AllPipeData->surfProps, ps2AllPipeData->spExtra);
    }
    MACRO_STOP;

    /* the clipping information */
    MACRO_START
    {
        u_long tmp, tmp1;
        RwUInt128 ltmp;
        RwUInt32 transType = ps2AllPipeData->transType & 7;

        tmp = ((u_long)0x6C0303FD << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
        if ((skyTSClipperMode && !(transType & 4)) || (skyTLClipperMode && (transType & 4)))
        {
            transType |= 8;
            ADD_TO_PKT(skyCClipVect1);
            ADD_TO_PKT(skyCClipVect2);
        }
        else
        {
            ADD_TO_PKT(skyClipVect1);
            ADD_TO_PKT(skyClipVect2);
        }
        skyUserSwitch1 = 0;
        if (skyCullMode == 3)
            skyUserSwitch1 = 0x20;
        tmp = ((u_long)skyUserSwitch2 << 32) | skyUserSwitch1;
        tmp1 = transType;
        MAKE128(ltmp, tmp, tmp1);
        ADD_TO_PKT(ltmp);
    }
    MACRO_STOP;

    /* the VU1 code: fogging, and the culling or clipping of the transform type */
    MACRO_START
    {
        ps2AllPipeData->vu1CodeIndex = ((ps2AllPipeData->transType & 0x10) >> 2) |
                                       ((ps2AllPipeData->transType & 0x08) >> 2) |
                                       ((ps2AllPipeData->transType & 0x20) >> 5);
    }
    MACRO_STOP;
    MACRO_START
    {
        const void *code =
            ((SkyMaterialNodeData *)ps2AllPipeData->matPvtData)->vifPrograms[ps2AllPipeData->vu1CodeIndex];

        if (skyUploadedCode != code)
        {
            RwUInt128 ltmp;
            u_long tmp = ((u_long)(RwUInt32)code << 32) | 0x50000000;

            MAKE128(ltmp, 0L, tmp);
            ADD_TO_PKT(ltmp);
            skyUploadedCode = (void *)code;
        }
    }
    MACRO_STOP;

    /* Im3D's instance data is new each time (0x003948C8). A statement of its own: the game reads the instance data's
     * header before the node's VIF offset (0x003948C0-0x003948D8), which the scheduler would otherwise hoist */
    MACRO_START
    {
        rwPS2AllResEntryHeader *header = (rwPS2AllResEntryHeader *)(*ps2AllPipeData->cacheEntryRef + 1);

        header->clrCnt = 1;
    }
    MACRO_STOP;

    /* end the VIF uploads */
    MACRO_START
    {
        rwPS2AllResEntryHeader *header = (rwPS2AllResEntryHeader *)(*ps2AllPipeData->cacheEntryRef + 1);
        RwUInt128 ltmp;
        u_long tmp, tmp1;

        tmp = ((u_long)(RwUInt32)header->data << 32) | 0x50000000;
        tmp1 = (((u_long)((SkyMaterialNodeData *)ps2AllPipeData->matPvtData)->vuDataSize | 0x02000000) << 32) |
               0x03000000;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);

        DI();
        header->refCnt++;
        EI();

        header->clrCnt++;
        if (header->clrCnt == 1)
            _rwDMAAddPURef(header);
    }
    MACRO_STOP;

    return TRUE;
}

/* The Im3D material pipelines' instance callback: expands the primitive's vertices into the batches of each cluster
 * the stash has. Name invented. The batch count is the function's, as the sector callback's: the colour cluster's
 * count keeps $a1 (0x00394D14). */
RwBool SkyIm3DPS2AllInstanceCallBack(RxPS2AllPipeData *ps2AllPipeData)
{
    PS2Im3DStash *stash = ps2AllPipeData->sourceObject;
    SkyPS2AllResEntryHeader *header = (SkyPS2AllResEntryHeader *)(*ps2AllPipeData->cacheEntryRef + 1);
    RwInt32 numVerts = header->numVerts;
    const RwUInt8 *a, *b, *step;
    RwUInt32 next;
    RwInt32 first;
    RwInt32 overlap;
    const RwImVertexIndex *indices;
    RwUInt32 state;
    RwInt32 vertex;
    RwInt32 left;
    RwInt32 count;

    SkyInstanceWalkSetup(ps2AllPipeData, SkyIm3DIndexTable);

    if ((ps2AllPipeData->meshInstance & 0x10) && (stash->flags & 0x08))
    {
        SkyIm3DInstanceCluster(CL_XYZ, dst, RwReal, {
            RwV3d pos = vert->objVertex;

            *dst++ = pos.x;
            *dst++ = pos.y;
            *dst++ = pos.z;
        });
    }

    if ((ps2AllPipeData->meshInstance & 0x80) && (stash->flags & 0x01))
    {
        SkyIm3DInstanceCluster(CL_UV, dst, RwReal, {
            *dst++ = vert->u;
            *dst++ = vert->v;
        });
    }

    if ((ps2AllPipeData->meshInstance & 0x40) && (stash->flags & 0x10))
    {
        SkyIm3DInstanceCluster(CL_RGBA, dst, RwUInt32, {
            RwRGBA colour = vert->color;

            *dst++ = colour.red | (colour.green << 8) | (colour.blue << 16) | (colour.alpha << 24);
        });
    }

    return TRUE;
}

/* The resource entry callback of the Im3D material pipelines and of the game's own ones that rebuild their meshes
 * every frame (AtomicMaterialPipelines_overlay.cpp). */
RwResEntry *SkyIm3DPS2AllResEntryAllocCallBack(RxPS2AllPipeData *ps2AllPipeData, RwResEntry **repEntry, RwUInt32 size,
                          RwResEntryDestroyNotify destroyNotify)
{
    RwResEntry *resEntry;

    do
    {
        _rwDMAOpenVIFPkt(0, 0x80);
        resEntry = _rwDMAAllocPktData(size + sizeof(RwResEntry), 0);
        *repEntry = resEntry;
        resEntry->owner = ps2AllPipeData->sourceObject;
        resEntry->size = size;
        resEntry->destroyNotify = destroyNotify;
        resEntry->link.prev = NULL;
        resEntry->link.next = NULL;
        resEntry->ownerRef = NULL;
    } while (0);

    return resEntry;
}

/* The immediate-mode material pipeline at 0x00604B68 installs these two callbacks. Names inferred. */
RwBool SkyIm3DMaterialInstance(SkyMaterialPipeData *data)
{
    return SkyIm3DPS2AllInstanceCallBack(data);
}

RwBool SkyIm3DMaterialPostMesh(SkyMaterialPipeData *data)
{
    return TRUE;
}

void SkyIm3DPS2AllGetMeshHeaderMeshCache(PS2Im3DStash *stash, RxPS2AllPipeData *ps2AllPipeData)
{
    SkyIm3DPS2AllGetMeshHeaderMeshCacheMacro(stash, ps2AllPipeData);
}

void SkyIm3DPS2AllGatherObjMetrics(PS2Im3DStash *stash)
{
}

/* The Im3D material setup also initializes this field at 0x0039443C. Name inferred. */
void SkySetIm3DInstanceFlags(SkyMaterialPipeData *data)
{
    enum { SKY_IM3D_DEFAULT_INSTANCE_FLAGS = 0x7FFF8 };
    data->objInstance = SKY_IM3D_DEFAULT_INSTANCE_FLAGS;
}

void SkyIm3DPS2AllTransformSetup(PS2Im3DStash *stash, RwMatrix **transform)
{
    SkyIm3DPS2AllTransformSetupMacro(stash, transform);
}

void SkyIm3DPS2AllFrustumTest(PS2Im3DStash *stash, SkyFrustumTestResult *inFrustum)
{
    SkyIm3DPS2AllFrustumTestMacro(stash, inFrustum);
}

void SkyIm3DPS2AllResEntryAlloc(RxPS2AllPipeData *ps2AllPipeData, RwResEntry **repEntry, RwUInt32 size,
                                RwResEntryDestroyNotify destroyNotify)
{
    SkyIm3DPS2AllResEntryAllocMacro(ps2AllPipeData, repEntry, size, destroyNotify);
}

/* 0x00395068. Name invented. */
void SkyIm3DPS2AllGatherMeshMetrics(RxPS2AllPipeData *ps2AllPipeData)
{
}
