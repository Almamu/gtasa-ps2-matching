#include "bamatrix.h"
#include "baerr.h"

#include <math.h>

#define RWMATRIXGLOBAL(var) (RWPLUGINOFFSET(rwMatrixGlobals, RwEngineInstance, matrixModule.globalsOffset)->var)
#define RWMATRIXTOLERANCE (*RWPLUGINOFFSET(RwMatrixTolerance, &((rwMatrixGlobals *)RwEngineInstance)->tolerance, \
                                           matrixModule.globalsOffset))
#define rwMATRIXDEFAULTTOLERANCE 0.01f

enum
{
    rwMATRIXOPTIMIZE_IDENTITY = rwMATRIXINTERNALIDENTITY,
    rwMATRIXALIGNMENT = 16,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwID_COREPLUGIN = 1
};

#define E_RW_BADPARAM 0x80000003

extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);

#define _rwerror func_003331D8
#define RwErrorSet func_003332A0

extern RwModuleInfo matrixModule;
extern RwInt32 _rwMatrixFreeListBlockSize;
extern RwInt32 _rwMatrixFreeListPreallocBlocks;
extern RwFreeList matrixFreeList;
extern RwMatrix *func_00333BC0(RwMatrix *dst, const RwMatrix *src);
extern const RwMatrix *func_00334428(const RwMatrix *matrix, RwV3d *axis, RwReal *angle, RwV3d *center);

extern RwMatrix *RwMatrixRotateOneMinusCosineSine(RwMatrix *matrix, const RwV3d *unitAxis, RwReal oneMinusCosine,
                                                  RwReal sine, RwOpCombineType combineOp);

RwBool RwEngineSetMatrixTolerances(const RwMatrixTolerance *tolerance);

static void MatrixMultiply(RwMatrix *dstMat, const RwMatrix *matA, const RwMatrix *matB)
{
    dstMat->right.x = ( (matA->right.x * matB->right.x) +
                        (matA->right.y * matB->up.x) +
                        (matA->right.z * matB->at.x) );
    dstMat->right.y = ( (matA->right.x * matB->right.y) +
                        (matA->right.y * matB->up.y) +
                        (matA->right.z * matB->at.y) );
    dstMat->right.z = ( (matA->right.x * matB->right.z) +
                        (matA->right.y * matB->up.z) +
                        (matA->right.z * matB->at.z) );

    dstMat->up.x = ( (matA->up.x * matB->right.x) +
                     (matA->up.y * matB->up.x) +
                     (matA->up.z * matB->at.x) );
    dstMat->up.y = ( (matA->up.x * matB->right.y) +
                     (matA->up.y * matB->up.y) +
                     (matA->up.z * matB->at.y) );
    dstMat->up.z = ( (matA->up.x * matB->right.z) +
                     (matA->up.y * matB->up.z) +
                     (matA->up.z * matB->at.z) );

    dstMat->at.x = ( (matA->at.x * matB->right.x) +
                     (matA->at.y * matB->up.x) +
                     (matA->at.z * matB->at.x) );
    dstMat->at.y = ( (matA->at.x * matB->right.y) +
                     (matA->at.y * matB->up.y) +
                     (matA->at.z * matB->at.y) );
    dstMat->at.z = ( (matA->at.x * matB->right.z) +
                     (matA->at.y * matB->up.z) +
                     (matA->at.z * matB->at.z) );

    dstMat->pos.x = ( (matA->pos.x * matB->right.x) +
                      (matA->pos.y * matB->up.x) +
                      (matA->pos.z * matB->at.x) +
                      matB->pos.x );
    dstMat->pos.y = ( (matA->pos.x * matB->right.y) +
                      (matA->pos.y * matB->up.y) +
                      (matA->pos.z * matB->at.y) +
                      matB->pos.y );
    dstMat->pos.z = ( (matA->pos.x * matB->right.z) +
                      (matA->pos.y * matB->up.z) +
                      (matA->pos.z * matB->at.z) +
                      matB->pos.z );
}

RwBool _rwMatrixSetMultFn(rwMatrixMultFn multMat)
{
    if (!multMat)
    {
        multMat = MatrixMultiply;
    }

    RWMATRIXGLOBAL(multMatrix) = multMat;

    return TRUE;
}

