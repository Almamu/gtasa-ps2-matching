#include "bamatrix.h"
#include "baerr.h"

#include <math.h>

#define RWMATRIXGLOBAL(var) (RWPLUGINOFFSET(rwMatrixGlobals, RwEngineInstance, matrixModule.globalsOffset)->var)
#define RWMATRIXTOLERANCE (*RWPLUGINOFFSET(RwMatrixTolerance, &((rwMatrixGlobals *)RwEngineInstance)->tolerance, \
                                           matrixModule.globalsOffset))
#define rwMATRIXDEFAULTTOLERANCE 0.01f
/* RwMatrixQueryRotate: at or below this sine (and a cosine not above 0) the rotation is a half turn (real name
   unknown) */
#define rwMATRIXQUERYROTATEMINSINE ((RwReal)0.01)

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
extern RwMatrix *RwMatrixRotateOneMinusCosineSine(RwMatrix *matrix, const RwV3d *unitAxis, RwReal oneMinusCosine,
                                                  RwReal sine, RwOpCombineType combineOp);

RwBool RwEngineSetMatrixTolerances(const RwMatrixTolerance *tolerance);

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

/* The same multiply as an inline statement macro, for RwMatrixRotateOneMinusCosineSine's two products (0x334a60,
   0x334ae4): the game's registers there are this copy's, whose second flags word is the asm's first output, and not
   RwMatrixMultiply's. TODO(#1501): two copies of the asm that differ only in their operands' order, for gcc's register
   choice; one macro should do once the reason for the different allocation is known (RwMatrixTransform has one product
   each way, 0x335338 and 0x3353d4) */
#define RwMatrixMultiplyMacro(_dst, _src1, _src2) \
    do                                          \
    {                                           \
        RwUInt32 _flags1, _flags2;              \
                                                \
        __asm__ __volatile__(                   \
            "lqc2 $vf1, 0x0(%3)\n\t"            \
            "lqc2 $vf2, 0x10(%3)\n\t"           \
            "lqc2 $vf3, 0x20(%3)\n\t"           \
            "lqc2 $vf4, 0x30(%3)\n\t"           \
            "lwu %1, 0xc(%3)\n\t"               \
            "lqc2 $vf5, 0x0(%4)\n\t"            \
            "lqc2 $vf6, 0x10(%4)\n\t"           \
            "lqc2 $vf7, 0x20(%4)\n\t"           \
            "lqc2 $vf8, 0x30(%4)\n\t"           \
            "lwu %0, 0xc(%4)\n\t"               \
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
            "and %0, %0, %1\n\t"                \
            "sqc2 $vf9, 0x0(%2)\n\t"            \
            "sqc2 $vf10, 0x10(%2)\n\t"          \
            "sqc2 $vf11, 0x20(%2)\n\t"          \
            "sqc2 $vf12, 0x30(%2)\n\t"          \
            "sw %0, 0xc(%2)\n\t"                \
            : "=&r"(_flags1), "=&r"(_flags2)    \
            : "r"(_dst), "r"(_src1), "r"(_src2) \
            : "memory");                        \
    } while (0)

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

    RwV3dCrossProduct(&cross, my, mz);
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

#ifdef NONMATCHING
/* Near-miss (a few registers short of the original's 338 instructions): the axes' reciprocal lengths stay in vOuter's
   slot of the frame (0x40) and the dot products' absolute values in vInner's (0x50), as in the original, but gcc gives
   the at axis's scaled members and the cross products' reciprocals other registers (the original's f4 for vOuter.z at
   0x333d50, its f1 and f4 for the root and reciprocal at 0x333ef8) */
