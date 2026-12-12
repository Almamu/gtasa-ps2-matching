#include <rwcore.h>
#include <rpworld.h>

#include "baclump.h"
#include "../src/plcore/batkreg.h"

enum
{
    rwID_MATERIALMODULE = 0x501,
    rwID_MESHMODULE,
    rwID_GEOMETRYMODULE,
    rwID_CLUMPMODULE,
    rwID_LIGHTMODULE,
    rwID_WORLDMODULE = 0x507,
    rwID_SECTORMODULE = 0x50A,
    rwID_BINWORLDMODULE,
    /* The mesh extension reserves 0x30 bytes in the registration at 0x003894CC. */
    rpMESHGLOBALSSIZE = 0x30
};

typedef struct rpWorldGlobals
{
    RwFreeList *worldListFreeList;
    RwLinkList worldListHead;
} rpWorldGlobals;

extern void *_rpMaterialOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpMaterialClose(void *instance, RwInt32 offset, RwInt32 size);
extern void *func_0037F340(void *instance, RwInt32 offset, RwInt32 size);
extern void *func_0037F8F8(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpGeometryOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpGeometryClose(void *instance, RwInt32 offset, RwInt32 size);
extern void *func_00378E70(void *instance, RwInt32 offset, RwInt32 size);
extern void *func_00378F40(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpLightOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *func_0037D0E8(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpSectorOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpSectorClose(void *instance, RwInt32 offset, RwInt32 size);
extern void *func_0038A448(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpBinaryWorldOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpBinaryWorldClose(void *instance, RwInt32 offset, RwInt32 size);
extern RwBool func_0038ADD8(void);
extern RwBool func_00396E78(void);

extern RwPluginRegistry worldTKList;
extern RwInt32 _rwPluginRegistryAddPluginStream(RwPluginRegistry *registry, RwUInt32 id,
                                                RwPluginDataChunkReadCallBack read,
                                                RwPluginDataChunkWriteCallBack write,
                                                RwPluginDataChunkGetSizeCallBack getSize);
extern RwInt32 _rwPluginRegistryAddPlgnStrmlwysCB(RwPluginRegistry *registry, RwUInt32 id,
                                                 RwPluginDataChunkAlwaysCallBack callback);
extern RwInt32 _rwPluginRegistryAddPlgnStrmRightsCB(RwPluginRegistry *registry, RwUInt32 id,
                                                   RwPluginDataChunkRightsCallBack callback);
extern RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 id);

extern RwModuleInfo D_0066C3D0;
extern void _rpWorldPipelineClose(void);

#define RWWORLDGLOBAL(var) (RWPLUGINOFFSET(rpWorldGlobals, RwEngineInstance, D_0066C3D0.globalsOffset)->var)

static void *WorldClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWWORLDGLOBAL(worldListFreeList))
    {
        RwFreeListDestroy(RWWORLDGLOBAL(worldListFreeList));
        RWWORLDGLOBAL(worldListFreeList) = NULL;
    }

    _rpWorldPipelineClose();

    D_0066C3D0.numInstances--;

    return instance;
}

RwBool RpWorldPluginAttach(void)
{
    RwInt32 state;

    state = RwEngineRegisterPlugin(sizeof(RwFreeList *), rwID_MATERIALMODULE, _rpMaterialOpen, _rpMaterialClose);
    state |= RwEngineRegisterPlugin(rpMESHGLOBALSSIZE, rwID_MESHMODULE, func_0037F340, func_0037F8F8);
    state |= RwEngineRegisterPlugin(sizeof(RwFreeList *), rwID_GEOMETRYMODULE, _rpGeometryOpen, _rpGeometryClose);
    state |= RwEngineRegisterPlugin(sizeof(rpClumpGlobals), rwID_CLUMPMODULE, func_00378E70, func_00378F40);
    state |= RwEngineRegisterPlugin(sizeof(RwFreeList *), rwID_LIGHTMODULE, _rpLightOpen, func_0037D0E8);
    state |= RwEngineRegisterPlugin(0, rwID_SECTORMODULE, _rpSectorOpen, _rpSectorClose);
    state |= RwEngineRegisterPlugin(sizeof(rpWorldGlobals), rwID_WORLDMODULE, func_0038A448, WorldClose);
    state |= RwEngineRegisterPlugin(0, rwID_BINWORLDMODULE, _rpBinaryWorldOpen, _rpBinaryWorldClose);

    if (state < 0)
    {
        return FALSE;
    }

    if (!func_0038ADD8())
    {
        return FALSE;
    }

    if (!_rpClumpRegisterExtensions())
    {
        return FALSE;
    }

    if (!func_00396E78())
    {
        return FALSE;
    }

    return TRUE;
}

RwInt32 RpWorldRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&worldTKList, size, pluginID, constructCB, destructCB, copyCB);

    return plug;
}

RwInt32 RpWorldRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                    RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&worldTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RpWorldSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&worldTKList, pluginID, alwaysCB);

    return plug;
}

RwInt32 RpWorldSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmRightsCB(&worldTKList, pluginID, rightsCB);

    return plug;
}

RwInt32 RpWorldGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&worldTKList, pluginID);

    return offset;
}

RwBool RpWorldValidatePlugins(RpWorld *world)
{
    RwBool valid = TRUE;

    return valid;
}
