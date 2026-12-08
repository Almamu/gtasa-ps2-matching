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
#define RtQuatConvertToMatrixMacro(qpQuat, mpMatrix) RtQuatUnitConvertToMatrixMacro((qpQuat), (mpMatrix))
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
