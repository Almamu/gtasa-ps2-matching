#include <math.h>

#include <rwcore.h>
#include <rpcriter.h>
#include <rtquat.h>
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/tool/quat/rtquat.c#1 $";

enum { rwID_QUATPLUGIN = 0x195 };

#define E_RW_BADPARAM 0x80000003
#define E_RW_NULLP 0x80000016

extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);
#define _rwerror func_003331D8
#define RwErrorSet func_003332A0

/* RenderWare's release RWERROR, with this toolkit's plugin ID */
#define RWERROR(ecode) \
    MACRO_START \
    { \
        RwError _rwErrorCode; \
        _rwErrorCode.pluginID = rwID_QUATPLUGIN; \
        _rwErrorCode.errorCode = _rwerror ecode; \
        RwErrorSet(&_rwErrorCode); \
    } \
    MACRO_STOP

#define RtQuatModulusMacro(result, q) \
    MACRO_START \
    { \
        (result) = (q)->real * (q)->real + RwV3dDotProduct(&(q)->imag, &(q)->imag); \
        rwSqrtMacro(&(result), (result)); \
    } \
    MACRO_STOP

typedef RtQuat *(*RwQuatFromDiagDomMatrixFunc)(RtQuat *const, const RwMatrix *const);

static RtQuat *QuatFromPositiveDiagMatrix(RtQuat *const qpQuat, const RwMatrix *const mpMatrix)
{
    RwReal rS;

    rS = mpMatrix->right.x + mpMatrix->up.y + mpMatrix->at.z + ((RwReal)1);
    rwSqrtMacro(&rS, rS);

    qpQuat->real = rS * ((RwReal)0.5);
    rS = ((RwReal)0.5) / rS;
    qpQuat->imag.x = (mpMatrix->up.z - mpMatrix->at.y) * rS;
    qpQuat->imag.y = (mpMatrix->at.x - mpMatrix->right.z) * rS;
    qpQuat->imag.z = (mpMatrix->right.y - mpMatrix->up.x) * rS;

    return qpQuat;
}

static RtQuat *QuatFromXDiagDomMatrix(RtQuat *const qpQuat, const RwMatrix *const mpMatrix)
{
    RwReal rS;

    rS = mpMatrix->right.x - (mpMatrix->up.y + mpMatrix->at.z) + ((RwReal)1);

    rwSqrtMacro(&rS, rS);

    qpQuat->imag.x = rS * ((RwReal)0.5);
    rS = ((RwReal)0.5) / rS;
    qpQuat->real = (mpMatrix->up.z - mpMatrix->at.y) * rS;
    qpQuat->imag.y = (mpMatrix->right.y + mpMatrix->up.x) * rS;
    qpQuat->imag.z = (mpMatrix->right.z + mpMatrix->at.x) * rS;

    return qpQuat;
}

static RtQuat *QuatFromYDiagDomMatrix(RtQuat *const qpQuat, const RwMatrix *const mpMatrix)
{
    RwReal rS;

    rS = mpMatrix->up.y - (mpMatrix->at.z + mpMatrix->right.x) + ((RwReal)1);

    rwSqrtMacro(&rS, rS);

    qpQuat->imag.y = rS * ((RwReal)0.5);
    rS = ((RwReal)0.5) / rS;
    qpQuat->real = (mpMatrix->at.x - mpMatrix->right.z) * rS;
    qpQuat->imag.z = (mpMatrix->up.z + mpMatrix->at.y) * rS;
    qpQuat->imag.x = (mpMatrix->up.x + mpMatrix->right.y) * rS;

    return qpQuat;
}

static RtQuat *QuatFromZDiagDomMatrix(RtQuat *const qpQuat, const RwMatrix *const mpMatrix)
{
    RwReal rS;

    rS = mpMatrix->at.z - (mpMatrix->right.x + mpMatrix->up.y) + ((RwReal)1);

    rwSqrtMacro(&rS, rS);

    qpQuat->imag.z = rS * ((RwReal)0.5);
    rS = ((RwReal)0.5) / rS;
    qpQuat->real = (mpMatrix->right.y - mpMatrix->up.x) * rS;
    qpQuat->imag.x = (mpMatrix->at.x + mpMatrix->right.z) * rS;
    qpQuat->imag.y = (mpMatrix->at.y + mpMatrix->up.z) * rS;

    return qpQuat;
}

