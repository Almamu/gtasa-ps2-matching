#include "balight.h"
#include "RenderWare/src/plcore/bamemory.h"
#include <math.h>
#include <string.h>

#include "../src/plcore/batkreg.h"

typedef struct RpLightChunkInfo
{
    RwReal radius;
    RwReal red;
    RwReal green;
    RwReal blue;
    RwReal minusCosAngle;
    RwUInt32 typeAndFlags;
} RpLightChunkInfo;

enum
{
    rwCHUNKHEADERSIZE = 12,
    rwID_WORLDPLUGIN = 2,
    rwLIBRARYVERSION30300 = 0x30300,
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwLIBRARYBUILD = 0xFFFF,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwMEMHINTDUR_EVENT = 0x30000,
    rpLIGHTPRIVATENOCHROMA = 1,
    rpLIGHTSTREAMTYPESHIFT = 16,
    E_RW_BADVERSION = 0x80000004
};

RwModuleInfo lightModule;
RwPluginRegistry lightTKList = { sizeof(RpLight), sizeof(RpLight), 0, 0, NULL, NULL };
RwInt32 _rpLightFreeListBlockSize = 32;
RwInt32 _rpLightFreeListPreallocBlocks = 1;
/* (0x82A978) */
RwFreeList _rpLightFreeList;

extern RwInt32 _rwPluginRegistryAddPlgnStrmlwysCB(RwPluginRegistry *registry, RwUInt32 pluginID,
                                                 RwPluginDataChunkAlwaysCallBack callback);
extern RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 pluginID);
extern RwInt32 _rwPluginRegistryGetSize(const RwPluginRegistry *registry, const void *object);
extern const RwPluginRegistry *_rwPluginRegistryReadDataChunks(const RwPluginRegistry *registry, RwStream *stream,
                                                              void *object);
extern const RwPluginRegistry *_rwPluginRegistryWriteDataChunks(const RwPluginRegistry *registry, RwStream *stream,
                                                               const void *object);

extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern RwFreeList *RwFreeListForAllUsed(RwFreeList *list, void (*callback)(void *, void *), void *data);
extern void _rwObjectHasFrameReleaseFrame(void *object);

#define SetWorldError(code) \
    do \
    { \
        RegistryError error; \
        error.pluginID = rwID_WORLDPLUGIN; \
        error.errorCode = _rwerror(code); \
        RwErrorSet(&error); \
    } while (0)

#define rpLIGHTMINCONEANGLE 0.0f
#define rpLIGHTMAXCONEANGLE ((RwReal)M_PI)

#define RWLIGHTGLOBAL(var) (RWPLUGINOFFSET(rpLightGlobals, RwEngineInstance, lightModule.globalsOffset)->var)
#define RwStreamWriteChunkHeader(stream, type, size) \
    _rwStreamWriteVersionedChunkHeader(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)

static void LightTidyDestroyLight(void *object, void *data)
{
    RpLightDestroy(object);
}

RwObjectHasFrame *LightSync(RwObjectHasFrame *object)
{
    return object;
}

RpLight *RpLightSetRadius(RpLight *light, RwReal radius)
{
    RwFrame *frame = RpLightGetFrame(light);

    light->radius = radius;

    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    return light;
}

RpLight *RpLightSetColor(RpLight *light, const RwRGBAReal *color)
{
    light->color = *color;

    if ((light->color.red == light->color.green) && (light->color.red == light->color.blue))
    {
        rwObjectSetPrivateFlags(light, rpLIGHTPRIVATENOCHROMA);
    }
    else
    {
        rwObjectSetPrivateFlags(light, 0);
    }

    return light;
}

/* The arc cosine in place, as bageometapi.c's rwSqrtMacro(&maxRadSq, maxRadSq): the game keeps the cosine and the
   angle in one register ($f13) and copies it to $f0 at each return (0x0037CC48) */
RwReal RpLightGetConeAngle(const RpLight *light)
{
    RwReal angle = -light->minusCosAngle;

    RwIEEEACosfMacro(angle, angle);

    return angle;
}

RpLight *RpLightSetConeAngle(RpLight *light, RwReal angle)
{
    RwReal minusCosAngle;

    if ((angle < rpLIGHTMINCONEANGLE) || (angle > rpLIGHTMAXCONEANGLE))
    {
        return NULL;
    }

    minusCosAngle = -cosf(angle);
    light->minusCosAngle = minusCosAngle;

    return light;
}

RwInt32 RpLightRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&lightTKList, size, pluginID, constructCB, destructCB, copyCB);

    return plug;
}

RwInt32 RpLightRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                    RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&lightTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RpLightSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&lightTKList, pluginID, alwaysCB);

    return plug;
}

RwInt32 RpLightGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&lightTKList, pluginID);

    return offset;
}

RwBool RpLightValidatePlugins(const RpLight *light)
{
    return TRUE;
}

static inline RwUInt32 LightStreamGetSize(const RpLight *light)
{
    RwUInt32 size;

    size = sizeof(RpLightChunkInfo) + rwCHUNKHEADERSIZE;
    size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&lightTKList, light);

    return size;
}

RwUInt32 RpLightStreamGetSize(const RpLight *light)
{
    return LightStreamGetSize(light);
}

