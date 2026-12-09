/* RenderWare Graphics 3.6 quaternion toolkit: our own header for the PS2 build, written from the public API. */
#ifndef RTQUAT_H
#define RTQUAT_H

#include "rwcore.h"

typedef struct RtQuat { RwV3d imag; RwReal real; } RtQuat;

/* real first, as RenderWare's RtQuatInitMacro (CPhysical::DettachAutoAttachedEntity, 25e2f0) */
#define RtQuatInit(o, _x, _y, _z, _w) ((o)->real = (_w), (o)->imag.x = (_x), (o)->imag.y = (_y), (o)->imag.z = (_z))
#define RtQuatAssign(o, i) (*(o) = *(i))
#define RtQuatAdd(o, a, b) (RwV3dAdd(&(o)->imag, &(a)->imag, &(b)->imag), (o)->real = (a)->real + (b)->real)
#define RtQuatScale(o, i, s) (RwV3dScale(&(o)->imag, &(i)->imag, (s)), (o)->real = (i)->real * (s))
#define RtQuatDot(a, b) (RwV3dDotProduct(&(a)->imag, &(b)->imag) + (a)->real * (b)->real)
#define RtQuatModulusSquared(q) RtQuatDot((q), (q))
/* RenderWare's macro form of RtQuatReciprocal (IKChain_c::MoveBonesToTarget inlines it, 4f9ff8) */
#define RtQuatReciprocalMacro(qpQuat, qpIn) \
    do { \
        RwReal uTerm = RtQuatModulusSquared(qpIn); \
        if (uTerm > ((RwReal)0)) { \
            uTerm = ((RwReal)1) / uTerm; \
            (qpQuat)->real = (qpIn)->real * uTerm; \
            uTerm = -uTerm; \
            RwV3dScale(&(qpQuat)->imag, &(qpIn)->imag, uTerm); \
        } \
    } while (0)

/* the release build's quaternion to matrix conversion (UNVERIFIED: the expression order decides the code) */
#define RtQuatUnitConvertToMatrixMacro(qpQuat, mpMatrix) \
    do { \
        const RwReal rx = (qpQuat)->imag.x, ry = (qpQuat)->imag.y, rz = (qpQuat)->imag.z, rw = (qpQuat)->real; \
        const RwReal x2 = rx * 2, y2 = ry * 2, z2 = rz * 2; \
        const RwReal xx = rx * x2, xy = rx * y2, xz = rx * z2; \
        const RwReal yy = ry * y2, yz = ry * z2, zz = rz * z2; \
        const RwReal wx = rw * x2, wy = rw * y2, wz = rw * z2; \
        (mpMatrix)->right.x = 1 - (yy + zz); \
        (mpMatrix)->right.y = xy + wz; \
        (mpMatrix)->right.z = xz - wy; \
        (mpMatrix)->up.x = xy - wz; \
        (mpMatrix)->up.y = 1 - (xx + zz); \
        (mpMatrix)->up.z = yz + wx; \
        (mpMatrix)->at.x = xz + wy; \
        (mpMatrix)->at.y = yz - wx; \
        (mpMatrix)->at.z = 1 - (xx + yy); \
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
