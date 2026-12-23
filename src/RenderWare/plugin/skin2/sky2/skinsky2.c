#include <rwcore.h>
#include <rpworld.h>
#include <rpskin.h>
#include <eetypes.h>

#include "../skin.h"

/* The skin plugin's PS2 code between the PDS registry and RpPDS_G3_Skin_PS2AllInstanceCallBack (file name invented):
 * the bone matrices (0x003C2228), the weights' instancing and the atomic setup callback (0x003C2ED8, not matched yet).
 * Built at -O3 -ffast-math like the rest of the skin plugin: the setup callback's frustum test is inlined and its
 * square root is a bare sqrt.s (0x003C3360). */

/* Handwritten: RenderWare's sky2 matrix products are VU0 macro-mode asm blocks (lqc2, vmulax/vmadday/vmaddz, sqc2),
 * which ee-gcc 2.95 never emits from C, as bamatrixapi.c's RwMatrixMultiply is; these are its .xyzw form, without the
 * flags. The two loops (0x003C2918, 0x003C29B8) are asm loops: their add/addi and three-operand mult are instructions
 * gcc doesn't emit (spimdisasm marks them handwritten). Macro names invented.
 * The loops are written with .set noreorder: their bne has its own nop in the delay slot and nothing after it (in
 * reorder mode the assembler adds a second one, 0x003C29A4). Each loop is a statement macro nested in the array
 * product's: the doubled loop depth weighs the uses of the hierarchy's matrices and node count there, so that global
 * allocation gives them $s1 and $s2 as the game has them (0x003C2278).
 * TODO(#1505): the nesting is inferred from the register allocation, not from RenderWare's headers. */

/* _dst = _src1 * _src2 */
#define SkinMatrixMultiplyVU0(_dst, _src1, _src2)                                                                      \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        __asm__ __volatile__("lqc2 $vf1, 0x0(%1)\n\t"                                                                  \
                             "lqc2 $vf2, 0x10(%1)\n\t"                                                                 \
                             "lqc2 $vf3, 0x20(%1)\n\t"                                                                 \
                             "lqc2 $vf4, 0x30(%1)\n\t"                                                                 \
                             "lqc2 $vf5, 0x0(%2)\n\t"                                                                  \
                             "lqc2 $vf6, 0x10(%2)\n\t"                                                                 \
                             "lqc2 $vf7, 0x20(%2)\n\t"                                                                 \
                             "lqc2 $vf8, 0x30(%2)\n\t"                                                                 \
                             "vmulax.xyzw ACC, $vf5, $vf1x\n\t"                                                        \
                             "vmadday.xyzw ACC, $vf6, $vf1y\n\t"                                                       \
                             "vmaddz.xyzw $vf9, $vf7, $vf1z\n\t"                                                       \
                             "vmulax.xyzw ACC, $vf5, $vf2x\n\t"                                                        \
                             "vmadday.xyzw ACC, $vf6, $vf2y\n\t"                                                       \
                             "vmaddz.xyzw $vf10, $vf7, $vf2z\n\t"                                                      \
                             "vmulax.xyzw ACC, $vf5, $vf3x\n\t"                                                        \
                             "vmadday.xyzw ACC, $vf6, $vf3y\n\t"                                                       \
                             "vmaddz.xyzw $vf11, $vf7, $vf3z\n\t"                                                      \
                             "vmulax.xyzw ACC, $vf5, $vf4x\n\t"                                                        \
                             "vmadday.xyzw ACC, $vf6, $vf4y\n\t"                                                       \
                             "vmaddaz.xyzw ACC, $vf7, $vf4z\n\t"                                                       \
                             "vmaddw.xyzw $vf12, $vf8, $vf0w\n\t"                                                      \
                             "sqc2 $vf9, 0x0(%0)\n\t"                                                                  \
                             "sqc2 $vf10, 0x10(%0)\n\t"                                                                \
                             "sqc2 $vf11, 0x20(%0)\n\t"                                                                \
                             "sqc2 $vf12, 0x30(%0)\n\t"                                                                \
                             :                                                                                         \
                             : "r"(_dst), "r"(_src1), "r"(_src2)                                                       \
                             : "memory");                                                                              \
    }                                                                                                                  \
    MACRO_STOP

