/* RenderWare Graphics 3.6 quaternion toolkit: our own header for the PS2 build, written from the public API. */
#ifndef RTQUAT_H
#define RTQUAT_H

#include "rwcore.h"

typedef struct RtQuat { RwV3d imag; RwReal real; } RtQuat;

/* real first, as RenderWare's RtQuatInitMacro (CPhysical::DettachAutoAttachedEntity, 25e2f0) */
#define RtQuatInit(o, _x, _y, _z, _w) \
    MACRO_START \
    { \
        (o)->real = ((RwReal)(_w)); \
        (o)->imag.x = ((RwReal)(_x)); \
        (o)->imag.y = ((RwReal)(_y)); \
        (o)->imag.z = ((RwReal)(_z)); \
    } \
    MACRO_STOP
#define RtQuatAssign(o, i) (*(o) = *(i))
#define RtQuatAdd(o, a, b) \
    MACRO_START \
    { \
        (o)->real = (a)->real + (b)->real; \
        RwV3dAdd(&(o)->imag, &(a)->imag, &(b)->imag); \
    } \
    MACRO_STOP
#define RtQuatScale(o, i, s) \
    MACRO_START \
    { \
        (o)->real = (i)->real * (s); \
        RwV3dScale(&(o)->imag, &(i)->imag, (s)); \
    } \
    MACRO_STOP
#define RtQuatScaleMacro(o, i, s) RtQuatScale((o), (i), (s))
/* the real part first, as rtslerp.c's RtQuatSetupSlerpArgandCache negates and subtracts (0x3986c4, 0x3987e0) */
#define RtQuatNegateMacro(o, i) \
    MACRO_START \
    { \
        (o)->real = -(i)->real; \
        (o)->imag.x = -(i)->imag.x; \
        (o)->imag.y = -(i)->imag.y; \
        (o)->imag.z = -(i)->imag.z; \
    } \
    MACRO_STOP
#define RtQuatSubMacro(o, a, b) \
    MACRO_START \
    { \
        (o)->real = (a)->real - (b)->real; \
        RwV3dSub(&(o)->imag, &(a)->imag, &(b)->imag); \
    } \
    MACRO_STOP
/* a unit quaternion's logarithm: the half angle over its sine times the imaginary part, no real part (rtslerp.c's
   RtQuatSetupSlerpArgandCache, 0x398708) */
#define RtQuatUnitLogMacro(qpLogUnitQuat, qpUnitQuat) \
    MACRO_START \
    { \
        RwReal rSinHalfOmega = RwV3dDotProduct(&(qpUnitQuat)->imag, &(qpUnitQuat)->imag); \
        RwReal rHalfOmega; \
        RwReal rScale; \
        rwSqrtMacro(&rSinHalfOmega, rSinHalfOmega); \
        rHalfOmega = (RwReal)RwATan2(rSinHalfOmega, (qpUnitQuat)->real); \
        rScale = (rSinHalfOmega > ((RwReal)0)) ? (rHalfOmega / rSinHalfOmega) : ((RwReal)0); \
        RwV3dScale(&(qpLogUnitQuat)->imag, &(qpUnitQuat)->imag, rScale); \
        (qpLogUnitQuat)->real = ((RwReal)0); \
    } \
    MACRO_STOP
#define RtQuatDot(a, b) (RwV3dDotProduct(&(a)->imag, &(b)->imag) + (a)->real * (b)->real)
#define RtQuatModulusSquared(q) RtQuatDot((q), (q))
/* RenderWare's macro form of RtQuatReciprocal (IKChain_c::MoveBonesToTarget inlines it, 4f9ff8): the modulus squared
   with the real part's square first, as ee-gcc's RpHAnimKeyFrameMulRecip adds it (0x39c818; Metrowerks' code at
   4f9ff8 is the same either way) */
#define RtQuatReciprocalMacro(qpQuat, qpIn) \
    do { \
        RwReal uTerm = (qpIn)->real * (qpIn)->real + RwV3dDotProduct(&(qpIn)->imag, &(qpIn)->imag); \
        if (uTerm > ((RwReal)0)) { \
            uTerm = ((RwReal)1) / uTerm; \
            (qpQuat)->real = (qpIn)->real * uTerm; \
            uTerm = -uTerm; \
            RwV3dScale(&(qpQuat)->imag, &(qpIn)->imag, uTerm); \
        } \
    } while (0)

/* RenderWare's quaternion product: the real part first, then the cross product and the two scaled imaginary parts
   (RpHAnimKeyFrameMulRecip and RpHAnimKeyFrameAdd inline it, 0x39c818 and 0x39c980) */
#define RtQuatMultiplyMacro(qpQuat, qpQ1, qpQ2) \
    MACRO_START \
    { \
        (qpQuat)->real = (qpQ1)->real * (qpQ2)->real - RwV3dDotProduct(&(qpQ1)->imag, &(qpQ2)->imag); \
        RwV3dCrossProduct(&(qpQuat)->imag, &(qpQ1)->imag, &(qpQ2)->imag); \
        RwV3dIncrementScaled(&(qpQuat)->imag, &(qpQ2)->imag, (qpQ1)->real); \
        RwV3dIncrementScaled(&(qpQuat)->imag, &(qpQ1)->imag, (qpQ2)->real); \
    } \
    MACRO_STOP