const RpLight *RpLightStreamWrite(const RpLight *light, RwStream *stream)
{
    RpLightChunkInfo lite;
    RpLightType type;

    if (!RwStreamWriteChunkHeader(stream, rwID_LIGHT, LightStreamGetSize(light)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(lite)))
    {
        return NULL;
    }

    lite.radius = light->radius;
    lite.red = light->color.red;
    lite.green = light->color.green;
    lite.blue = light->color.blue;
    lite.minusCosAngle = light->minusCosAngle;
    type = RpLightGetType(light);
    lite.typeAndFlags = (type << rpLIGHTSTREAMTYPESHIFT) | RpLightGetFlags(light);

    if (!RwStreamWrite(stream, &lite, sizeof(lite)))
    {
        return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&lightTKList, stream, light))
    {
        return NULL;
    }

    return light;
}

RpLight *RpLightStreamRead(RwStream *stream)
{
    RwUInt32 size;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RpLight *light;
        RpLightChunkInfo lite;

        memset(&lite, 0, sizeof(lite));
        if (RwStreamRead(stream, &lite, size) != size)
        {
            return NULL;
        }

        light = RpLightCreate((lite.typeAndFlags >> rpLIGHTSTREAMTYPESHIFT) & 0xff);
        if (!light)
        {
            return NULL;
        }

        light->radius = lite.radius;

        light->color.red = lite.red;
        light->color.green = lite.green;
        light->color.blue = lite.blue;

        if (version < rwLIBRARYVERSION30300)
        {
            /* The legacy record stores the cone angle's tangent (0x0037CFA0); the root is the bare sqrt.s (0x0037CFB8),
               which the unit's -ffast-math gives */
            RwReal tangent = lite.minusCosAngle;
            RwReal cosSquared = 1.0f / (tangent * tangent + 1.0f);
            RwReal cosine;

            rwSqrtMacro(&cosine, cosSquared);
            light->minusCosAngle = -cosine;
        }
        else
        {
            light->minusCosAngle = lite.minusCosAngle;
        }

        if ((light->color.red == light->color.green) && (light->color.red == light->color.blue))
        {
            rwObjectSetPrivateFlags(light, rpLIGHTPRIVATENOCHROMA);
        }
        else
        {
            rwObjectSetPrivateFlags(light, 0);
        }

        RpLightSetFlags(light, lite.typeAndFlags & 0xff);

        if (!_rwPluginRegistryReadDataChunks(&lightTKList, stream, light))
        {
            return NULL;
        }

        return light;
    }
    else
    {
        SetWorldError(E_RW_BADVERSION);
        return NULL;
    }
}

RpLightChunkInfo *_rpLightChunkInfoRead(RwStream *stream, RpLightChunkInfo *lightChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size, readSize;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
    {
        return NULL;
    }

    readSize = sizeof(RpLightChunkInfo);
    memset(lightChunkInfo, 0, readSize);
    if (RwStreamRead(stream, lightChunkInfo, readSize) != readSize)
    {
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;

    RwStreamSkip(stream, size - readSize);

    return lightChunkInfo;
}

RwBool RpLightDestroy(RpLight *light)
{
    _rwPluginRegistryDeInitObject(&lightTKList, light);

    _rwObjectHasFrameReleaseFrame(light);

    RWSRCGLOBAL(memoryFree)(RWLIGHTGLOBAL(lightFreeList), light);

    return TRUE;
}

RpLight *RpLightCreate(RwInt32 type)
{
    RpLight *light;

    light = (RpLight *)RWSRCGLOBAL(memoryAlloc)(RWLIGHTGLOBAL(lightFreeList), rwMEMHINTDUR_EVENT | rwID_LIGHT);
    if (!light)
    {
        return NULL;
    }

    rwObjectInitialize(light, rpLIGHT, type);
    light->object.sync = LightSync;

    light->radius = (RwReal)(0);

    light->color.red = (RwReal)(1);
    light->color.green = (RwReal)(1);
    light->color.blue = (RwReal)(1);
    light->color.alpha = (RwReal)(1);
    light->minusCosAngle = (RwReal)(0);

    rwObjectSetPrivateFlags(light, rpLIGHTPRIVATENOCHROMA);

    rwLinkListInitialize(&light->WorldSectorsInLight);
    rwLLLinkInitialize(&light->inWorld);

    light->lightFrame = RWSRCGLOBAL(lightFrame) - 1;

    RpLightSetFlags(light, rpLIGHTLIGHTATOMICS | rpLIGHTLIGHTWORLD);

    _rwPluginRegistryInitObject(&lightTKList, light);

    return light;
}

void *_rpLightClose(void *instance, RwInt32 offset, RwInt32 size)
{
    RwFreeListForAllUsed(RWLIGHTGLOBAL(lightFreeList), LightTidyDestroyLight, NULL);
    RwFreeListDestroy(RWLIGHTGLOBAL(lightFreeList));
    RWLIGHTGLOBAL(lightFreeList) = NULL;

    lightModule.numInstances--;

    return instance;
}

void RpLightSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpLightFreeListBlockSize = blockSize;
    _rpLightFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rpLightOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    lightModule.globalsOffset = offset;

    RWLIGHTGLOBAL(lightFreeList) =
        RwFreeListCreateAndPreallocateSpace(lightTKList.sizeOfStruct, _rpLightFreeListBlockSize, 16,
                      _rpLightFreeListPreallocBlocks, &_rpLightFreeList,
                      rwMEMHINTDUR_GLOBAL | rwID_LIGHT);
    if (RWLIGHTGLOBAL(lightFreeList))
    {
        lightModule.numInstances++;

        return instance;
    }

    return NULL;
}

/* two words at the end of the file's .sdata that nothing refers to: unreferenced small static consts, which ee-gcc
 * keeps (names invented) */
static const RwInt32 lightUnused0 = 0;
static const RwInt32 lightUnused1 = 0;
