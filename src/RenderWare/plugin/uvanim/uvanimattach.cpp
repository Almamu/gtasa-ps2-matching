#include <string.h>

#include <rpuvanim.h>

#include "uvanimprivate.h"

extern "C" void *func_004FFC08(void *instance, RwInt32 offset, RwInt32 size);
extern "C" void *func_004FFC88(void *instance, RwInt32 offset, RwInt32 size);
extern "C" void *func_004FF6F8(void *object, RwInt32 offset, RwInt32 size);
extern "C" void *func_004FF730(void *object, RwInt32 offset, RwInt32 size);
extern "C" void *func_004FF838(void *destination, const void *source, RwInt32 offset, RwInt32 size);
extern "C" RwStream *func_004FE968(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offset, RwInt32 size);
extern "C" RwStream *func_004FF968(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offset, RwInt32 size);
extern "C" RwInt32 func_004FFB60(const void *object, RwInt32 offset, RwInt32 size);

static void *UVAnimConstructor(void *object, RwInt32, RwInt32)
{
    memset(MATERIALUVANIMEXTFROMMATERIAL(object), 0, sizeof(RpUVAnimMaterialExtension));

    return object;
}

RwBool RpUVAnimPluginAttach(void)
{
    RwInt32 success;

    success = RwEngineRegisterPlugin(0, rwID_UVANIMPLUGIN, func_004FFC08, func_004FFC88);
    if (success < 0)
        return FALSE;

    RpUVAnimMaterialGlobals.engineOffset = RpMaterialRegisterPlugin(
        sizeof(RpUVAnimMaterialExtension), rwID_UVANIMPLUGIN, UVAnimConstructor, func_004FF730, func_004FF838);

    success = RpMaterialRegisterPluginStream(rwID_UVANIMPLUGIN, func_004FE968, func_004FF968, func_004FFB60);

    return success >= 0 && RpUVAnimMaterialGlobals.engineOffset >= 0;
}