static RwMatrix *MatrixOrthoNormalize(RwMatrix *dst, const RwMatrix *src)
{
    RwV3d right, up, at, pos;
    RwV3d *vpU, *vpV, *vpW;
    RwReal recip;
    RwV3d vOuter, vInner;

    right = src->right;
    up = src->up;
    at = src->at;
    pos = src->pos;

    _rwV3dNormalizeMacro(vOuter.x, &right, &right);
    _rwV3dNormalizeMacro(vOuter.y, &up, &up);
    _rwV3dNormalizeMacro(vOuter.z, &at, &at);

    if (vOuter.x > 0)
    {
        if (vOuter.y > 0)
        {
            if (vOuter.z > 0)
            {
                vInner.x = RwV3dDotProduct(&up, &at);
                vInner.x = (vInner.x < 0) ? -vInner.x : vInner.x;
                vInner.y = RwV3dDotProduct(&right, &at);
                vInner.y = (vInner.y < 0) ? -vInner.y : vInner.y;
                vInner.z = RwV3dDotProduct(&right, &up);
                vInner.z = (vInner.z < 0) ? -vInner.z : vInner.z;

                if (vInner.x < vInner.y)
                {
                    if (vInner.x < vInner.z)
                    {
                        vpU = &up;
                        vpV = &at;
                        vpW = &right;
                    }
                    else
                    {
                        vpU = &right;
                        vpV = &up;
                        vpW = &at;
                    }
                }
                else
                {
                    if (vInner.y < vInner.z)
                    {
                        vpU = &at;
                        vpV = &right;
                        vpW = &up;
                    }
                    else
                    {
                        vpU = &right;
                        vpV = &up;
                        vpW = &at;
                    }
                }
            }
            else
            {
                vpU = &right;
                vpV = &up;
                vpW = &at;
            }
        }
        else
        {
            vpU = &at;
            vpV = &right;
            vpW = &up;
        }
    }
    else
    {
        vpU = &up;
        vpV = &at;
        vpW = &right;
    }

    RwV3dCrossProduct(vpW, vpU, vpV);
    _rwV3dNormalizeMacro(recip, vpW, vpW);

    RwV3dCrossProduct(vpV, vpW, vpU);
    _rwV3dNormalizeMacro(recip, vpV, vpV);

    dst->right = right;
    dst->up = up;
    dst->at = at;
    dst->pos = pos;
    rwMatrixSetFlags(dst, (rwMatrixGetFlags(dst) & ~(rwMATRIXTYPEMASK | rwMATRIXINTERNALIDENTITY)) |
                              rwMATRIXTYPEORTHONORMAL);

    return dst;
}
#else
extern RwMatrix *func_00333BC0(RwMatrix *dst, const RwMatrix *src);
#define MatrixOrthoNormalize func_00333BC0
#endif

#ifdef NONMATCHING
/* Near-miss (111 of 140 instructions by longest common run): the cofactors and the determinant are the original's, its
   zero test is on the determinant's bits (mfc1 and beqz, 0x334100), which only the integer read here gives; gcc copies
   that word once more than the original and returns dst from both arms of the test where the original sets it at the
   end (0x334238), and the first cofactor's loads come in another order (0x334080) */
static RwMatrix *MatrixInvertGeneric(RwMatrix *dst, const RwMatrix *src)
{
    RwReal det;
    RwReal recipDet;

    dst->right.x = src->up.y * src->at.z - src->up.z * src->at.y;
    dst->right.y = -(src->right.y * src->at.z - src->right.z * src->at.y);
    dst->right.z = src->right.y * src->up.z - src->right.z * src->up.y;

    det = dst->right.x * src->right.x + dst->right.y * src->up.x + dst->right.z * src->at.x;
    if (*(RwInt32 *)&det != 0)
        recipDet = ((RwReal)1) / det;
    else
        recipDet = (RwReal)1;

    dst->right.x *= recipDet;
    dst->right.y *= recipDet;
    dst->right.z *= recipDet;

    dst->up.x = (-(src->up.x * src->at.z - src->up.z * src->at.x)) * recipDet;
    dst->up.y = (src->right.x * src->at.z - src->right.z * src->at.x) * recipDet;
    dst->up.z = (-(src->right.x * src->up.z - src->right.z * src->up.x)) * recipDet;

    dst->at.x = (src->up.x * src->at.y - src->up.y * src->at.x) * recipDet;
    dst->at.y = (-(src->right.x * src->at.y - src->right.y * src->at.x)) * recipDet;
    dst->at.z = (src->right.x * src->up.y - src->right.y * src->up.x) * recipDet;

    dst->pos.x = -(src->pos.x * dst->right.x + src->pos.y * dst->up.x + src->pos.z * dst->at.x);
    dst->pos.y = -(src->pos.x * dst->right.y + src->pos.y * dst->up.y + src->pos.z * dst->at.y);
    dst->pos.z = -(src->pos.x * dst->right.z + src->pos.y * dst->up.z + src->pos.z * dst->at.z);

    rwMatrixSetFlags(dst, 0);

    return dst;
}
#else
extern RwMatrix *func_00334080(RwMatrix *dst, const RwMatrix *src);
#define MatrixInvertGeneric func_00334080
#endif