/* _dst[i] = _src1[i] * _src2[i], for _num matrices */
#define SkinMatrixMultiplyArrayVU0(_dst, _src1, _src2, _num)                                                           \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        MACRO_START                                                                                                    \
        {                                                                                                              \
            __asm__ __volatile__(".set noat\n\t"                                                                       \
                                 ".set noreorder\n\t"                                                                  \
                                 "mult $1, %0, %1\n\t"                                                                 \
                                 "add $5, %2, $0\n\t"                                                                  \
                                 "add $4, %3, $0\n\t"                                                                  \
                                 "add $3, %4, $0\n\t"                                                                  \
                                 "add $1, $3, $1\n"                                                                    \
                                 "1:\n\t"                                                                              \
                                 "lqc2 $vf1, 0x0($5)\n\t"                                                              \
                                 "lqc2 $vf2, 0x10($5)\n\t"                                                             \
                                 "lqc2 $vf3, 0x20($5)\n\t"                                                             \
                                 "lqc2 $vf4, 0x30($5)\n\t"                                                             \
                                 "lqc2 $vf5, 0x0($4)\n\t"                                                              \
                                 "lqc2 $vf6, 0x10($4)\n\t"                                                             \
                                 "lqc2 $vf7, 0x20($4)\n\t"                                                             \
                                 "lqc2 $vf8, 0x30($4)\n\t"                                                             \
                                 "vmulax.xyzw ACC, $vf5, $vf1x\n\t"                                                    \
                                 "vmadday.xyzw ACC, $vf6, $vf1y\n\t"                                                   \
                                 "vmaddz.xyzw $vf9, $vf7, $vf1z\n\t"                                                   \
                                 "vmulax.xyzw ACC, $vf5, $vf2x\n\t"                                                    \
                                 "vmadday.xyzw ACC, $vf6, $vf2y\n\t"                                                   \
                                 "vmaddz.xyzw $vf10, $vf7, $vf2z\n\t"                                                  \
                                 "vmulax.xyzw ACC, $vf5, $vf3x\n\t"                                                    \
                                 "vmadday.xyzw ACC, $vf6, $vf3y\n\t"                                                   \
                                 "vmaddz.xyzw $vf11, $vf7, $vf3z\n\t"                                                  \
                                 "vmulax.xyzw ACC, $vf5, $vf4x\n\t"                                                    \
                                 "vmadday.xyzw ACC, $vf6, $vf4y\n\t"                                                   \
                                 "vmaddaz.xyzw ACC, $vf7, $vf4z\n\t"                                                   \
                                 "vmaddw.xyzw $vf12, $vf8, $vf0w\n\t"                                                  \
                                 "sqc2 $vf9, 0x0($3)\n\t"                                                              \
                                 "sqc2 $vf10, 0x10($3)\n\t"                                                            \
                                 "sqc2 $vf11, 0x20($3)\n\t"                                                            \
                                 "sqc2 $vf12, 0x30($3)\n\t"                                                            \
                                 "addi $3, $3, 0x40\n\t"                                                               \
                                 "add $5, $5, %1\n\t"                                                                  \
                                 "add $4, $4, %1\n\t"                                                                  \
                                 "bne $1, $3, 1b\n\t"                                                                  \
                                 "nop\n\t"                                                                             \
                                 ".set reorder\n\t"                                                                    \
                                 ".set at\n\t"                                                                         \
                                 :                                                                                     \
                                 : "r"(_num), "r"(sizeof(RwMatrix)), "r"(_src1), "r"(_src2), "r"(_dst)                 \
                                 : "a0", "a1", "v1", "memory");                                                        \
        }                                                                                                              \
        MACRO_STOP;                                                                                                    \
    }                                                                                                                  \
    MACRO_STOP