/* RenderWare 3.6's form: the squares, cross products and imaginary part times the real part kept in RwV3ds
   (rphanim.c's RpHAnimKeyFrameToMatrixMacro uses, HAnimHierarchyUpdateFramesOnly at 0x0039D598) */
#define RtQuatUnitConvertToMatrixMacro(qpQuat, mpMatrix) \
    do \
    { \
        const RwReal x = (qpQuat)->imag.x; \
        const RwReal y = (qpQuat)->imag.y; \
        const RwReal z = (qpQuat)->imag.z; \
        const RwReal w = (qpQuat)->real; \
        RwV3d square; \
        RwV3d cross; \
        RwV3d wimag; \
        square.x = x * x; \
        square.y = y * y; \
        square.z = z * z; \
        cross.x = y * z; \
        cross.y = z * x; \
        cross.z = x * y; \
        wimag.x = w * x; \
        wimag.y = w * y; \
        wimag.z = w * z; \
        (mpMatrix)->right.x = 1 - 2 * (square.y + square.z); \
        (mpMatrix)->right.y = 2 * (cross.z + wimag.z); \
        (mpMatrix)->right.z = 2 * (cross.y - wimag.y); \
        (mpMatrix)->up.x = 2 * (cross.z - wimag.z); \
        (mpMatrix)->up.y = 1 - 2 * (square.x + square.z); \
        (mpMatrix)->up.z = 2 * (cross.x + wimag.x); \
        (mpMatrix)->at.x = 2 * (cross.y + wimag.y); \
        (mpMatrix)->at.y = 2 * (cross.x - wimag.x); \
        (mpMatrix)->at.z = 1 - 2 * (square.x + square.y); \
        (mpMatrix)->pos.x = 0; \
        (mpMatrix)->pos.y = 0; \
        (mpMatrix)->pos.z = 0; \
        rwMatrixSetFlags((mpMatrix), rwMATRIXTYPEORTHONORMAL); \
    } while (0)
/* RenderWare 3.6's quaternion to matrix conversion: scaled by 2 over the modulus squared (BoneNode_c::CalcWldMat,
 * 0x4F9070) */
#define RtQuatConvertToMatrixMacro(qpQuat, mpMatrix) \
    do { \
        RwReal rS; \
        RwV3d rV; \
        RwV3d rW; \
        RwV3d square; \
        RwV3d cross; \
        rS = ((RwReal)2) / RtQuatModulusSquared((qpQuat)); \
        RwV3dScale(&rV, &(qpQuat)->imag, rS); \
        RwV3dScale(&rW, &rV, (qpQuat)->real); \
        square.x = (qpQuat)->imag.x * rV.x; \
        square.y = (qpQuat)->imag.y * rV.y; \
        square.z = (qpQuat)->imag.z * rV.z; \
        cross.x = (qpQuat)->imag.y * rV.z; \
        cross.y = (qpQuat)->imag.z * rV.x; \
        cross.z = (qpQuat)->imag.x * rV.y; \
        (mpMatrix)->right.x = ((RwReal)1) - (square.y + square.z); \
        (mpMatrix)->right.y = cross.z + rW.z; \
        (mpMatrix)->right.z = cross.y - rW.y; \
        (mpMatrix)->up.x = cross.z - rW.z; \
        (mpMatrix)->up.y = ((RwReal)1) - (square.z + square.x); \
        (mpMatrix)->up.z = cross.x + rW.x; \
        (mpMatrix)->at.x = cross.y + rW.y; \
        (mpMatrix)->at.y = cross.x - rW.x; \
        (mpMatrix)->at.z = ((RwReal)1) - (square.x + square.y); \
        (mpMatrix)->pos.x = ((RwReal)0); \
        (mpMatrix)->pos.y = ((RwReal)0); \
        (mpMatrix)->pos.z = ((RwReal)0); \
        rwMatrixSetFlags((mpMatrix), rwMATRIXTYPEORTHONORMAL & ~rwMATRIXINTERNALIDENTITY); \
    } while (0)
#define RtQuatUnitConvertToMatrix(qpQuat, mpMatrix) RtQuatUnitConvertToMatrixMacro((qpQuat), (mpMatrix))
#define RtQuatConvertToMatrix(qpQuat, mpMatrix) RtQuatConvertToMatrixMacro((qpQuat), (mpMatrix))

#ifdef __cplusplus
extern "C" {
#endif
extern RwBool RtQuatConvertFromMatrix(RtQuat *qpQuat, const RwMatrix *mpMatrix);
extern RtQuat *RtQuatRotate(RtQuat *quat, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp);
extern const RtQuat *RtQuatQueryRotate(const RtQuat *quat, RwV3d *unitAxis, RwReal *angle);
extern RwV3d *RtQuatTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, const RwInt32 numPoints,
                                     const RtQuat *quat);
extern RwReal RtQuatModulus(RtQuat *q);
extern void RtQuatReciprocal(RtQuat *qpQuat, const RtQuat *qpIn);
#ifdef __cplusplus
}
#endif

#endif