static RwMatrix *MatrixInvertOrthoNormalized(RwMatrix *dst, const RwMatrix *src)
{
    dst->right.x = src->right.x;
    dst->right.y = src->up.x;
    dst->right.z = src->at.x;
    dst->up.x = src->right.y;
    dst->up.y = src->up.y;
    dst->up.z = src->at.y;
    dst->at.x = src->right.z;
    dst->at.y = src->up.z;
    dst->at.z = src->at.z;

    dst->pos.x = -RwV3dDotProduct(&src->pos, &src->right);
    dst->pos.y = -RwV3dDotProduct(&src->pos, &src->up);
    dst->pos.z = -RwV3dDotProduct(&src->pos, &src->at);

    rwMatrixSetFlags(dst, rwMATRIXTYPEORTHONORMAL);

    return dst;
}

static const RwMatrix *MatrixQueryRotateDegenerateUnitAxis(const RwMatrix *matrix, RwV3d *unitAxis)
{
    RwV3d vTwoSinThetaAxis;
    RwReal recip;

    if (matrix->right.x > matrix->up.y)
    {
        if (matrix->right.x > matrix->at.z)
        {
            vTwoSinThetaAxis.x = matrix->right.x + ((RwReal)1);
            vTwoSinThetaAxis.x = vTwoSinThetaAxis.x + vTwoSinThetaAxis.x;
            vTwoSinThetaAxis.y = matrix->right.y + matrix->up.x;
            vTwoSinThetaAxis.z = matrix->right.z + matrix->at.x;
        }
        else
        {
            vTwoSinThetaAxis.z = matrix->at.z + ((RwReal)1);
            vTwoSinThetaAxis.z = vTwoSinThetaAxis.z + vTwoSinThetaAxis.z;
            vTwoSinThetaAxis.x = matrix->at.x + matrix->right.z;
            vTwoSinThetaAxis.y = matrix->at.y + matrix->up.z;
        }
    }
    else
    {
        if (matrix->up.y > matrix->at.z)
        {
            vTwoSinThetaAxis.y = matrix->up.y + ((RwReal)1);
            vTwoSinThetaAxis.y = vTwoSinThetaAxis.y + vTwoSinThetaAxis.y;
            vTwoSinThetaAxis.z = matrix->up.z + matrix->at.y;
            vTwoSinThetaAxis.x = matrix->up.x + matrix->right.y;
        }
        else
        {
            vTwoSinThetaAxis.z = matrix->at.z + ((RwReal)1);
            vTwoSinThetaAxis.z = vTwoSinThetaAxis.z + vTwoSinThetaAxis.z;
            vTwoSinThetaAxis.x = matrix->at.x + matrix->right.z;
            vTwoSinThetaAxis.y = matrix->at.y + matrix->up.z;
        }
    }

    _rwV3dNormalizeMacro(recip, unitAxis, &vTwoSinThetaAxis);

    return matrix;
}