/* _dst[i] = _src1[i] * _src2[i] * _post, for _num matrices */
#define SkinMatrixMultiplyArrayPostVU0(_dst, _src1, _src2, _post, _num)                                                \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        MACRO_START                                                                                                    \
        {                                                                                                              \
            __asm__ __volatile__(".set noat\n\t"                                                                       \
                                 ".set noreorder\n\t"                                                                  \
                                 "mult $1, %0, %1\n\t"                                                                 \
                                 "add $5, %2, $0\n\t"                                                                  \
                                 "add $4, %3, $0\n\t"                                                                  \
                                 "add $2, %4, $0\n\t"                                                                  \
                                 "lqc2 $vf13, 0x0(%5)\n\t"                                                             \
                                 "lqc2 $vf14, 0x10(%5)\n\t"                                                            \
                                 "lqc2 $vf15, 0x20(%5)\n\t"                                                            \
                                 "lqc2 $vf16, 0x30(%5)\n\t"                                                            \
                                 "add $1, $2, $1\n"                                                                    \
                                 "1:\n\t"                                                                              \
                                 "lqc2 $vf1, 0x0($5)\n\t"                                                              \
                                 "lqc2 $vf2, 0x10($5)\n\t"                                                             \
                                 "lqc2 $vf3, 0x20($5)\n\t"                                                             \
                                 "lqc2 $vf4, 0x30($5)\n\t"                                                             \
                                 "lqc2 $vf5, 0x0($4)\n\t"                                                              \
                                 "lqc2 $vf6, 0x10($4)\n\t"                                                             \
                                 "lqc2 $vf7, 0x20($4)\n\t"                                                             \
                                 "lqc2 $vf8, 0x30($4)\n\t"                                                             \
                                 "vmulax.xyzw ACC, $vf5, $vf1x\n\t"                                                    \
                                 "vmadday.xyzw ACC, $vf6, $vf1y\n\t"                                                   \
                                 "vmaddz.xyzw $vf9, $vf7, $vf1z\n\t"                                                   \
                                 "vmulax.xyzw ACC, $vf5, $vf2x\n\t"                                                    \
                                 "vmadday.xyzw ACC, $vf6, $vf2y\n\t"                                                   \
                                 "vmaddz.xyzw $vf10, $vf7, $vf2z\n\t"                                                  \
                                 "vmulax.xyzw ACC, $vf5, $vf3x\n\t"                                                    \
                                 "vmadday.xyzw ACC, $vf6, $vf3y\n\t"                                                   \
                                 "vmaddz.xyzw $vf11, $vf7, $vf3z\n\t"                                                  \
                                 "vmulax.xyzw ACC, $vf5, $vf4x\n\t"                                                    \
                                 "vmadday.xyzw ACC, $vf6, $vf4y\n\t"                                                   \
                                 "vmaddaz.xyzw ACC, $vf7, $vf4z\n\t"                                                   \
                                 "vmaddw.xyzw $vf12, $vf8, $vf0w\n\t"                                                  \
                                 "vmulax.xyzw ACC, $vf13, $vf9x\n\t"                                                   \
                                 "vmadday.xyzw ACC, $vf14, $vf9y\n\t"                                                  \
                                 "vmaddz.xyzw $vf1, $vf15, $vf9z\n\t"                                                  \
                                 "vmulax.xyzw ACC, $vf13, $vf10x\n\t"                                                  \
                                 "vmadday.xyzw ACC, $vf14, $vf10y\n\t"                                                 \
                                 "vmaddz.xyzw $vf2, $vf15, $vf10z\n\t"                                                 \
                                 "vmulax.xyzw ACC, $vf13, $vf11x\n\t"                                                  \
                                 "vmadday.xyzw ACC, $vf14, $vf11y\n\t"                                                 \
                                 "vmaddz.xyzw $vf3, $vf15, $vf11z\n\t"                                                 \
                                 "vmulax.xyzw ACC, $vf13, $vf12x\n\t"                                                  \
                                 "vmadday.xyzw ACC, $vf14, $vf12y\n\t"                                                 \
                                 "vmaddaz.xyzw ACC, $vf15, $vf12z\n\t"                                                 \
                                 "vmaddw.xyzw $vf4, $vf16, $vf0w\n\t"                                                  \
                                 "sqc2 $vf1, 0x0($2)\n\t"                                                              \
                                 "sqc2 $vf2, 0x10($2)\n\t"                                                             \
                                 "sqc2 $vf3, 0x20($2)\n\t"                                                             \
                                 "sqc2 $vf4, 0x30($2)\n\t"                                                             \
                                 "addi $2, $2, 0x40\n\t"                                                               \
                                 "add $5, $5, %1\n\t"                                                                  \
                                 "add $4, $4, %1\n\t"                                                                  \
                                 "bne $1, $2, 1b\n\t"                                                                  \
                                 "nop\n\t"                                                                             \
                                 ".set reorder\n\t"                                                                    \
                                 ".set at\n\t"                                                                         \
                                 :                                                                                     \
                                 : "r"(_num), "r"(sizeof(RwMatrix)), "r"(_src1), "r"(_src2), "r"(_dst), "r"(_post)     \
                                 : "a0", "a1", "v0", "memory");                                                        \
        }                                                                                                              \
        MACRO_STOP;                                                                                                    \
    }                                                                                                                  \
    MACRO_STOP

/* _rpSkinPrepareAtomicMatrix (the d3d9 build's name; this one finds the hierarchy itself): the skin's bone matrices
 * in the aligned matrix cache, each bone's skin-to-bone matrix times its hierarchy matrix (in the atomic's space), or
 * identities when the atomic has no hierarchy (DefaultPipelinePS2.cpp and CarFXRenderer.cpp call it). The hierarchy
 * case returns by itself: the matrix cache's extra use puts it in $s7 ahead of the unrolled loop's counter ($fp) */
const RwMatrix *_rpSkinPrepareAtomicMatrix(RpAtomic *atomic, RpSkin *skin)
{
    RpHAnimHierarchy *hierarchy;
    RwMatrix *matrixArray;
    RwUInt32 numBones;
    RwUInt32 i;

    hierarchy = RPSKINATOMICGETDATA(atomic)->hierarchy;
    matrixArray = _rpSkinGlobals.alignedMatrixCache;

    if (hierarchy)
    {
        RwInt32 numNodes;
        RwMatrix *hierarchyMatrices;
        const RwMatrix *skinToBone;

        numNodes = hierarchy->numNodes;
        hierarchyMatrices = hierarchy->pMatrixArray;
        skinToBone = RpSkinGetSkinToBoneMatrices(skin);

        if (hierarchy->flags & rpHANIMHIERARCHYNOMATRICES)
        {
            RpHAnimNodeInfo *nodeInfo;
            RwMatrix inverseAtomicLTM;
            RwMatrix tempMatrix;
            RwMatrix *ltm;
            RwInt32 i;

            nodeInfo = hierarchy->pNodeInfo;

            rwMatrixSetFlags(&inverseAtomicLTM, 0);
            rwMatrixSetFlags(&tempMatrix, 0);

            ltm = RwFrameGetLTM(RpAtomicGetFrame(atomic));
            RwMatrixInvert(&inverseAtomicLTM, ltm);

            for (i = 0; i < numNodes; i++)
            {
                ltm = RwFrameGetLTM(nodeInfo[i].pFrame);

                SkinMatrixMultiplyVU0(&tempMatrix, &skinToBone[i], ltm);
                SkinMatrixMultiplyVU0(&matrixArray[i], &tempMatrix, &inverseAtomicLTM);
            }
        }
        else if (hierarchy->flags & rpHANIMHIERARCHYLOCALSPACEMATRICES)
        {
            SkinMatrixMultiplyArrayVU0(matrixArray, skinToBone, hierarchyMatrices, numNodes);
        }
        else
        {
            RwMatrix inverseAtomicLTM;
            RwMatrix *ltm;

            rwMatrixSetFlags(&inverseAtomicLTM, 0);

            ltm = RwFrameGetLTM(RpAtomicGetFrame(atomic));
            RwMatrixInvert(&inverseAtomicLTM, ltm);

            SkinMatrixMultiplyArrayPostVU0(matrixArray, skinToBone, hierarchyMatrices, &inverseAtomicLTM, numNodes);
        }

        return matrixArray;
    }

    numBones = skin->boneData.numBones;
    for (i = 0; i < numBones; i++)
    {
        RwMatrixSetIdentity(&matrixArray[i]);
    }

    return matrixArray;
}

