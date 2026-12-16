#include <math.h>

#include <rwcore.h>
#include <rpcriter.h>
#include <rtquat.h>
#include <rtslerp.h>
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/tool/slerp/rtslerp.c#1 $";

enum
{
    rwID_SLERPPLUGIN = 0x183,
    rwMEMHINTDUR_EVENT = 0x30000
};

#define E_RW_NOMEM 0x80000013

extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);
#define _rwerror func_003331D8
#define RwErrorSet func_003332A0

/* RenderWare's release RWERROR, with this toolkit's plugin ID */
#define RWERROR(ecode) \
    MACRO_START \
    { \
        RwError _rwErrorCode; \
        _rwErrorCode.pluginID = rwID_SLERPPLUGIN; \
        _rwErrorCode.errorCode = _rwerror ecode; \
        RwErrorSet(&_rwErrorCode); \
    } \
    MACRO_STOP

/* from this cosine of the angle between the two rotations up, the angle counts as zero (nearlyZeroOm) */
#define rtSLERPNEARLYZEROCOS ((RwReal)0.99999) /* real name unknown */

RtSlerp *RtSlerpCreate(RwInt32 nMatRefMask)
{
    RtSlerp *spSlerp;

    spSlerp = (RtSlerp *)RwMalloc(sizeof(RtSlerp), rwID_SLERPPLUGIN | rwMEMHINTDUR_EVENT);
    if (!spSlerp)
    {
        RWERROR((E_RW_NOMEM, sizeof(RtSlerp)));
        return (RtSlerp *)NULL;
    }

    spSlerp->matRefMask = nMatRefMask;

    if (spSlerp->matRefMask & rtSLERPREFSTARTMAT)
    {
        spSlerp->startMat = (RwMatrix *)NULL;
    }
    else
    {
        spSlerp->startMat = RwMatrixCreate();
    }

    if (spSlerp->matRefMask & rtSLERPREFENDMAT)
    {
        spSlerp->endMat = (RwMatrix *)NULL;
    }
    else
    {
        spSlerp->endMat = RwMatrixCreate();
    }

    return spSlerp;
}

RtSlerp *RtSlerpInitialize(RtSlerp *spSlerp, RwMatrix *mpMat1, RwMatrix *mpMat2)
{
    RwV3d vCentre;
    RwMatrix mScratch;

    RwMatrixSetIdentityMacro(&mScratch);

    if (spSlerp->matRefMask & rtSLERPREFSTARTMAT)
    {
        spSlerp->startMat = mpMat1;
    }
    else
    {
        RwMatrixCopy(spSlerp->startMat, mpMat1);
    }

    if (spSlerp->matRefMask & rtSLERPREFENDMAT)
    {
        spSlerp->endMat = mpMat2;
    }
    else
    {
        RwMatrixCopy(spSlerp->endMat, mpMat2);
    }

    RwMatrixInvert(&mScratch, spSlerp->startMat);
    RwMatrixTransform(&mScratch, spSlerp->endMat, rwCOMBINEPOSTCONCAT);

    RwMatrixQueryRotate(&mScratch, &spSlerp->axis, &spSlerp->angle, &vCentre);

    /* rotations under 2 degrees interpolate the matrices linearly */
    spSlerp->useLerp = (spSlerp->angle < ((RwReal)2));

    return spSlerp;
}

void RtSlerpDestroy(RtSlerp *spSlerp)
{
    if (!(spSlerp->matRefMask & rtSLERPREFSTARTMAT))
    {
        RwMatrixDestroy(spSlerp->startMat);
    }
    if (!(spSlerp->matRefMask & rtSLERPREFENDMAT))
    {
        RwMatrixDestroy(spSlerp->endMat);
    }

    RwFree(spSlerp);
}

/* The lerp's scratch matrix starts as the identity (0x397eb8), and the slerp's position is interpolated in the result's
   own pos (0x398194) */
