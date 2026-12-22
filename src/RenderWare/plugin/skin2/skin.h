#ifndef SKIN_H
#define SKIN_H

#include <rpskin.h>

/* The skin plugin's private types, shared by rpskin.c, bsplit.c and the PS2 code (rpskinapi.c). Offsets are this
   binary's: the PS2 platform data (16 bytes) is at 0x1C, the split data at 0x2C and the unaligned block at 0x44
   (0x48 bytes, the memset in SkinCreate at 0x00373708) */

/* a vertex's most weights: RwMatrixWeights' four (rpskin.h), and a matrix index's four bytes */
#define rpSKINMAXWEIGHTS 4 /* real name unknown */

typedef struct SkinBoneData
{
    RwUInt32 numBones;
    RwUInt32 numUsedBones;
    RwUInt8 *usedBoneList;
    RwMatrix *invBoneToSkinMat;
} SkinBoneData;

typedef struct SkinVertexMaps
{
    RwUInt32 maxWeights;
    RwUInt32 *matrixIndices;
    RwMatrixWeights *matrixWeights;
} SkinVertexMaps;

typedef struct SkinSplitData
{
    RwUInt32 boneLimit;
    RwUInt32 numMeshes;
    RwUInt32 numRLE;
    RwUInt8 *matrixRemapIndices;
    RwUInt8 *meshRLECount;
    RwUInt8 *meshRLE;
} SkinSplitData;

struct RpSkin
{
    SkinBoneData boneData;
    SkinVertexMaps vertexMaps;
    /* The PS2 split data begins at 0x2C (0x003735CC). */
    RwUInt8 platformData[0x10];
    SkinSplitData skinSplitData;
    void *unaligned;
};

typedef struct SkinAtomicData
{
    RpHAnimHierarchy *hierarchy;
} SkinAtomicData;

typedef struct SkinGlobals
{
    RwInt32 engineOffset;
    RwInt32 atomicOffset;
    RwInt32 geometryOffset;
    RwMatrix *alignedMatrixCache;
    void *unalignedMatrixCache;
    RwUInt32 numMatrices;
    RwFreeList *freeList;
    RwModuleInfo module;
    /* the PS2 setup callback's lighting, when set (0x003C32A8): RenderWare's RxWorldLightingCallBack, called with
       rpATOMIC and the atomic in place of the default lighting. Name invented */
    void (*lightingCallBack)(RwInt32 objectType, void *object);
    /* two words after it that nothing refers to: _rpSkinGlobals is 0x30 bytes, up to baclumpapi.c's .data (0x006011F0).
       Name invented */
    RwUInt32 unused[2];
} SkinGlobals;

/* _rpSkinGlobals */
extern SkinGlobals _rpSkinGlobals;

enum
{
    rwCHUNKHEADERSIZE = 12,
    rwID_SKINPLUGIN = 0x116,
    rwID_MATERIALEFFECTSPLUGIN = 0x120,
    rwID_TOONPLUGIN = 0x12E,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rpSKINPIPELINESKINGENERIC = 1,
    rpSKINPIPELINESKINMATFX = 2,
    rpSKINPIPELINESKINTOON = 4,
    rpSKINMAXBONES = 256
};

enum
{
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwPLATFORM_PS2 = 4,
    E_RW_BADVERSION = 0x80000004u
};

#define RPSKINATOMICGETDATA(atomic) RWPLUGINOFFSET(SkinAtomicData, (atomic), _rpSkinGlobals.atomicOffset)
#define RPSKINATOMICGETCONSTDATA(atomic) RWPLUGINOFFSET(const SkinAtomicData, (atomic), _rpSkinGlobals.atomicOffset)
#define RPSKINGEOMETRYGETDATA(geometry) RWPLUGINOFFSET(RpSkin *, (geometry), _rpSkinGlobals.geometryOffset)

/* RwStreamWriteInt32 */
extern RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *data, RwUInt32 size);

/* rpskin.c */
extern RwMatrix *_rpSkinGetAlignedMatrixCache(void);

/* the PS2 code (rpskinapi.c) */
extern RpGeometry *_rpSkinDeinitialize(RpGeometry *geometry);
extern RwStream *_rpSkinGeometryNativeRead(RwStream *stream, RpGeometry *geometry);
extern RwBool _rpSkinPipelinesCreate(RwUInt32 pipelines);
extern RwBool _rpSkinPipelinesDestroy(void);
extern RpGeometry *_rpSkinInitialize(RpGeometry *geometry); /* _rpSkinInitialize */
extern RwStream *_rpSkinGeometryNativeWrite(RwStream *stream, const RpGeometry *geometry); /* _rpSkinGeometryNativeWrite */
extern RwInt32 _rpSkinGeometryNativeSize(const RpGeometry *geometry); /* _rpSkinGeometryNativeSize */
extern RpAtomic *_rpSkinPipelinesAttach(RpAtomic *atomic, RpSkinType type);

#endif /* SKIN_H */