/* A mesh's vertices' weights, in its index order, into the instance's weights cluster (PS2SkinInstancing.cpp's
 * RpPDS_G3_Skin_PS2AllInstanceCallBack and CarFXRenderer.cpp call it) */
void _rpSkinWeightsInstancing(const RpMesh *mesh, const RpSkin *skin, RwMatrixWeights *weightsOut)
{
    const RwMatrixWeights *weights = skin->vertexMaps.matrixWeights;
    const RwImVertexIndex *index = mesh->indices;
    RwInt32 i;

    for (i = 0; i < (RwInt32)mesh->numIndices; i++)
    {
        weightsOut->w0 = weights[*index].w0;
        weightsOut->w1 = weights[*index].w1;
        weightsOut->w2 = weights[*index].w2;
        weightsOut->w3 = weights[*index].w3;
        index++;
        weightsOut++;
    }
}

/* What the atomic setup callback below shares with the driver's PS2All code (driver/sky2/ps2allmaterial.c, where
 * they are described): nodePS2All.h's pipe data and atomic helpers, the instance data header and the lights'
 * transform. */
typedef struct RxPS2AllPipeData
{
    void *objPvtData;
    void *matPvtData;
    void *sourceObject;
    RpMeshHeader *meshHeader;
    RwMeshCache *meshCache;
    RxInstanceFlags objInstance;
    RwUInt32 objIdentifier;
    RwReal spExtra;
    RwInt32 numMorphTargets;
    RwUInt32 fastMorphing;
    RwUInt8 transType;
    RwUInt8 primType;
    RwUInt8 matModulate;
    RwUInt8 vu1CodeIndex;
} RxPS2AllPipeData;

typedef struct SkyPS2AllResEntryHeader
{
    RwInt32 refCnt;
    RwInt32 clrCnt;
    RwUInt128 *data;
    RwUInt32 numVerts;
    RwUInt32 objIdentifier;
    RwUInt32 meshIdentifier;
    RwInt32 batchSize;
    RwInt32 numBatches;
    RwInt32 batchesPerTag;
    RwInt32 morphStart;
    RwInt32 morphFinish;
    RwInt32 morphNum;
} SkyPS2AllResEntryHeader;

typedef enum SkyFrustumTestResult
{
    SKYFRUSTUMCLIP = 1,
    SKYFRUSTUMINSIDE = 2
} SkyFrustumTestResult;

/* SkyAddAtomicLight's data: the first mesh's surface properties, the inverse of the atomic's frame and its scales */
typedef struct SkyLightTransform
{
    const RwSurfaceProperties *surfaceProps;
    RwUInt32 reserved[3];
    RwMatrix matrix;
    RwReal firstScale;
    RwReal secondScale;
} SkyLightTransform;

/* the links tying atomics and lights to the world sectors they're in (as baworldapi.c has them) */
typedef struct RpTie
{
    RwLLLink lAtomicInWorldSector;
    RpAtomic *apAtom;
    RwLLLink lWorldSectorInAtomic;
    RpWorldSector *worldSector;
} RpTie;

typedef struct RpLightTie
{
    RwLLLink lightInWorldSector;
    RpLight *light;
    RwLLLink WorldSectorInLight;
    RpWorldSector *sect;
} RpLightTie;

extern RwInt32 meshCacheGeometryOffset;
extern RwInt32 meshCacheAtomicOffset;
extern RwInt32 skyCameraExt;
extern RwUInt8 skyTransType;
extern RwMeshCache **_rwMeshCacheReset(RwMeshCache **meshCache, RwUInt32 numMeshes);
extern const RwSphere *RpAtomicGetWorldBoundingSphere(RpAtomic *atomic);
extern RpLight *SkyAddAtomicLight(RpLight *light, void *data);
extern RwBool _rpWorldForAllGlobalLights(RpLightCallBack callBack, void *data);
extern RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwInt32 count);
extern RwUInt128 *_rwDMAPktPtr;

#define rpMeshCacheGetEntryRefMacro(_object, _offset, _numMeshes)                                  \
    ((*RWPLUGINOFFSET(RwMeshCache *, _object, _offset) &&                                          \
      (*RWPLUGINOFFSET(RwMeshCache *, _object, _offset))->lengthOfMeshesArray == (_numMeshes))     \
         ? RWPLUGINOFFSET(RwMeshCache *, _object, _offset)                                         \
         : _rwMeshCacheReset(RWPLUGINOFFSET(RwMeshCache *, _object, _offset), (_numMeshes)))

