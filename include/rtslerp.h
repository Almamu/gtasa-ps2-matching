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

#endif
