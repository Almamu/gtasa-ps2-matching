#include "bamatrix.h"
#include "baerr.h"
#include "bamemory.h"

#include <math.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/plcore/bamatrix.c#1 $";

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

extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);


RwModuleInfo matrixModule;
RwInt32 _rwMatrixFreeListBlockSize = 256;
RwInt32 _rwMatrixFreeListPreallocBlocks = 1;
/* (0x824FC0) */
RwFreeList matrixFreeList;
extern RwMatrix *RwMatrixRotateOneMinusCosineSine(RwMatrix *matrix, const RwV3d *unitAxis, RwReal oneMinusCosine,
                                                  RwReal sine, RwOpCombineType combineOp);

/* Handwritten: the body is VU0 macro-mode code (lqc2, vmulax/vmadday/vmaddz, sqc2: 0x335258), which ee-gcc 2.95 never
   emits from C; RenderWare's PS2 matrix multiply is an asm block, which RwMatrixTransform has inline too
   (0x335328, 0x3353C0). The flags of the product are the two inputs' flags ANDed, as on the PC. The lwu instructions
   alone are not evidence of handwritten code: this compiler emits them for unsigned 32-bit loads widened to 64 bits.
   TODO(#1501): the original asm boundaries are unknown. The final position and flags stores are separate blocks so
   _flags1 dies before RwMatrixTransform copies the product (0x335438). In one block gcc's local allocator extends
   this unused output's lifetime through the first quadword copy and chooses $a1 instead of the game's $a0. Keeping
   the two final stores together instead swaps the destination and _flags2 registers. Recover the original wrapper
   rather than treating this allocator workaround as evidence of its source structure. */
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
            : "=&r"(_flags1), "=&r"(_flags2)    \
            : "r"(_dst), "r"(_src1), "r"(_src2) \
            : "memory");                        \
        __asm__ __volatile__(                   \
            "sqc2 $vf12, 0x30(%0)\n\t"          \
            : : "r"(_dst) : "memory");           \
        __asm__ __volatile__(                   \
            "sw %1, 0xc(%0)\n\t"                \
            : : "r"(_dst), "r"(_flags2)          \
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
     * early. Only the first one moves anything; the y and z ones compile the same either way (PC #2274) */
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

/* The dot products go round the axes (up.at, at.right, right.up: the products' operand order at 0x333dc4), and the
   flags are set and cleared in two steps (ori before and, 0x334068) */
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
                vInner.y = RwV3dDotProduct(&at, &right);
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
    rwMatrixSetFlags(dst, rwMatrixGetFlags(dst) | rwMATRIXTYPEORTHONORMAL);
    rwMatrixSetFlags(dst, rwMatrixGetFlags(dst) & ~rwMATRIXINTERNALIDENTITY);

    return dst;
}

/* The 3x3 inverse by cofactors, as a statement macro: rwplcore.h's rwMat03Inv, which the PC bamatrix.c's
   MatrixInvertGeneric uses too (defined here, the one file of this build that uses it). Its zero test is on the
   determinant's bits (mfc1 and beqz, 0x334100). Inside the macro's do/while every reference counts twice, which
   colours the up.y load of right.x before the right.y cofactor (f4/f3/f2, 0x334080), and the loop notes keep
   `return dst`'s copy in the translation (0x334238) */
#define rwMat03Inv(_d00, _d01, _d02, _d10, _d11, _d12, _d20, _d21, _d22,                                  \
                   _s00, _s01, _s02, _s10, _s11, _s12, _s20, _s21, _s22)                                  \
    MACRO_START                                                                                         \
    {                                                                                                   \
        RwSplitBits _det;                                                                               \
        RwReal _recip;                                                                                  \
                                                                                                        \
        (_d00) = (_s11) * (_s22) - (_s12) * (_s21);                                                     \
        (_d01) = -((_s01) * (_s22) - (_s02) * (_s21));                                                  \
        (_d02) = (_s01) * (_s12) - (_s02) * (_s11);                                                     \
                                                                                                        \
        _det.nReal = (_d00) * (_s00) + (_d01) * (_s10) + (_d02) * (_s20);                               \
        if (_det.nInt != 0)                                                                             \
            _recip = ((RwReal)1) / _det.nReal;                                                          \
        else                                                                                            \
            _recip = (RwReal)1;                                                                         \
                                                                                                        \
        (_d00) *= _recip;                                                                               \
        (_d01) *= _recip;                                                                               \
        (_d02) *= _recip;                                                                               \
                                                                                                        \
        (_d10) = (-((_s10) * (_s22) - (_s12) * (_s20))) * _recip;                                       \
        (_d11) = ((_s00) * (_s22) - (_s02) * (_s20)) * _recip;                                          \
        (_d12) = (-((_s00) * (_s12) - (_s02) * (_s10))) * _recip;                                       \
                                                                                                        \
        (_d20) = ((_s10) * (_s21) - (_s11) * (_s20)) * _recip;                                          \
        (_d21) = (-((_s00) * (_s21) - (_s01) * (_s20))) * _recip;                                       \
        (_d22) = ((_s00) * (_s11) - (_s01) * (_s10)) * _recip;                                          \
    }                                                                                                   \
    MACRO_STOP