#define RpAtomicPS2AllGetMeshHeaderMeshCacheMacro(_atomic, _p2apd)                                 \
    do                                                                                             \
    {                                                                                              \
        RpGeometry *_geometry = RpAtomicGetGeometry(_atomic);                                      \
                                                                                                   \
        (_p2apd)->meshHeader = _geometry->mesh;                                                    \
        if (RpGeometryGetNumMorphTargets(_geometry) != 1)                                          \
            (_p2apd)->meshCache =                                                                  \
                *rpMeshCacheGetEntryRefMacro(_atomic, meshCacheAtomicOffset, _geometry->mesh->numMeshes);     \
        else                                                                                       \
            (_p2apd)->meshCache =                                                                  \
                *rpMeshCacheGetEntryRefMacro(_geometry, meshCacheGeometryOffset,                   \
                                             _geometry->mesh->numMeshes);                          \
    } while (0)

#define RpAtomicPS2AllMorphSetupMacro(_atomic, _p2apd)                                             \
    do                                                                                             \
    {                                                                                              \
        (_p2apd)->numMorphTargets = RpGeometryGetNumMorphTargets(RpAtomicGetGeometry(_atomic));    \
        if ((_p2apd)->numMorphTargets > 1)                                                         \
        {                                                                                          \
            RpInterpolator *_interpolator = &(_atomic)->interpolator;                              \
            (_p2apd)->spExtra = _interpolator->recipTime * _interpolator->position;                \
        }                                                                                          \
    } while (0)

#define RpAtomicPS2AllObjInstanceTestMacro(_atomic, _p2apd)                                        \
    do                                                                                             \
    {                                                                                              \
        RpGeometry *_geometry = RpAtomicGetGeometry(_atomic);                                      \
                                                                                                   \
        if (!(RpGeometryGetFlags(_geometry) & rpGEOMETRYNATIVE))                                   \
        {                                                                                          \
            RwResEntry *_resEntry;                                                                 \
                                                                                                   \
            (_p2apd)->objIdentifier = (_p2apd)->meshHeader->serialNum |                            \
                ((RwUInt8)(RpGeometryGetFlags(_geometry) & 0x9F) << 16) |                          \
                ((RwUInt8)RpGeometryGetNumMorphTargets(_geometry) << 24);                          \
            (_p2apd)->objInstance &= ~1;                                                           \
            _resEntry = (_p2apd)->meshCache->meshes[0];                                            \
            if (_resEntry)                                                                         \
            {                                                                                      \
                SkyPS2AllResEntryHeader *_header = (SkyPS2AllResEntryHeader *)(_resEntry + 1);   \
                RpInterpolator *_interpolator = &(_atomic)->interpolator;                          \
                                                                                                   \
                if ((_p2apd)->objIdentifier != _header->objIdentifier)                             \
                {                                                                                  \
                    if ((RwUInt8)((_p2apd)->objIdentifier >> 16) !=                                \
                            (RwUInt8)(_header->objIdentifier >> 16) ||                             \
                        (RwUInt8)((_p2apd)->objIdentifier >> 24) !=                                \
                            (RwUInt8)(_header->objIdentifier >> 24))                               \
                        (_p2apd)->objInstance |= 8;                                                \
                    else                                                                           \
                        (_p2apd)->objInstance |= 4;                                                \
                }                                                                                  \
                if (_geometry->lockedSinceLastInst)                                                \
                {                                                                                  \
                    if (_geometry->lockedSinceLastInst & rpGEOMETRYLOCKPOLYGONS)                   \
                        (_p2apd)->objInstance |= 8;                                                \
                    else                                                                           \
                        (_p2apd)->objInstance |= 2 | (_geometry->lockedSinceLastInst << 3);        \
                }                                                                                  \
                if ((_interpolator->flags & 1) &&                                                  \
                    (_header->morphFinish != _interpolator->endMorphTarget ||                      \
                     _header->morphStart != _interpolator->startMorphTarget))                      \
                    (_p2apd)->objInstance |= 4;                                                    \
            }                                                                                      \
        }                                                                                          \
    } while (0)

#define RpAtomicPS2AllClearMacro(_atomic)                                                          \
    do                                                                                             \
    {                                                                                              \
        RpAtomicGetGeometry(_atomic)->lockedSinceLastInst = 0;                                     \
        (_atomic)->interpolator.flags &= ~1;                                                       \
    } while (0)

#define RpAtomicPS2AllTransformSetupMacro(_atomic, _transform)                                     \
    do                                                                                             \
    {                                                                                              \
        RwMatrix *_viewMatrix = &((RwCamera *)RWSRCGLOBAL(curCamera))->viewMatrix;                 \
        RwMatrixMultiply(*(_transform), RwFrameGetLTM(RpAtomicGetFrame(_atomic)), _viewMatrix);    \
    } while (0)

#define RpAtomicPS2AllFrustumTestMacro(_atomic, _inFrustum)                                        \
    do                                                                                             \
    {                                                                                              \
        const RwSphere *_sphere;                                                                   \
        const RwFrustumPlane *_frustumPlane;                                                       \
        RwUInt32 _numPlanes;                                                                       \
                                                                                                   \
        *(_inFrustum) = SKYFRUSTUMINSIDE;                                                          \
        _sphere = RpAtomicGetWorldBoundingSphere(_atomic);                                         \
        _frustumPlane = (const RwFrustumPlane *)((const RwUInt8 *)RWSRCGLOBAL(curCamera) +         \
                                                 skyCameraExt + 0x60);                             \
        _numPlanes = 6;                                                                            \
        while (_numPlanes--)                                                                       \
        {                                                                                          \
            RwReal _dot = RwV3dDotProduct(&_sphere->center, &_frustumPlane->plane.normal);         \
            _dot -= _frustumPlane->plane.distance;                                                 \
            if (_dot > -_sphere->radius)                                                           \
            {                                                                                      \
                *(_inFrustum) = SKYFRUSTUMCLIP;                                                    \
                break;                                                                             \
            }                                                                                      \
            _frustumPlane++;                                                                       \
        }                                                                                          \
    } while (0)

