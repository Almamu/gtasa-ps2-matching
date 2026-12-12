#include <string.h>

#include <rpuvanim.h>
#include <rtanim.h>

#include "RenderWare/tool/dict/rtdictschema.h"
#include "uvanimprivate.h"

extern RwModuleInfo rpUVAnimModule;
extern RwInt32 _rpUVAnimCustomDataFreeListBlockSize;
extern RwInt32 _rpUVAnimCustomDataFreeListPreallocBlocks;
extern RwFreeList *_rpUVAnimCustomDataFreeList;

extern RtAnimInterpolatorInfo _rpUVAnimLinearInterpolatorInfo;
extern RtAnimInterpolatorInfo _rpUVAnimParamInterpolatorInfo;

extern "C" RwFreeList *func_00335D38(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment,
    RwInt32 numBlocks, RwFreeList *freeList, RwUInt32 hint);
extern "C" void *func_004FF730(void *object, RwInt32 offset, RwInt32 size);
extern "C" void *func_004FF838(void *destination, const void *source, RwInt32 offset, RwInt32 size);
extern "C" RwStream *func_004FE968(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offset, RwInt32 size);
extern "C" RwStream *func_004FF968(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offset, RwInt32 size);
extern "C" RwInt32 func_004FFB60(const void *object, RwInt32 offset, RwInt32 size);

enum { rwMEMHINTDUR_GLOBAL = 0x40000 };

static void *UVAnimOpen(void *instance, RwInt32, RwInt32)
{
    _rpUVAnimCustomDataFreeList = func_00335D38(
        sizeof(_rpUVAnimCustomData), _rpUVAnimCustomDataFreeListBlockSize, sizeof(RwUInt32),
        _rpUVAnimCustomDataFreeListPreallocBlocks, _rpUVAnimCustomDataFreeList,
        rwMEMHINTDUR_GLOBAL | rwID_UVANIMPLUGIN);
    if (!_rpUVAnimCustomDataFreeList)
        instance = NULL;

    RtDictSchemaInit(&_rpUVAnimDictSchema);

    RtAnimRegisterInterpolationScheme(&_rpUVAnimLinearInterpolatorInfo);
    RtAnimRegisterInterpolationScheme(&_rpUVAnimParamInterpolatorInfo);

    rpUVAnimModule.numInstances++;

    return instance;
}

static void *UVAnimClose(void *instance, RwInt32, RwInt32)
{
    rpUVAnimModule.numInstances--;

    RtDictSchemaDestruct(&_rpUVAnimDictSchema);

    if (_rpUVAnimCustomDataFreeList)
    {
        RwFreeListDestroy(_rpUVAnimCustomDataFreeList);
        _rpUVAnimCustomDataFreeList = NULL;
    }

    return instance;
}

static void *UVAnimConstructor(void *object, RwInt32, RwInt32)
{
    memset(MATERIALUVANIMEXTFROMMATERIAL(object), 0, sizeof(RpUVAnimMaterialExtension));

    return object;
}

RwBool RpUVAnimPluginAttach(void)
{
    RwInt32 success;

    success = RwEngineRegisterPlugin(0, rwID_UVANIMPLUGIN, UVAnimOpen, UVAnimClose);
    if (success < 0)
        return FALSE;

    RpUVAnimMaterialGlobals.engineOffset = RpMaterialRegisterPlugin(
        sizeof(RpUVAnimMaterialExtension), rwID_UVANIMPLUGIN, UVAnimConstructor, func_004FF730, func_004FF838);

    success = RpMaterialRegisterPluginStream(rwID_UVANIMPLUGIN, func_004FE968, func_004FF968, func_004FFB60);

    return success >= 0 && RpUVAnimMaterialGlobals.engineOffset >= 0;
}
