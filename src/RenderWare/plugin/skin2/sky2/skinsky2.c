#include <rwcore.h>
#include <rpworld.h>
#include <rpskin.h>

#include "../skin.h"

/* The skin plugin's PS2 code between the PDS registry and RpPDS_G3_Skin_PS2AllInstanceCallBack (file name invented):
 * the bone matrices (0x003C2228), the weights' instancing and the atomic setup callback (0x003C2ED8, still asm). */

/* Handwritten: RenderWare's sky2 matrix products are VU0 macro-mode asm blocks (lqc2, vmulax/vmadday/vmaddz, sqc2),
 * which ee-gcc 2.95 never emits from C, as bamatrixapi.c's RwMatrixMultiply is; these are its .xyzw form, without the
 * flags. The two loops (0x003C2918, 0x003C29B8) are asm loops: their add/addi and three-operand mult are instructions
 * gcc doesn't emit (spimdisasm marks them handwritten). Macro names invented. */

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
        __asm__ __volatile__(".set noat\n\t"                                                                           \
                             "mult $1, %0, %1\n\t"                                                                     \
                             "add $5, %2, $0\n\t"                                                                      \
                             "add $4, %3, $0\n\t"                                                                      \
                             "add $3, %4, $0\n\t"                                                                      \
                             "add $1, $3, $1\n"                                                                        \
                             "1:\n\t"                                                                                  \
                             "lqc2 $vf1, 0x0($5)\n\t"                                                                  \
                             "lqc2 $vf2, 0x10($5)\n\t"                                                                 \
                             "lqc2 $vf3, 0x20($5)\n\t"                                                                 \
                             "lqc2 $vf4, 0x30($5)\n\t"                                                                 \
                             "lqc2 $vf5, 0x0($4)\n\t"                                                                  \
                             "lqc2 $vf6, 0x10($4)\n\t"                                                                 \
                             "lqc2 $vf7, 0x20($4)\n\t"                                                                 \
                             "lqc2 $vf8, 0x30($4)\n\t"                                                                 \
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
                             "sqc2 $vf9, 0x0($3)\n\t"                                                                  \
                             "sqc2 $vf10, 0x10($3)\n\t"                                                                \
                             "sqc2 $vf11, 0x20($3)\n\t"                                                                \
                             "sqc2 $vf12, 0x30($3)\n\t"                                                                \
                             "addi $3, $3, 0x40\n\t"                                                                   \
                             "add $5, $5, %1\n\t"                                                                      \
                             "add $4, $4, %1\n\t"                                                                      \
                             "bne $1, $3, 1b\n\t"                                                                      \
                             "nop\n\t"                                                                                 \
                             ".set at\n\t"                                                                             \
                             :                                                                                         \
                             : "r"(_num), "r"(sizeof(RwMatrix)), "r"(_src1), "r"(_src2), "r"(_dst)                     \
                             : "a0", "a1", "v1", "memory");                                                            \
    }                                                                                                                  \
    MACRO_STOP

