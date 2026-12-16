/* RenderWare Graphics 3.6 slerp toolkit: our own header for the PS2 build, written from the public API. */
#ifndef RTSLERP_H
#define RTSLERP_H

#include "rtquat.h"

typedef struct RtQuatSlerpCache
{
    RtQuat raFrom;
    RtQuat raTo;
    RwReal omega;
    RwBool nearlyZeroOm;
} RtQuatSlerpCache;

/* RtQuatSetupSlerpArgandCache's logarithms, for RtQuatSlerpArgand */
typedef struct RtQuatSlerpArgandCache
{
    RtQuat logTo;
    RtQuat logBase;
} RtQuatSlerpArgandCache;

/* whether an RtSlerp references its matrices rather than keeping copies (RtSlerpCreate's mask) */
enum RtSlerpType
{
    rtSLERPREFNONE = 0,
    rtSLERPREFSTARTMAT = 1,
    rtSLERPREFENDMAT = 2,
    rtSLERPREFALL = 3,
    rtSLERPTYPEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RtSlerpType RtSlerpType;

/* RtSlerpCreate allocates 0x20 bytes; RtSlerpSetLerp sets useLerp at 0x1c (0x398828, 0x398a90) */
typedef struct RtSlerp RtSlerp;
struct RtSlerp
{
    RwInt32 matRefMask;
    RwMatrix *startMat;
    RwMatrix *endMat;
    RwV3d axis;
    RwReal angle;
    RwBool useLerp;
};

#ifdef __cplusplus
extern "C" {
#endif
extern RtSlerp *RtSlerpCreate(RwInt32 nMatRefMask);
extern void RtSlerpDestroy(RtSlerp *spSlerp);
extern RtSlerp *RtSlerpInitialize(RtSlerp *spSlerp, RwMatrix *mpMat1, RwMatrix *mpMat2);
extern RwMatrix *RtSlerpGetMatrix(RtSlerp *spSlerp, RwMatrix *mpResultMat, RwReal nDelta);
extern RtSlerp *RtSlerpSetLerp(RtSlerp *spSlerp, RwBool useLerp);
extern void RtQuatSetupSlerpArgandCache(RtQuat *qpFrom, RtQuat *qpTo, RtQuatSlerpArgandCache *sArgandCache);
extern void RtQuatSetupSlerpCache(RtQuat *qpFrom, RtQuat *qpTo, RtQuatSlerpCache *sCache);
extern void RtQuatSlerp(RtQuat *qpResult, RtQuat *qpFrom, RtQuat *qpTo, RwReal nt, RtQuatSlerpCache *sCache);
#ifdef __cplusplus
}
#endif

/* RenderWare 3.6's macro form of RtQuatSlerp, which the release headers put in place of the call (ProcessPed inlines
   it twice, 0x443bf8 and 0x443fb4) */
#define RtQuatSlerpMacro(qpResult, qpFrom, qpTo, rT, sCache) \
    MACRO_START \
    { \
        if ((rT) <= ((RwReal)0)) \
        { \
            /* t is before start */ \
            *(qpResult) = *(qpFrom); \
        } \
        else if (((RwReal)1) <= (rT)) \
        { \
            /* t is after end */ \
            *(qpResult) = *(qpTo); \
        } \
        else \
        { \
            RwReal rSclFrom = ((RwReal)1) - (rT); \
            RwReal rSclTo = (rT); \
            if (!((sCache)->nearlyZeroOm)) \
            { \
                rSclFrom *= (sCache)->omega; \
                rSclTo *= (sCache)->omega; \
                RwSinMinusPiToPiMacro(rSclFrom, rSclFrom); \
                RwSinMinusPiToPiMacro(rSclTo, rSclTo); \
            } \
            RwV3dScale(&(qpResult)->imag, &(sCache)->raFrom.imag, rSclFrom); \
            RwV3dIncrementScaled(&(qpResult)->imag, &(sCache)->raTo.imag, rSclTo); \
            (qpResult)->real = (sCache)->raFrom.real * rSclFrom + (sCache)->raTo.real * rSclTo; \
        } \
    } \
    MACRO_STOP

#if !(defined(RWDEBUG) || defined(RWSUPPRESSINLINE))
#define RtQuatSlerp(qpResult, qpFrom, qpTo, rT, sCache) RtQuatSlerpMacro(qpResult, qpFrom, qpTo, rT, sCache)
#endif

#endif