static const RwMatrix *MatrixQueryRotate(const RwMatrix *matrix, RwV3d *unitAxis, RwReal *angle, RwV3d *center)
{
    RwReal nTwoCosTheta, nTwoSinTheta;
    RwV3d vTwoSinThetaAxis;
    RwReal nRadians;
    RwMatrix mISubMat;
    RwMatrix mISubMatInverse;

    rwMatrixInitialize(&mISubMat, rwMATRIXTYPENORMAL);
    rwMatrixInitialize(&mISubMatInverse, rwMATRIXTYPENORMAL);

    nTwoCosTheta = matrix->right.x + matrix->up.y + matrix->at.z - ((RwReal)1);
    vTwoSinThetaAxis.x = matrix->up.z - matrix->at.y;
    vTwoSinThetaAxis.y = matrix->at.x - matrix->right.z;
    vTwoSinThetaAxis.z = matrix->right.y - matrix->up.x;
    nTwoSinTheta = RwV3dLength(&vTwoSinThetaAxis);

    if (nTwoSinTheta > ((RwReal)0))
    {
        const RwReal recipLength = ((RwReal)1) / nTwoSinTheta;

        RwV3dScale(unitAxis, &vTwoSinThetaAxis, recipLength);
    }
    else
    {
        unitAxis->x = ((RwReal)0);
        unitAxis->y = ((RwReal)0);
        unitAxis->z = ((RwReal)0);
    }

    nRadians = (RwReal)RwATan2(nTwoSinTheta, nTwoCosTheta);
    *angle = nRadians * (((RwReal)180) / rwPI);

    if ((nTwoSinTheta <= rwMATRIXQUERYROTATEMINSINE) && (nTwoCosTheta <= ((RwReal)0)))
    {
        MatrixQueryRotateDegenerateUnitAxis(matrix, unitAxis);
    }

    RwMatrixSetIdentityMacro(&mISubMat);
    RwV3dSub(&mISubMat.right, &mISubMat.right, &matrix->right);
    RwV3dSub(&mISubMat.up, &mISubMat.up, &matrix->up);
    RwV3dSub(&mISubMat.at, &mISubMat.at, &matrix->at);
    rwMatrixSetFlags(&mISubMat, rwMatrixGetFlags(&mISubMatInverse) & ~rwMATRIXINTERNALIDENTITY);
    rwMatrixSetFlags(&mISubMatInverse, rwMatrixGetFlags(&mISubMat));

    MatrixInvertGeneric(&mISubMatInverse, &mISubMat);

    *center = mISubMatInverse.pos;
    RwV3dIncrementScaled(center, &mISubMatInverse.right, matrix->pos.x);
    RwV3dIncrementScaled(center, &mISubMatInverse.up, matrix->pos.y);
    RwV3dIncrementScaled(center, &mISubMatInverse.at, matrix->pos.z);

    return matrix;
}

RwMatrix *RwMatrixOptimize(RwMatrix *matrix, const RwMatrixTolerance *tolerance)
{
    RwBool normal, orthogonal, identity;
    RwUInt32 flags;

    if (!tolerance)
    {
        tolerance = &RWMATRIXTOLERANCE;
    }

    normal = tolerance->Normal >= _rwMatrixNormalError(matrix);
    orthogonal = tolerance->Orthogonal >= _rwMatrixOrthogonalError(matrix);
    identity = normal && orthogonal && tolerance->Identity >= _rwMatrixIdentityError(matrix);

    flags = rwMatrixGetFlags(matrix);

    if (normal)
    {
        flags |= rwMATRIXTYPENORMAL;
    }
    else
    {
        flags &= ~rwMATRIXTYPENORMAL;
    }

    if (orthogonal)
    {
        flags |= rwMATRIXTYPEORTHOGONAL;
    }
    else
    {
        flags &= ~rwMATRIXTYPEORTHOGONAL;
    }

    if (identity)
    {
        flags |= rwMATRIXINTERNALIDENTITY;
    }
    else
    {
        flags &= ~rwMATRIXINTERNALIDENTITY;
    }

    rwMatrixSetFlags(matrix, flags);

    return matrix;
}

RwMatrix *RwMatrixMultiply(RwMatrix *dst, const RwMatrix *src1, const RwMatrix *src2)
{
    RwMatrixMultiplyVU0(dst, src1, src2);

    return dst;
}