/* _dst[i] = _src1[i] * _src2[i] * _post, for _num matrices */
#define SkinMatrixMultiplyArrayPostVU0(_dst, _src1, _src2, _post, _num)                                                \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        __asm__ __volatile__(".set noat\n\t"                                                                           \
                             "mult $1, %0, %1\n\t"                                                                     \
                             "add $5, %2, $0\n\t"                                                                      \
                             "add $4, %3, $0\n\t"                                                                      \
                             "add $2, %4, $0\n\t"                                                                      \
                             "lqc2 $vf13, 0x0(%5)\n\t"                                                                 \
                             "lqc2 $vf14, 0x10(%5)\n\t"                                                                \
                             "lqc2 $vf15, 0x20(%5)\n\t"                                                                \
                             "lqc2 $vf16, 0x30(%5)\n\t"                                                                \
                             "add $1, $2, $1\n"                                                                        \
                             "1:\n\t"                                                                                  \
                             "lqc2 $vf1, 0x0($5)\n\t"                                                                  \
                             "lqc2 $vf2, 0x10($5)\n\t"                                                                 \
                             "lqc2 $vf3, 0x20($5)\n\t"                                                                 \
                             "lqc2 $vf4, 0x30($5)\n\t"                                                                 \
                             "lqc2 $vf5, 0x0($4)\n\t"                                                                  \
                             "lqc2 $vf6, 0x10($4)\n\t"                                                                 \
                             "lqc2 $vf7, 0x20($4)\n\t"                                                                 \
                             "lqc2 $vf8, 0x30($4)\n\t"                                                                 \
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
                             "vmulax.xyzw ACC, $vf13, $vf9x\n\t"                                                       \
                             "vmadday.xyzw ACC, $vf14, $vf9y\n\t"                                                      \
                             "vmaddz.xyzw $vf1, $vf15, $vf9z\n\t"                                                      \
                             "vmulax.xyzw ACC, $vf13, $vf10x\n\t"                                                      \
                             "vmadday.xyzw ACC, $vf14, $vf10y\n\t"                                                     \
                             "vmaddz.xyzw $vf2, $vf15, $vf10z\n\t"                                                     \
                             "vmulax.xyzw ACC, $vf13, $vf11x\n\t"                                                      \
                             "vmadday.xyzw ACC, $vf14, $vf11y\n\t"                                                     \
                             "vmaddz.xyzw $vf3, $vf15, $vf11z\n\t"                                                     \
                             "vmulax.xyzw ACC, $vf13, $vf12x\n\t"                                                      \
                             "vmadday.xyzw ACC, $vf14, $vf12y\n\t"                                                     \
                             "vmaddaz.xyzw ACC, $vf15, $vf12z\n\t"                                                     \
                             "vmaddw.xyzw $vf4, $vf16, $vf0w\n\t"                                                      \
                             "sqc2 $vf1, 0x0($2)\n\t"                                                                  \
                             "sqc2 $vf2, 0x10($2)\n\t"                                                                 \
                             "sqc2 $vf3, 0x20($2)\n\t"                                                                 \
                             "sqc2 $vf4, 0x30($2)\n\t"                                                                 \
                             "addi $2, $2, 0x40\n\t"                                                                   \
                             "add $5, $5, %1\n\t"                                                                      \
                             "add $4, $4, %1\n\t"                                                                      \
                             "bne $1, $2, 1b\n\t"                                                                      \
                             "nop\n\t"                                                                                 \
                             ".set at\n\t"                                                                             \
                             :                                                                                         \
                             : "r"(_num), "r"(sizeof(RwMatrix)), "r"(_src1), "r"(_src2), "r"(_dst), "r"(_post)         \
                             : "a0", "a1", "v0", "memory");                                                            \
    }                                                                                                                  \
    MACRO_STOP

/* _rpSkinPrepareAtomicMatrix (the d3d9 build's name; this one finds the hierarchy itself): the skin's bone matrices
 * in the aligned matrix cache, each bone's skin-to-bone matrix times its hierarchy matrix (in the atomic's space), or
 * identities when the atomic has no hierarchy (DefaultPipelinePS2.cpp and CarFXRenderer.cpp call it). Not matched
 * yet: the same code as the original but for two pairs of swapped callee-saved registers (numNodes and the
 * hierarchy's matrices are $s2/$s1 there, $s1/$s2 here; the matrix cache and the unrolled loop's counter $s7/$fp
 * there) and the alignment nops after the asm loops (725 instructions for 723). */
const RwMatrix *func_003C2228(RpAtomic *atomic, RpSkin *skin)
{
    RpHAnimHierarchy *hierarchy;
    RwMatrix *matrixArray;

    hierarchy = RPSKINATOMICGETDATA(atomic)->hierarchy;
    matrixArray = D_006011C0.alignedMatrixCache;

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
            RwInt32 i;

            nodeInfo = hierarchy->pNodeInfo;

            rwMatrixSetFlags(&inverseAtomicLTM, 0);
            rwMatrixSetFlags(&tempMatrix, 0);

            RwMatrixInvert(&inverseAtomicLTM, RwFrameGetLTM(RpAtomicGetFrame(atomic)));

            for (i = 0; i < numNodes; i++)
            {
                RwMatrix *ltm;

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

            rwMatrixSetFlags(&inverseAtomicLTM, 0);

            RwMatrixInvert(&inverseAtomicLTM, RwFrameGetLTM(RpAtomicGetFrame(atomic)));

            SkinMatrixMultiplyArrayPostVU0(matrixArray, skinToBone, hierarchyMatrices, &inverseAtomicLTM, numNodes);
        }
    }
    else
    {
        RwUInt32 numBones;
        RwUInt32 i;

        numBones = skin->boneData.numBones;

        for (i = 0; i < numBones; i++)
        {
            RwMatrixSetIdentity(&matrixArray[i]);
        }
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