RwMatrix *RtSlerpGetMatrix(RtSlerp *spSlerp, RwMatrix *mpResultMat, RwReal nDelta)
{
    if (nDelta <= ((RwReal)0))
    {
        if (mpResultMat != spSlerp->startMat)
        {
            RwMatrixCopy(mpResultMat, spSlerp->startMat);
        }

        return mpResultMat;
    }
    else if (nDelta >= ((RwReal)1))
    {
        if (mpResultMat != spSlerp->endMat)
        {
            RwMatrixCopy(mpResultMat, spSlerp->endMat);
        }

        return mpResultMat;
    }
    else if (spSlerp->useLerp)
    {
        RwMatrix mLerpMat;

        RwMatrixSetIdentityMacro(&mLerpMat);

        RwV3dSub(&mLerpMat.right, &spSlerp->endMat->right, &spSlerp->startMat->right);
        RwV3dSub(&mLerpMat.up, &spSlerp->endMat->up, &spSlerp->startMat->up);
        RwV3dSub(&mLerpMat.at, &spSlerp->endMat->at, &spSlerp->startMat->at);
        RwV3dSub(&mLerpMat.pos, &spSlerp->endMat->pos, &spSlerp->startMat->pos);

        RwV3dScale(&mLerpMat.right, &mLerpMat.right, nDelta);
        RwV3dScale(&mLerpMat.up, &mLerpMat.up, nDelta);
        RwV3dScale(&mLerpMat.at, &mLerpMat.at, nDelta);
        RwV3dScale(&mLerpMat.pos, &mLerpMat.pos, nDelta);

        RwV3dAdd(&mpResultMat->right, &spSlerp->startMat->right, &mLerpMat.right);
        RwV3dAdd(&mpResultMat->up, &spSlerp->startMat->up, &mLerpMat.up);
        RwV3dAdd(&mpResultMat->at, &spSlerp->startMat->at, &mLerpMat.at);
        RwV3dAdd(&mpResultMat->pos, &spSlerp->startMat->pos, &mLerpMat.pos);

        RwV3dNormalize(&mpResultMat->right, &mpResultMat->right);
        RwV3dNormalize(&mpResultMat->up, &mpResultMat->up);
        RwV3dNormalize(&mpResultMat->at, &mpResultMat->at);
    }
    else
    {
        RwV3d vStartPos;
        RwV3d vEndPos;

        vStartPos = spSlerp->startMat->pos;
        vEndPos = spSlerp->endMat->pos;

        RwMatrixCopy(mpResultMat, spSlerp->startMat);
        mpResultMat->pos.x = ((RwReal)0);
        mpResultMat->pos.y = ((RwReal)0);
        mpResultMat->pos.z = ((RwReal)0);

        RwMatrixRotate(mpResultMat, &spSlerp->axis, (spSlerp->angle) * nDelta, rwCOMBINEPOSTCONCAT);

        RwV3dSub(&mpResultMat->pos, &vEndPos, &vStartPos);
        RwV3dScale(&mpResultMat->pos, &mpResultMat->pos, nDelta);
        RwV3dAdd(&mpResultMat->pos, &mpResultMat->pos, &vStartPos);
    }

    return mpResultMat;
}

RtSlerp *RtSlerpSetLerp(RtSlerp *spSlerp, RwBool useLerp)
{
    spSlerp->useLerp = useLerp;

    return spSlerp;
}

void RtQuatSetupSlerpCache(RtQuat *qpFrom, RtQuat *qpTo, RtQuatSlerpCache *sCache)
{
    RwReal cosOm;
    RwBool obtuseOm;

    sCache->raFrom = *qpFrom;

    cosOm = RwV3dDotProduct(&qpFrom->imag, &qpTo->imag) + qpFrom->real * qpTo->real;

    obtuseOm = (cosOm < ((RwReal)0));

    if (obtuseOm)
    {
        cosOm = (cosOm < ((RwReal)-1)) ? ((RwReal)1) : -cosOm;
        RtQuatNegateMacro(&sCache->raTo, qpTo);
    }
    else
    {
        cosOm = (cosOm > ((RwReal)1)) ? ((RwReal)1) : cosOm;
        sCache->raTo = *qpTo;
    }

    RwIEEEACosfMacro(sCache->omega, cosOm);

    sCache->nearlyZeroOm = (cosOm >= rtSLERPNEARLYZEROCOS);

    if (!sCache->nearlyZeroOm)
    {
        const RwReal omega = sCache->omega;
        RwReal cosecOm;

        RwSinMinusPiToPiMacro(cosecOm, omega);
        cosecOm = ((RwReal)1) / cosecOm;

        RtQuatScaleMacro(&sCache->raFrom, &sCache->raFrom, cosecOm);
        RtQuatScaleMacro(&sCache->raTo, &sCache->raTo, cosecOm);
    }
}

void RtQuatSetupSlerpArgandCache(RtQuat *qpFrom, RtQuat *qpTo, RtQuatSlerpArgandCache *sArgandCache)
{
    RwReal cosOm;
    RwBool obtuseOm;
    RtQuat raTo;

    cosOm = RwV3dDotProduct(&qpFrom->imag, &qpTo->imag) + qpFrom->real * qpTo->real;

    obtuseOm = (cosOm < ((RwReal)0));

    if (obtuseOm)
    {
        RtQuatNegateMacro(&raTo, qpTo);
    }
    else
    {
        raTo = *qpTo;
    }

    RtQuatUnitLogMacro(&sArgandCache->logTo, &raTo);
    RtQuatUnitLogMacro(&sArgandCache->logBase, qpFrom);
    RtQuatSubMacro(&sArgandCache->logBase, &sArgandCache->logTo, &sArgandCache->logBase);
}
