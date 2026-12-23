#ifndef BADEVICE_H
#define BADEVICE_H

#include <rwcore.h>

/* functions (defined in badevice.c) */
RwBool _rwDeviceSystemRequest(RwDevice *device, RwInt32 requestID, void *pOut, void *pInOut, RwInt32 numIn);

RwUInt32 _rwGetNumEngineInstances(void);

#endif /* BADEVICE_H */