RwBool _rwMatrixSetOptimizations(RwInt32 optimizeFlags)
{
    RWMATRIXGLOBAL(matrixOptimizations) = optimizeFlags;

    return TRUE;
}

RwReal _rwMatrixDeterminant(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *mx = &matrix->right;
    const RwV3d *my = &matrix->up;
    const RwV3d *mz = &matrix->at;
    RwV3d cross;

    /* RenderWare 3.6's RwV3dCrossProduct is a MACRO_START/MACRO_STOP statement (do { } while (0)); the header's
       (Android's) is an expression. Its loop notes keep the products' stores ahead of the dot product's loads
       (0x335638). TODO(#1428): give rwplcore.h's statement macros RenderWare's MACRO_START/MACRO_STOP form */
    do
    {
        RwV3dCrossProduct(&cross, my, mz);
    } while (0);
    result = RwV3dDotProduct(&cross, mx);

    return result;
}

RwReal _rwMatrixNormalError(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *x = &matrix->right;
    const RwV3d *y = &matrix->up;
    const RwV3d *z = &matrix->at;
    RwV3d dot;

    dot.x = RwV3dDotProduct(x, x) - ((RwReal)1);
    dot.y = RwV3dDotProduct(y, y) - ((RwReal)1);
    dot.z = RwV3dDotProduct(z, z) - ((RwReal)1);
    result = RwV3dDotProduct(&dot, &dot);

    return result;
}

RwReal _rwMatrixOrthogonalError(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *mx = &matrix->right;
    const RwV3d *my = &matrix->up;
    const RwV3d *mz = &matrix->at;
    RwV3d dot;

    dot.x = RwV3dDotProduct(my, mz);
    dot.y = RwV3dDotProduct(mz, mx);
    dot.z = RwV3dDotProduct(mx, my);
    result = RwV3dDotProduct(&dot, &dot);

    return result;
}

RwReal _rwMatrixIdentityError(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *mx = &matrix->right;
    const RwV3d *my = &matrix->up;
    const RwV3d *mz = &matrix->at;
    const RwV3d *mw = &matrix->pos;
    RwReal error_x;
    RwReal error_y;
    RwReal error_z;
    RwReal error_w;

    /* The three differences from 1 bracketed alike: their bracket nodes put VC6's scheduler region edge where the
     * original's at.x and up.x copies show it (docs/symptoms/2026-11-13-1532-*); bare, those copies come one multiply
     * early. Only the first one moves anything; the y and z ones compile the same either way (#2274) */
    error_x = (mx->x - ((RwReal)1));
    error_x = error_x * error_x + mx->y * mx->y + mx->z * mx->z;

    error_y = (my->y - ((RwReal)1));
    error_y = my->x * my->x + error_y * error_y + my->z * my->z;

    error_z = (mz->z - ((RwReal)1));
    error_z = mz->x * mz->x + mz->y * mz->y + error_z * error_z;

    /* Written out: RwV3dDotProduct(mw, mw) brackets each product, and VC6 schedules those differently from the
       original */
    error_w = mw->x * mw->x + mw->y * mw->y + mw->z * mw->z;

    result = error_x + error_y + error_z + error_w;

    return result;
}

void *_rwMatrixClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWMATRIXGLOBAL(matrixFreeList))
    {
        RwFreeListDestroy(RWMATRIXGLOBAL(matrixFreeList));
        RWMATRIXGLOBAL(matrixFreeList) = NULL;
    }

    matrixModule.numInstances--;

    return instance;
}

void RwMatrixSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwMatrixFreeListBlockSize = blockSize;
    _rwMatrixFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rwMatrixOpen(void *instance, RwInt32 offset, RwInt32 size)
{

    matrixModule.globalsOffset = offset;

    RWMATRIXGLOBAL(matrixFreeList) =
        RwFreeListCreateAndPreallocateSpace(sizeof(RwMatrix), _rwMatrixFreeListBlockSize, rwMATRIXALIGNMENT,
                                            _rwMatrixFreeListPreallocBlocks, &matrixFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_MATRIX);
    if (!RWMATRIXGLOBAL(matrixFreeList))
    {
        instance = NULL;
    }
    else
    {
        static const RwMatrixTolerance defaultTolerance = {
            rwMATRIXDEFAULTTOLERANCE, rwMATRIXDEFAULTTOLERANCE, rwMATRIXDEFAULTTOLERANCE
        };
        RwMatrixTolerance tolerance = defaultTolerance;
        RWMATRIXGLOBAL(matrixOptimizations) = rwMATRIXOPTIMIZE_IDENTITY;
        RWMATRIXGLOBAL(multMatrix) = MatrixMultiply;
        RwEngineSetMatrixTolerances(&tolerance);
        matrixModule.numInstances++;
    }

    return instance;
}

RwBool RwEngineGetMatrixTolerances(RwMatrixTolerance *const tolerance)
{
    *tolerance = RWMATRIXTOLERANCE;

    return TRUE;
}

RwBool RwEngineSetMatrixTolerances(const RwMatrixTolerance *const tolerance)
{
    RWMATRIXTOLERANCE = *tolerance;

    return TRUE;
}

RwMatrix *RwMatrixUpdate(RwMatrix *matrix)
{
    rwMatrixSetFlags(matrix, rwMatrixGetFlags(matrix) & ~(rwMATRIXINTERNALIDENTITY | rwMATRIXTYPEORTHONORMAL));

    return matrix;
}

RwBool RwMatrixDestroy(RwMatrix *matrix)
{
    RWSRCGLOBAL(memoryFree)(RWMATRIXGLOBAL(matrixFreeList), matrix);

    return TRUE;
}

RwMatrix *RwMatrixCreate(void)
{
    RwMatrix *matrix;

    matrix = (RwMatrix *)RWSRCGLOBAL(memoryAlloc)(RWMATRIXGLOBAL(matrixFreeList), rwMEMHINTDUR_EVENT | rwID_MATRIX);
    if (matrix)
    {
        rwMatrixSetFlags(matrix, rwMATRIXTYPEORTHONORMAL);
        RwMatrixSetIdentityMacro(matrix);
    }

    return matrix;
}

RwMatrix *RwMatrixOrthoNormalize(RwMatrix *dst, const RwMatrix *src)
{
    return func_00333BC0(dst, src);
}

const RwMatrix *RwMatrixQueryRotate(const RwMatrix *matrix, RwV3d *axis, RwReal *angle, RwV3d *center)
{
    return func_00334428(matrix, axis, angle, center);
}

/* Near-miss (59 of 61 instructions, compiled with -ffast-math, which the game's bare sqrt.s needs; the unit doesn't
   use it yet): the game keeps combineOp's copy to $s1 in the prologue and fills the axis test's delay slot with the
   else arm's copy of the root (0x335510); here reorg moves that copy into the slot instead, which also drops the two
   alignment nops. The do { } while (0) blocks are RenderWare 3.6's
   MACRO_START/MACRO_STOP statement macros (its inverse square root and RwV3dScale): without them the labels lose
   their alignment and the scale isn't kept below the test */
RwMatrix *RwMatrixRotate(RwMatrix *matrix, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp)
{
    RwV3d unitAxis;
    RwReal sinVal, oneMinusCosVal;
    RwReal radians;
    RwReal recip;

    radians = angle * (rwPI / ((RwReal)180));

    {
        RwReal length2 = RwV3dDotProduct(axis, axis);
        RwReal root = sqrtf(length2);

        do
        {
            if (root > (RwReal)0)
                recip = ((RwReal)1) / root;
            else
                recip = root;
        } while (0);
    }

    do
    {
        RwV3dScale(&unitAxis, axis, recip);
    } while (0);

    sinVal = (RwReal)sinf(radians);
    oneMinusCosVal = ((RwReal)1) - (RwReal)cosf(radians);

    RwMatrixRotateOneMinusCosineSine(matrix, &unitAxis, oneMinusCosVal, sinVal, combineOp);

    return matrix;
}

/* Handwritten: the body is VU0 macro-mode code (lqc2, vmulax/vmadday/vmaddz, sqc2: 0x335258), which ee-gcc 2.95 never
   emits from C, and its flags are read with lwu, which it doesn't use for a 32-bit load either; RenderWare's PS2 matrix
   multiply is an asm block, which RwMatrixTransform has inline too (0x335328, 0x3353C0). The flags of the product are
   the two inputs' flags ANDed, as on the PC */
