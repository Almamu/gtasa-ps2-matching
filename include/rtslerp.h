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

#ifdef __cplusplus
extern "C" {
#endif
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