#define RpAtomicPS2AllPrimTypeTransTypeSetupMacro(_p2apd, _inFrustum)                              \
    do                                                                                             \
    {                                                                                              \
        SkyFrustumTestResult _inF = (_inFrustum);                                                  \
        RwUInt32 _flags = (_p2apd)->meshHeader->flags;                                             \
                                                                                                   \
        if ((_flags & 1) == 1)                                                                     \
        {                                                                                          \
            (_p2apd)->primType = 4;                                                                \
            (_p2apd)->transType = skyTransType;                                                                        \
        }                                                                                          \
        else if ((_flags & 0xFF) == 0 || (_flags & 2) == 2)                                        \
        {                                                                                          \
            (_p2apd)->primType = 3;                                                                \
            (_p2apd)->transType = skyTransType | 4;                                                                    \
        }                                                                                          \
        else if ((_flags & 0x10) == 0x10)                                                          \
        {                                                                                          \
            (_p2apd)->primType = 4;                                                                \
            (_p2apd)->transType = skyTransType;                                                                        \
        }                                                                                          \
        else if ((_flags & 8) == 8)                                                                \
        {                                                                                          \
            (_p2apd)->primType = 2;                                                                \
            (_p2apd)->transType = skyTransType | 0x10;                                                                 \
        }                                                                                          \
        else                                                                                       \
        {                                                                                          \
            (_p2apd)->primType = 1;                                                                \
            (_p2apd)->transType = skyTransType | 0x14;                                                                 \
        }                                                                                          \
                                                                                                   \
        if (_inF != SKYFRUSTUMINSIDE)                                                              \
            (_p2apd)->transType |= 2;                                                              \
    } while (0)

#define RpAtomicPS2AllMatModulateSetupMacro(_atomic, _p2apd)                                       \
    ((_p2apd)->matModulate =                                                                       \
         (RpGeometryGetFlags(RpAtomicGetGeometry(_atomic)) & rpGEOMETRYMODULATEMATERIALCOLOR) != 0)

/* The atomic's lighting: the world's global lights, then each local light of the sectors the atomic is in that reaches
 * its bounding sphere, once each (RWSRCGLOBAL(lightFrame)), as RenderWare's other drivers light an atomic. Name
 * invented after the other RpAtomicPS2All* helpers.
 * The scale's square root is the sqrt.s as an asm statement of its own, not rwSqrtMacro: the macro's do-while would
 * keep the comparison's zero after the root, where the game makes it before (it takes $f1 with the dot product in
 * $f0, the root $f2: 0x003C3360). The sqrt.s itself is one ee-gcc can't emit (its sqrtf is MIPS IV's encoding, which
 * the EE reads as c1 0x10044). TODO(#1509): RenderWare's form of this square root is unknown. */