RwMatrix *RwMatrixRotateOneMinusCosineSine(RwMatrix *matrix, const RwV3d *unitAxis, RwReal oneMinusCosine, RwReal sine,
                                           RwOpCombineType combineOp)
{
    RwMatrix mRotate;
    RwMatrix mLocal;
    RwV3d vLeading;
    RwV3d vScaled;
    RwV3d vCrossed;

    vLeading.x = ((RwReal)1) - (unitAxis->x * unitAxis->x);
    vLeading.y = ((RwReal)1) - (unitAxis->y * unitAxis->y);
    vLeading.z = ((RwReal)1) - (unitAxis->z * unitAxis->z);
    RwV3dScale(&vLeading, &vLeading, oneMinusCosine);
    vCrossed.x = unitAxis->y * unitAxis->z;
    vCrossed.y = unitAxis->z * unitAxis->x;
    vCrossed.z = unitAxis->x * unitAxis->y;
    RwV3dScale(&vCrossed, &vCrossed, oneMinusCosine);
    RwV3dScale(&vScaled, unitAxis, sine);

    mRotate.right.x = ((RwReal)1) - vLeading.x;
    mRotate.right.y = vCrossed.z + vScaled.z;
    mRotate.right.z = vCrossed.y - vScaled.y;

    mRotate.up.x = vCrossed.z - vScaled.z;
    mRotate.up.y = ((RwReal)1) - vLeading.y;
    mRotate.up.z = vCrossed.x + vScaled.x;

    mRotate.at.x = vCrossed.y + vScaled.y;
    mRotate.at.y = vCrossed.x - vScaled.x;
    mRotate.at.z = ((RwReal)1) - vLeading.z;

    mRotate.pos.x = ((RwReal)0);
    mRotate.pos.y = ((RwReal)0);
    mRotate.pos.z = ((RwReal)0);
    rwMatrixSetFlags(&mRotate, rwMATRIXTYPEORTHONORMAL);

    switch (combineOp)
    {
    case rwCOMBINEREPLACE:
        RwMatrixCopy(matrix, &mRotate);
        break;
    case rwCOMBINEPRECONCAT:
        RwMatrixMultiplyMacro(&mLocal, &mRotate, matrix);
        RwMatrixCopy(matrix, &mLocal);
        break;
    case rwCOMBINEPOSTCONCAT:
        RwMatrixMultiplyMacro(&mLocal, matrix, &mRotate);
        RwMatrixCopy(matrix, &mLocal);
        break;
    default:
        RWERRORCORE((E_RW_BADPARAM, "Invalid combination type"));
        matrix = NULL;
        break;
    }

    return matrix;
}

/* Near-miss (56 of 93): the identity test masks the optimisations first, so the game's and of the masked flags with
   them (0x334bd0) and its src kept in $a1 come out; but the game reads the flags ahead of the optimisations' word and
   copies dst to $s0 first (0x334bb4), and the inlined MatrixInvertOrthoNormalized's floats get other registers
   (0x334c54) */
RwMatrix *RwMatrixInvert(RwMatrix *dst, const RwMatrix *src)
{
    RwInt32 flags = rwMatrixGetFlags(src);

    if ((RWMATRIXGLOBAL(matrixOptimizations) & rwMATRIXOPTIMIZE_IDENTITY) & flags)
    {
        RwMatrixCopy(dst, src);
    }
    else if ((flags & rwMATRIXTYPEMASK) == rwMATRIXTYPEORTHONORMAL)
    {
        MatrixInvertOrthoNormalized(dst, src);
    }
    else
    {
        MatrixInvertGeneric(dst, src);
    }
    return dst;
}

RwMatrix *RwMatrixScale(RwMatrix *matrix, const RwV3d *scale, RwOpCombineType combineOp)
{
    switch (combineOp)
    {
    case rwCOMBINEREPLACE:
        RwMatrixSetIdentityMacro(matrix);
        matrix->right.x = scale->x;
        matrix->up.y = scale->y;
        matrix->at.z = scale->z;
        break;
    case rwCOMBINEPRECONCAT:
        RwV3dScale(&matrix->right, &matrix->right, scale->x);
        RwV3dScale(&matrix->up, &matrix->up, scale->y);
        RwV3dScale(&matrix->at, &matrix->at, scale->z);
        break;
    case rwCOMBINEPOSTCONCAT:
        matrix->right.x = matrix->right.x * scale->x;
        matrix->right.y = matrix->right.y * scale->y;
        matrix->right.z = matrix->right.z * scale->z;
        matrix->up.x = matrix->up.x * scale->x;
        matrix->up.y = matrix->up.y * scale->y;
        matrix->up.z = matrix->up.z * scale->z;
        matrix->at.x = matrix->at.x * scale->x;
        matrix->at.y = matrix->at.y * scale->y;
        matrix->at.z = matrix->at.z * scale->z;
        matrix->pos.x = matrix->pos.x * scale->x;
        matrix->pos.y = matrix->pos.y * scale->y;
        matrix->pos.z = matrix->pos.z * scale->z;
        break;
    default:
        RWERRORCORE((E_RW_BADPARAM, "Invalid combination type"));
        matrix = NULL;
        break;
    }

    rwMatrixSetFlags(matrix, rwMatrixGetFlags(matrix) & ~(rwMATRIXTYPEORTHONORMAL | rwMATRIXINTERNALIDENTITY));

    return matrix;
}