static RwMatrix *MatrixInvertGeneric(RwMatrix *dst, const RwMatrix *src)
{
    rwMat03Inv(dst->right.x, dst->right.y, dst->right.z,
               dst->up.x, dst->up.y, dst->up.z,
               dst->at.x, dst->at.y, dst->at.z,
               src->right.x, src->right.y, src->right.z,
               src->up.x, src->up.y, src->up.z,
               src->at.x, src->at.y, src->at.z);

    dst->pos.x = -(src->pos.x * dst->right.x + src->pos.y * dst->up.x + src->pos.z * dst->at.x);
    dst->pos.y = -(src->pos.x * dst->right.y + src->pos.y * dst->up.y + src->pos.z * dst->at.y);
    dst->pos.z = -(src->pos.x * dst->right.z + src->pos.y * dst->up.z + src->pos.z * dst->at.z);

    rwMatrixSetFlags(dst, 0);

    return dst;
}

/* Statement-macro form (name reconstructed): its loop-weighted references give the transpose and dot products
   the original floating registers when expanded inside rwMatrixInvertMacro (0x334C54-0x334CF4). */
#define MatrixInvertOrthoNormalizedMacro(_dst, _src)                                                   \
    MACRO_START                                                                                        \
    {                                                                                                  \
        (_dst)->right.x = (_src)->right.x;                                                             \
        (_dst)->right.y = (_src)->up.x;                                                                \
        (_dst)->right.z = (_src)->at.x;                                                                \
        (_dst)->up.x = (_src)->right.y;                                                                \
        (_dst)->up.y = (_src)->up.y;                                                                   \
        (_dst)->up.z = (_src)->at.y;                                                                   \
        (_dst)->at.x = (_src)->right.z;                                                                \
        (_dst)->at.y = (_src)->up.z;                                                                   \
        (_dst)->at.z = (_src)->at.z;                                                                   \
                                                                                                       \
        (_dst)->pos.x = -RwV3dDotProduct(&(_src)->pos, &(_src)->right);                                \
        (_dst)->pos.y = -RwV3dDotProduct(&(_src)->pos, &(_src)->up);                                   \
        (_dst)->pos.z = -RwV3dDotProduct(&(_src)->pos, &(_src)->at);                                   \
                                                                                                       \
        rwMatrixSetFlags((_dst), rwMATRIXTYPEORTHONORMAL);                                             \
    }                                                                                                  \
    MACRO_STOP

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

/* ahead of RwMatrixOptimize, as the Android source has it (plcore/bamatrix.cpp): its tolerance is ahead of the error
 * strings in the original's .rodata (0x0064E1F0); ee-gcc writes the function's code with the deferred ones anyway */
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

/* Name reconstructed. The statement macro keeps the flags load ahead of the optimisation lookup (0x334BB8)
   and supplies the outer scope for the orthonormal fast path's nested statement macro. */
#define rwMatrixInvertMacro(_dst, _src)                                                                \
    MACRO_START                                                                                        \
    {                                                                                                  \
        RwInt32 flags = rwMatrixGetFlags(_src);                                                        \
                                                                                                       \
        if (flags & (RWMATRIXGLOBAL(matrixOptimizations) & rwMATRIXOPTIMIZE_IDENTITY))                 \
        {                                                                                              \
            RwMatrixCopy((_dst), (_src));                                                              \
        }                                                                                              \
        else if ((flags & rwMATRIXTYPEMASK) == rwMATRIXTYPEORTHONORMAL)                                \
        {                                                                                              \
            MatrixInvertOrthoNormalizedMacro((_dst), (_src));                                          \
        }                                                                                              \
        else                                                                                           \
        {                                                                                              \
            MatrixInvertGeneric((_dst), (_src));                                                       \
        }                                                                                              \
    }                                                                                                  \
    MACRO_STOP

RwMatrix *RwMatrixInvert(RwMatrix *dst, const RwMatrix *src)
{
    rwMatrixInvertMacro(dst, src);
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

RwMatrix *RwMatrixRotate(RwMatrix *matrix, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp)
{
    RwV3d unitAxis;
    RwReal sinVal, oneMinusCosVal;
    RwReal radians;
    RwReal recip;

    /* The game's factor is pi / 180 correctly rounded (0x3c8efa35 at 0x663224); with this unit's -ffast-math,
       rwPI / ((RwReal)180) folds to rwPI * (1 / 180) in single precision, one ulp above it. A double quotient
       rounded once gives the game's. TODO(#1504): the original's spelling of the factor is unknown */
    radians = angle * ((RwReal)(rwPI / 180.0));

    _rwV3dNormalizeMacro(recip, &unitAxis, axis);

    sinVal = (RwReal)sinf(radians);
    oneMinusCosVal = ((RwReal)1) - (RwReal)cosf(radians);

    RwMatrixRotateOneMinusCosineSine(matrix, &unitAxis, oneMinusCosVal, sinVal, combineOp);

    return matrix;
}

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