#define RpAtomicPS2AllLightingSetupMacro(_p2apd)                                                   \
    MACRO_START                                                                                    \
    {                                                                                              \
        RpAtomic *_atomic = (RpAtomic *)(_p2apd)->sourceObject;                                    \
        RpGeometry *_geometry = RpAtomicGetGeometry(_atomic);                                      \
                                                                                                   \
        if (RpGeometryGetFlags(_geometry) & rpGEOMETRYLIGHT)                                       \
        {                                                                                          \
            SkyLightTransform _lighting;                                                           \
            RwMatrix *_ltm;                                                                        \
            RwLLLink *_curSector, *_endSector;                                                     \
                                                                                                   \
            RWSRCGLOBAL(lightFrame)++;                                                             \
            _ltm = RwFrameGetLTM(RpAtomicGetFrame(_atomic));                                       \
            RwMatrixInvert(&_lighting.matrix, _ltm);                                               \
            if ((rwMatrixGetFlags(_ltm) & rwMATRIXTYPEMASK) == rwMATRIXTYPEORTHONORMAL)            \
            {                                                                                      \
                _lighting.firstScale = 1.0f;                                                       \
                _lighting.secondScale = 1.0f;                                                      \
            }                                                                                      \
            else                                                                                   \
            {                                                                                      \
                RwReal _length2 = RwV3dDotProduct(&_lighting.matrix.at, &_lighting.matrix.at);     \
                RwReal _length;                                                                    \
                                                                                                   \
                MACRO_START                                                                        \
                {                                                                                  \
                    __asm__("sqrt.s %0, %1" : "=f"(_length) : "f"(_length2));                      \
                    _lighting.firstScale = _length;                                                \
                    if (_length > 0.0f)                                                            \
                        _lighting.secondScale = 1.0f / _length;                                    \
                    else                                                                           \
                        _lighting.secondScale = _length;                                           \
                }                                                                                  \
                MACRO_STOP;                                                                        \
            }                                                                                      \
            _lighting.surfaceProps =                                                               \
                &((const RpMesh *)((const RwUInt8 *)(_geometry->mesh + 1) +                        \
                                   _geometry->mesh->firstMeshOffset))->material->surfaceProps;     \
            _rpWorldForAllGlobalLights(SkyAddAtomicLight, &_lighting);                             \
                                                                                                   \
            _curSector = rwLinkListGetFirstLLLink(&_atomic->llWorldSectorsInAtomic);               \
            _endSector = rwLinkListGetTerminator(&_atomic->llWorldSectorsInAtomic);                \
            while (_curSector != _endSector)                                                       \
            {                                                                                      \
                RpTie *_tie = rwLLLinkGetData(_curSector, RpTie, lWorldSectorInAtomic);            \
                RwLLLink *_curLight, *_endLight;                                                   \
                                                                                                   \
                _curLight = rwLinkListGetFirstLLLink(&_tie->worldSector->lightsInWorldSector);     \
                _endLight = rwLinkListGetTerminator(&_tie->worldSector->lightsInWorldSector);      \
                while (_curLight != _endLight)                                                     \
                {                                                                                  \
                    RpLightTie *_lightTie = rwLLLinkGetData(_curLight, RpLightTie, lightInWorldSector); \
                                                                                                   \
                    if (_lightTie->light && _lightTie->light->lightFrame != RWSRCGLOBAL(lightFrame) && \
                        (rwObjectTestFlags(_lightTie->light, rpLIGHTLIGHTATOMICS)))                \
                    {                                                                              \
                        const RwV3d *_pos;                                                         \
                        const RwSphere *_sphere;                                                   \
                        RwV3d _distanceVector;                                                     \
                        RwReal _distanceSquare, _distance;                                         \
                                                                                                   \
                        _lightTie->light->lightFrame = RWSRCGLOBAL(lightFrame);                    \
                        _pos = RwMatrixGetPos(RwFrameGetLTM(RpLightGetFrame(_lightTie->light)));   \
                        _sphere = RpAtomicGetWorldBoundingSphere(_atomic);                         \
                        RwV3dSub(&_distanceVector, &_sphere->center, _pos);                        \
                        _distanceSquare = RwV3dDotProduct(&_distanceVector, &_distanceVector);     \
                        _distance = _sphere->radius + _lightTie->light->radius;                    \
                        if (_distanceSquare < _distance * _distance)                               \
                            SkyAddAtomicLight(_lightTie->light, &_lighting);                       \
                    }                                                                              \
                    _curLight = rwLLLinkGetNext(_curLight);                                        \
                }                                                                                  \
                _curSector = rwLLLinkGetNext(_curSector);                                          \
            }                                                                                      \
        }                                                                                          \
    }                                                                                              \
    MACRO_STOP

/* Handwritten: a quadword from four words (_w0 lowest) through three ppacw, an MMI instruction ee-gcc never emits
 * from C (0x003C34F8-0x003C3500), as the material uploads in ps2allmaterial.c are. Only the lowest word goes in as a
 * u_long: the game zero-extends it (0x003C34E0) and builds the 0x01000101 word with a lui and an ori around that
 * (0x003C34E8), which ee-gcc only splits so for a 32-bit constant. Macro name invented. */
#define MAKE128x32(_res, _w3, _w2, _w1, _w0)                                                       \
    MACRO_START                                                                                    \
    {                                                                                              \
        u_long _tmp;                                                                               \
        __asm__("ppacw %0, %0, %3\n\tppacw %1, %1, %5\n\tppacw %0, %0, %1"                         \
                : "=r"(_res), "=r"(_tmp)                                                           \
                : "0"(_w3), "r"(_w2), "1"(_w1), "r"((u_long)(_w0)));                               \
    }                                                                                              \
    MACRO_STOP

/* One quadword into the packet, as ADD_TO_PKT (ps2allbridge.h) does on the global packet pointer: a statement macro,
 * whose loop note keeps each store in its place, so the matrix copies load their first quadword last (0x003C3590).
 * Macro name invented. */
#define SkinAddQW(_pkt, _q)                                                                        \
    MACRO_START                                                                                    \
    {                                                                                              \
        *(_pkt)++ = (_q);                                                                          \
    }                                                                                              \
    MACRO_STOP

/* The matrices' VIF codes: STCYCL 1/1 and an UNPACK V4-32 of _numQW quadwords to VU1 memory 0x2BC, after a DMA tag
 * for them. Macro name invented. */
#define SkinAddUnpackTag(_pkt, _numQW)                                                             \
    MACRO_START                                                                                    \
    {                                                                                              \
        RwUInt128 _ltmp;                                                                           \
                                                                                                   \
        MAKE128x32(_ltmp, 0x6C0002BC | (((_numQW) & 0xFF) << 16), 0x01000101, 0,                     \
                   0x10000000 | (_numQW));                                                         \
        SkinAddQW(_pkt, _ltmp);                                                                    \
    }                                                                                              \
    MACRO_STOP

/* One matrix's four quadwords: a block, not a statement macro (its loop note would make the first load a barrier the
 * others wait for). Macro name invented. */