#define RwMatrixMultiplyVU0(_dst, _src1, _src2) \
    do                                          \
    {                                           \
        RwUInt32 _flags1, _flags2;              \
                                                \
        __asm__ __volatile__(                   \
            "lqc2 $vf1, 0x0(%3)\n\t"            \
            "lqc2 $vf2, 0x10(%3)\n\t"           \
            "lqc2 $vf3, 0x20(%3)\n\t"           \
            "lqc2 $vf4, 0x30(%3)\n\t"           \
            "lwu %0, 0xc(%3)\n\t"               \
            "lqc2 $vf5, 0x0(%4)\n\t"            \
            "lqc2 $vf6, 0x10(%4)\n\t"           \
            "lqc2 $vf7, 0x20(%4)\n\t"           \
            "lqc2 $vf8, 0x30(%4)\n\t"           \
            "lwu %1, 0xc(%4)\n\t"               \
            "vmulax.xyz ACC, $vf5, $vf1x\n\t"   \
            "vmadday.xyz ACC, $vf6, $vf1y\n\t"  \
            "vmaddz.xyz $vf9, $vf7, $vf1z\n\t"  \
            "vmulax.xyz ACC, $vf5, $vf2x\n\t"   \
            "vmadday.xyz ACC, $vf6, $vf2y\n\t"  \
            "vmaddz.xyz $vf10, $vf7, $vf2z\n\t" \
            "vmulax.xyz ACC, $vf5, $vf3x\n\t"   \
            "vmadday.xyz ACC, $vf6, $vf3y\n\t"  \
            "vmaddz.xyz $vf11, $vf7, $vf3z\n\t" \
            "vmulax.xyz ACC, $vf5, $vf4x\n\t"   \
            "vmadday.xyz ACC, $vf6, $vf4y\n\t"  \
            "vmaddaz.xyz ACC, $vf7, $vf4z\n\t"  \
            "vmaddw.xyz $vf12, $vf8, $vf0w\n\t" \
            "and %1, %1, %0\n\t"                \
            "sqc2 $vf9, 0x0(%2)\n\t"            \
            "sqc2 $vf10, 0x10(%2)\n\t"          \
            "sqc2 $vf11, 0x20(%2)\n\t"          \
            "sqc2 $vf12, 0x30(%2)\n\t"          \
            "sw %1, 0xc(%2)\n\t"                \
            : "=&r"(_flags1), "=&r"(_flags2)    \
            : "r"(_dst), "r"(_src1), "r"(_src2) \
            : "memory");                        \
    } while (0)

RwMatrix *RwMatrixMultiply(RwMatrix *dst, const RwMatrix *src1, const RwMatrix *src2)
{
    RwMatrixMultiplyVU0(dst, src1, src2);

    return dst;
}

/* Near-miss (106 of 112 instructions): the game gives the pre-concatenation's product flags $v0/$v1 (0x335338) and
   copies the post-concatenation's product back through $a0 (0x3353E0); here they are $v1/$v0 and $a1. Only the
   registers gcc picks for the multiply's flags and the copy differ */
RwMatrix *RwMatrixTransform(RwMatrix *matrix, const RwMatrix *transform, RwOpCombineType combineOp)
{
    switch (combineOp)
    {
    case rwCOMBINEREPLACE:
        RwMatrixCopy(matrix, transform);
        break;
    case rwCOMBINEPRECONCAT:
    {
        RwMatrix tmpMat;

        RwMatrixMultiplyVU0(&tmpMat, transform, matrix);
        RwMatrixCopy(matrix, &tmpMat);
        break;
    }
    case rwCOMBINEPOSTCONCAT:
    {
        RwMatrix tmpMat;

        RwMatrixMultiplyVU0(&tmpMat, matrix, transform);
        RwMatrixCopy(matrix, &tmpMat);
        break;
    }
    default:
        RWERRORCORE((E_RW_BADPARAM, "Invalid combination type"));
        matrix = NULL;
        break;
    }

    return matrix;
}