RwBool RtQuatConvertFromMatrix(RtQuat *const qpQuat, const RwMatrix *const mpMatrix)
{
    RwBool result;

    result = ((NULL != qpQuat) && (NULL != mpMatrix));

    if (result)
    {
        const RwReal rTR = mpMatrix->right.x + mpMatrix->up.y + mpMatrix->at.z;

        if (rTR > ((RwReal)0))
        {
            QuatFromPositiveDiagMatrix(qpQuat, mpMatrix);
        }
        else
        {
            const RwQuatFromDiagDomMatrixFunc QuatFromDiagDomMatrixFunc =
                (mpMatrix->right.x > mpMatrix->up.y)
                    ? ((mpMatrix->right.x > mpMatrix->at.z) ? QuatFromXDiagDomMatrix : QuatFromZDiagDomMatrix)
                    : ((mpMatrix->up.y > mpMatrix->at.z) ? QuatFromYDiagDomMatrix : QuatFromZDiagDomMatrix);

            QuatFromDiagDomMatrixFunc(qpQuat, mpMatrix);
        }
    }

    return result;
}

static RtQuat *QuatRotate(RtQuat *quat, const RwV3d *axis, RwReal angle)
{
    /* angle is in degrees; the quaternion holds half of it */
    const RwReal radians = angle * (rwPI / ((RwReal)360));

    const RwReal sin_radians = RwSin(radians);

    quat->real = RwCos(radians);

    RwV3dNormalize(&quat->imag, axis);
    RwV3dScale(&quat->imag, &quat->imag, sin_radians);

    return quat;
}

RtQuat *RtQuatRotate(RtQuat *quat, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp)
{
    if ((NULL != quat) && (NULL != axis))
    {
        switch (combineOp)
        {
        case rwCOMBINEREPLACE:
            QuatRotate(quat, axis, angle);
            break;
        case rwCOMBINEPRECONCAT:
        {
            RtQuat compose;
            RtQuat source;

            source = *quat;
            QuatRotate(&compose, axis, angle);
            RtQuatMultiplyMacro(quat, &source, &compose);
            break;
        }
        case rwCOMBINEPOSTCONCAT:
        {
            RtQuat compose;
            RtQuat source;

            source = *quat;
            QuatRotate(&compose, axis, angle);
            RtQuatMultiplyMacro(quat, &compose, &source);
            break;
        }
        default:
            RWERROR((E_RW_BADPARAM, "Invalid combination type"));
            quat = (RtQuat *)NULL;
            break;
        }
    }
    else
    {
        RWERROR((E_RW_NULLP));
        quat = (RtQuat *)NULL;
    }

    return quat;
}

const RtQuat *RtQuatQueryRotate(const RtQuat *quat, RwV3d *unitAxis, RwReal *angle)
{
    if ((NULL != quat) && (NULL != unitAxis) && (NULL != angle))
    {
        RwReal R_sin_half_theta;
        RwReal factor;
        RwReal radians;

        R_sin_half_theta = RwV3dDotProduct(&quat->imag, &quat->imag);

        rwSqrtMacro(&R_sin_half_theta, R_sin_half_theta);

        factor = (R_sin_half_theta > ((RwReal)0)) ? (((RwReal)1) / R_sin_half_theta) : ((RwReal)0);

        radians = RwATan2(R_sin_half_theta, quat->real);

        if (radians > (rwPI / ((RwReal)2)))
        {
            const RwReal invert = -factor;

            RwV3dScale(unitAxis, &quat->imag, invert);
            *angle = (rwPI - radians) * (((RwReal)360) / rwPI);
        }
        else
        {
            RwV3dScale(unitAxis, &quat->imag, factor);
            *angle = radians * (((RwReal)360) / rwPI);
        }
    }
    else
    {
        RWERROR((E_RW_NULLP));
        quat = (const RtQuat *)NULL;
    }

    return quat;
}

RwV3d *RtQuatTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, const RwInt32 numPoints, const RtQuat *quat)
{
    RwV3d *target = vectorsOut;
    const RwV3d *source = vectorsIn;

    {
        const RwReal CosTwoTheta = (quat->real * quat->real) - RwV3dDotProduct(&quat->imag, &quat->imag);
        RwV3d TwoSinThetaAxis;
        RwV3d SinTwoThetaAxis;
        RwInt32 i;

        RwV3dAdd(&TwoSinThetaAxis, &quat->imag, &quat->imag);
        RwV3dScale(&SinTwoThetaAxis, &TwoSinThetaAxis, quat->real);

        for (i = 0; i < numPoints; i++)
        {
            RwV3d temp;
            const RwReal dot = RwV3dDotProduct(&TwoSinThetaAxis, source);

            RwV3dCrossProduct(&temp, &SinTwoThetaAxis, source);

            *target = temp;
            RwV3dIncrementScaled(target, &quat->imag, dot);
            RwV3dIncrementScaled(target, source, CosTwoTheta);

            source++;
            target++;
        }
    }

    return vectorsOut;
}

RwReal RtQuatModulus(RtQuat *q)
{
    RwReal result;

    RtQuatModulusMacro(result, q);

    return result;
}