#define SkinAddMatrix(_pkt, _matrix)                                                               \
    {                                                                                              \
        RwUInt128 _q0 = ((const RwUInt128 *)(_matrix))[0];                                         \
        RwUInt128 _q1 = ((const RwUInt128 *)(_matrix))[1];                                         \
        RwUInt128 _q2 = ((const RwUInt128 *)(_matrix))[2];                                         \
        RwUInt128 _q3 = ((const RwUInt128 *)(_matrix))[3];                                         \
                                                                                                   \
        SkinAddQW(_pkt, _q0);                                                                      \
        SkinAddQW(_pkt, _q1);                                                                      \
        SkinAddQW(_pkt, _q2);                                                                      \
        SkinAddQW(_pkt, _q3);                                                                      \
    }

/* Every bone's matrix. Macro name invented. */
#define SkinAddMatrices(_pkt, _matrixArray, _numBones)                                             \
    MACRO_START                                                                                    \
    {                                                                                              \
        RwUInt32 _i;                                                                               \
                                                                                                   \
        for (_i = 0; _i < (_numBones); _i++, (_matrixArray)++)                                     \
            SkinAddMatrix(_pkt, _matrixArray);                                                     \
    }                                                                                              \
    MACRO_STOP

/* The frustum test as a function (inlined): the original keeps inFrustum on the stack and stores through its address
 * (0x003C3150), which the macro on &inFrustum doesn't (gcc keeps it in a register). Name invented. */
static inline void SkinAtomicPS2AllFrustumTest(RpAtomic *atomic, SkyFrustumTestResult *inFrustum)
{
    RpAtomicPS2AllFrustumTestMacro(atomic, inFrustum);
}

/* The skin pipelines' PS2All object setup callback (name unknown): the default atomic setup (nodePS2All.h's helpers in
 * order), lit by _rpSkinGlobals.lightingCallBack when one is set, then the bones' matrices (_rpSkinPrepareAtomicMatrix)
 * sent to VU1 memory 0x2BC with STCYCL 1/1 and an UNPACK V4-32. DefaultPipelinePS2.cpp's DefaultSkinAtomicPipelineSetup
 * is the game's copy of it.
 * The upload is statement macros nested in statement macros (SkinAddUnpackTag, SkinAddMatrices, SkinAddQW): their
 * loop notes weigh numBones' and numQW's uses so that global allocation gives them $fp and $s7 as the game has them
 * (0x003C2F2C, 0x003C3180), leaving the light loop's RWSRCGLOBAL address without a register (rebuilt in the loop,
 * 0x003C33DC); RpAtomicPS2AllMatModulateSetupMacro is an expression, so that the callback's address is scheduled into
 * its block (0x003C3298). TODO(#1505): the nesting is inferred from the register allocation, not from RenderWare's
 * headers.
 * The scale's square root is a statement macro of its own, as in ps2allatomic.c's lighting, which puts the 1/length
 * block before it (0x003C3330, its bc1t goes back).
 * The matrix loop's unrolled copies load the first quadword last (0x003C3590): each store is a statement macro of its
 * own (SkinAddQW), so the store chain through the moving packet pointer is cut by loop notes and the first load no
 * longer heads it, and SkinAddMatrix is a plain block, so its first load is no barrier. */
RwBool _rpSkinPS2AllObjectSetupCallBack(RxPS2AllPipeData *ps2AllPipeData, RwMatrix **transform)
{
    RpAtomic *atomic;
    RpSkin *skin;
    RwUInt32 numBones;
    SkyFrustumTestResult inFrustum;
    const RwMatrix *matrixArray;
    RwUInt32 numQW;

    atomic = (RpAtomic *)ps2AllPipeData->sourceObject;
    skin = *RPSKINGEOMETRYGETDATA(RpAtomicGetGeometry(atomic));
    numBones = skin->boneData.numBones;

    RpAtomicPS2AllGetMeshHeaderMeshCacheMacro(atomic, ps2AllPipeData);
    if (!ps2AllPipeData->meshHeader->numMeshes)
        return FALSE;

    RpAtomicPS2AllMorphSetupMacro(atomic, ps2AllPipeData);
    RpAtomicPS2AllObjInstanceTestMacro(atomic, ps2AllPipeData);
    RpAtomicPS2AllClearMacro(atomic);
    RpAtomicPS2AllTransformSetupMacro(atomic, transform);
    SkinAtomicPS2AllFrustumTest(atomic, &inFrustum);
    RpAtomicPS2AllPrimTypeTransTypeSetupMacro(ps2AllPipeData, inFrustum);
    RpAtomicPS2AllMatModulateSetupMacro(atomic, ps2AllPipeData);

    if (_rpSkinGlobals.lightingCallBack)
        _rpSkinGlobals.lightingCallBack(rpATOMIC, ps2AllPipeData->sourceObject);
    else
        RpAtomicPS2AllLightingSetupMacro(ps2AllPipeData);

    matrixArray = _rpSkinPrepareAtomicMatrix(atomic, skin);

    numQW = numBones * 4;
    _rwDMAOpenVIFPkt(0, numQW + 2);
    MACRO_START
    {
        RwUInt128 *pkt = _rwDMAPktPtr;

        SkinAddUnpackTag(pkt, numQW);
        SkinAddMatrices(pkt, matrixArray, numBones);
        _rwDMAPktPtr = pkt;
    }
    MACRO_STOP;

    return TRUE;
}
