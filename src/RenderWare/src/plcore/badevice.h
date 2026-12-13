#ifndef BADEVICE_H
#define BADEVICE_H

#include <rwcore.h>

typedef struct RwSubSystemInfo RwSubSystemInfo;

/* functions (defined in badevice.c) */
RwSubSystemInfo *RwEngineGetSubSystemInfo(RwSubSystemInfo *subSystemInfo, RwInt32 subSystemIndex);
RwUInt32 _rwGetNumEngineInstances(void);

RwBool _rwDeviceSystemRequest(RwDevice *device, RwInt32 requestID, void *pOut, void *pInOut, RwInt32 numIn);

#endif /* BADEVICE_H */