RwMatrix *RwMatrixTranslate(RwMatrix *matrix, const RwV3d *translation, RwOpCombineType combineOp)
{
    switch (combineOp)
    {
    case rwCOMBINEREPLACE:
        RwMatrixSetIdentityMacro(matrix);
        matrix->pos.x = translation->x;
        matrix->pos.y = translation->y;
        matrix->pos.z = translation->z;
        break;
    case rwCOMBINEPRECONCAT:
        matrix->pos.x += translation->x * matrix->right.x + translation->y * matrix->up.x + translation->z * matrix->at.x;
        matrix->pos.y += translation->x * matrix->right.y + translation->y * matrix->up.y + translation->z * matrix->at.y;
        matrix->pos.z += translation->x * matrix->right.z + translation->y * matrix->up.z + translation->z * matrix->at.z;
        break;
    case rwCOMBINEPOSTCONCAT:
        matrix->pos.x += translation->x;
        matrix->pos.y += translation->y;
        matrix->pos.z += translation->z;
        break;
    default:
        RWERRORCORE((E_RW_BADPARAM, "Invalid combination type"));
        matrix = NULL;
        break;
    }

    rwMatrixSetFlags(matrix, rwMatrixGetFlags(matrix) & ~rwMATRIXINTERNALIDENTITY);

    return matrix;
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
    return MatrixOrthoNormalize(dst, src);
}

const RwMatrix *RwMatrixQueryRotate(const RwMatrix *matrix, RwV3d *axis, RwReal *angle, RwV3d *center)
{
    return MatrixQueryRotate(matrix, axis, angle, center);
}

/* Near-miss (59 of 61 instructions with -ffast-math, which the game's bare sqrt.s needs): the game keeps combineOp's
   copy to $s1 in the prologue and fills the axis test's delay slot with the else arm's copy of the root (0x335510);
   here reorg moves that copy into the slot instead, which also drops the two alignment nops. The do { } while (0)
   blocks stand for RenderWare 3.6 MACRO_START/MACRO_STOP statement macros (the length and its inverse square root),
   as RwV3dScale is one: the outer one keeps the angle's scale in the prologue (0x3354c4), and without the inner one
   the axis's scale isn't kept below the test */
RwMatrix *RwMatrixRotate(RwMatrix *matrix, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp)
{
    RwV3d unitAxis;
    RwReal sinVal, oneMinusCosVal;
    RwReal radians;
    RwReal recip;

    radians = angle * (rwPI / ((RwReal)180));

    do
    {
        RwReal length2 = RwV3dDotProduct(axis, axis);

        do
        {
            RwReal root = sqrtf(length2);

            if (root > (RwReal)0)
                recip = ((RwReal)1) / root;
            else
                recip = root;
        } while (0);
    } while (0);

    RwV3dScale(&unitAxis, axis, recip);

    sinVal = (RwReal)sinf(radians);
    oneMinusCosVal = ((RwReal)1) - (RwReal)cosf(radians);

    RwMatrixRotateOneMinusCosineSine(matrix, &unitAxis, oneMinusCosVal, sinVal, combineOp);

    return matrix;
}

/* Near-miss (110 of 112 instructions): the pre-concatenation's product has RwMatrixRotateOneMinusCosineSine's
   registers (flags $v0/$v1, 0x335338: TODO(#1501), the second copy of the multiply asm); the game copies the
   post-concatenation's product back through $a0 (0x335438) where gcc picks $a1 */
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

        RwMatrixMultiplyMacro(&tmpMat, transform, matrix);
        RwMatrixCopy(matrix, &tmpMat);
        break;
    }
    case rwCOMBINEPOSTCONCAT:
    {
        RwMatrix tmpMat;

        RwMatrixMultiply(&tmpMat, matrix, transform);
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
