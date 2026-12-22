#ifndef RW_BATKREG_H
#define RW_BATKREG_H

#include <rwplcore.h>

typedef RwBool (*RwPluginDataChunkAlwaysCallBack)(void *object, RwInt32 offset, RwInt32 size);
typedef RwBool (*RwPluginDataChunkRightsCallBack)(void *object, RwInt32 offset, RwInt32 size, RwUInt32 extraData);

typedef struct RwPluginRegEntry
{
    RwInt32 offset;
    RwInt32 size;
    RwUInt32 pluginID;
    RwPluginDataChunkReadCallBack readCB;
    RwPluginDataChunkWriteCallBack writeCB;
    RwPluginDataChunkGetSizeCallBack getSizeCB;
    RwPluginDataChunkAlwaysCallBack alwaysCB;
    RwPluginDataChunkRightsCallBack rightsCB;
    RwPluginObjectConstructor constructCB;
    RwPluginObjectDestructor destructCB;
    RwPluginObjectCopy copyCB;
    void *errStrCB;
    struct RwPluginRegEntry *nextRegEntry;
    struct RwPluginRegEntry *prevRegEntry;
    RwPluginRegistry *parentRegistry;
} RwPluginRegEntry;

struct RwPluginRegistry
{
    RwInt32 sizeOfStruct;
    RwInt32 origSizeOfStruct;
    RwInt32 maxSizeOfStruct;
    RwBool staticAlloc;
    RwPluginRegEntry *firstRegEntry;
    RwPluginRegEntry *lastRegEntry;
};

#ifdef __cplusplus
extern "C" {
#endif

RwBool _rwPluginRegistryOpen(void);
RwBool _rwPluginRegistryClose(void);

typedef RwError RegistryError;

extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);

#ifdef __cplusplus
}
#endif

#define SetRegistryError(code) \
    do \
    { \
        RegistryError error; \
        error.pluginID = 1; \
        error.errorCode = func_003331D8(code); \
        func_003332A0(&error); \
    } while (0)

#endif
