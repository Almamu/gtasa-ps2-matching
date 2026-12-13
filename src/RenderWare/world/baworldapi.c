#include <rwcore.h>
#include <rpworld.h>

#include "baclump.h"
#include "../src/plcore/batkreg.h"
#include "../src/pipe/p2/pipelineglobals.h"

enum
{
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwID_MATERIALMODULE = 0x501,
    rwID_MESHMODULE,
    rwID_GEOMETRYMODULE,
    rwID_CLUMPMODULE,
    rwID_LIGHTMODULE,
    rwID_WORLDMODULE = 0x507,
    rwID_SECTORMODULE = 0x50A,
    rwID_BINWORLDMODULE,
    /* The mesh extension reserves 0x30 bytes in the registration at 0x003894CC. */
    rpMESHGLOBALSSIZE = 0x30,
    rpWORLDLISTFREELISTBLOCKSIZE = 8,
    rpWORLDLISTFREELISTALIGNMENT = 4,
    rpWORLDLISTFREELISTPREALLOCBLOCKS = 1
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
extern void *_rpLightClose(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpSectorOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpSectorClose(void *instance, RwInt32 offset, RwInt32 size);
static void *WorldOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpBinaryWorldOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpBinaryWorldClose(void *instance, RwInt32 offset, RwInt32 size);
extern RwBool _rpWorldObjRegisterExtensions(void);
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

typedef RpWorldSector *(*RpWorldSectorCallBack)(RpWorldSector *sector, void *data);
extern RpWorld *func_00389FA0(RpWorld *world, RpWorldSectorCallBack callback, void *data);

extern RwModuleInfo D_0066C3D0;
extern void _rpWorldPipelineClose(void);
extern RwBool _rpWorldPipelineOpen(void);
extern RwFreeList D_0082A9C8;
extern RwFreeList *func_00335D38(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment,
                               RwInt32 numBlocks, RwFreeList *freeList, RwUInt32 hint);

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
    state |= RwEngineRegisterPlugin(sizeof(RwFreeList *), rwID_LIGHTMODULE, _rpLightOpen, _rpLightClose);
    state |= RwEngineRegisterPlugin(0, rwID_SECTORMODULE, _rpSectorOpen, _rpSectorClose);
    state |= RwEngineRegisterPlugin(sizeof(rpWorldGlobals), rwID_WORLDMODULE, WorldOpen, WorldClose);
    state |= RwEngineRegisterPlugin(0, rwID_BINWORLDMODULE, _rpBinaryWorldOpen, _rpBinaryWorldClose);

    if (state < 0)
    {
        return FALSE;
    }

    if (!_rpWorldObjRegisterExtensions())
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

enum { rpWORLDSINGLEMALLOC = 1 };

typedef struct RpListedWorld
{
    RpWorld *world;
    RwUInt32 memorySize;
    RwLLLink nextEl;
} RpListedWorld;

typedef struct WorldSectorSearch
{
    const RpWorldSector *sector;
    RwBool found;
} WorldSectorSearch;

static RpWorldSector *FindWorldSector(RpWorldSector *sector, void *data)
{
    WorldSectorSearch *search = (WorldSectorSearch *)data;

    if (search->sector == sector)
    {
        search->found = TRUE;
        return NULL;
    }

    return sector;
}

RpWorld *RpWorldSectorGetWorld(const RpWorldSector *sector)
{
    RwLinkList *list = &RWWORLDGLOBAL(worldListHead);
    RwLLLink *cur = rwLinkListGetFirstLLLink(list);
    RwLLLink *end = rwLinkListGetTerminator(list);

    while (cur != end)
    {
        RpListedWorld *listedWorld = rwLLLinkGetData(cur, RpListedWorld, nextEl);
        RpWorld *world = listedWorld->world;

        if (world->object.privateFlags & rpWORLDSINGLEMALLOC)
        {
            if ((const RwUInt8 *)sector >= (const RwUInt8 *)world &&
                (const RwUInt8 *)sector < (const RwUInt8 *)world + listedWorld->memorySize)
            {
                return world;
            }
        }
        else
        {
            WorldSectorSearch search;

            search.sector = sector;
            search.found = FALSE;
            func_00389FA0(world, FindWorldSector, &search);
            if (search.found)
            {
                return listedWorld->world;
            }
        }

        cur = rwLLLinkGetNext(cur);
    }

    return NULL;
}

RpWorld *RpWorldForAllClumps(RpWorld *world, RpClumpCallBack fpCallBack, void *pData)
{
    if (rwLinkListGetFirstLLLink(&world->clumpList) != rwLinkListGetTerminator(&world->clumpList))
    {
        RwLLLink *cur, *next, *term;

        cur = rwLinkListGetFirstLLLink(&world->clumpList);
        term = rwLinkListGetTerminator(&world->clumpList);
        while (term != cur)
        {
            RpClump *clump = rwLLLinkGetData(cur, RpClump, inWorldLink);

            next = rwLLLinkGetNext(cur);
            if (!fpCallBack(clump, pData))
            {
                return world;
            }
            cur = next;
        }
    }

    return world;
}


RpWorld *RpWorldForAllLights(RpWorld *world, RpLightCallBack fpCallBack, void *pData)
{
    RwLLLink *cur, *next, *term;

    if (rwLinkListGetFirstLLLink(&world->directionalLightList) != rwLinkListGetTerminator(&world->directionalLightList))
    {
        cur = rwLinkListGetFirstLLLink(&world->directionalLightList);
        term = rwLinkListGetTerminator(&world->directionalLightList);
        while (term != cur)
        {
            RpLight *light = rwLLLinkGetData(cur, RpLight, inWorld);

            next = rwLLLinkGetNext(cur);
            if (!fpCallBack(light, pData))
            {
                return world;
            }
            cur = next;
        }
    }

    if (rwLinkListGetFirstLLLink(&world->lightList) != rwLinkListGetTerminator(&world->lightList))
    {
        cur = rwLinkListGetFirstLLLink(&world->lightList);
        term = rwLinkListGetTerminator(&world->lightList);
        while (term != cur)
        {
            RpLight *light = rwLLLinkGetData(cur, RpLight, inWorld);

            next = rwLLLinkGetNext(cur);
            if (!fpCallBack(light, pData))
            {
                return world;
            }
            cur = next;
        }
    }

    return world;
}

/* The sector link is followed by the light pointer at offset 0x8. */
typedef struct RpLightTie
{
    RwLLLink lightInWorldSector;
    RpLight *light;
} RpLightTie;

RwBool _rpWorldForAllGlobalLights(RpLightCallBack callBack, void *pData)
{
    RpWorld *world;
    RwLLLink *cur, *end, *next;

    world = (RpWorld *)RWSRCGLOBAL(curWorld);

    cur = rwLinkListGetFirstLLLink(&world->directionalLightList);
    end = rwLinkListGetTerminator(&world->directionalLightList);
    while (cur != end)
    {
        RpLight *light = rwLLLinkGetData(cur, RpLight, inWorld);

        next = rwLLLinkGetNext(cur);
        if (light)
        {
            if (!callBack(light, pData))
            {
                return TRUE;
            }
        }
        cur = next;
    }

    return TRUE;
}

RpWorldSector *_rpWorldSectorForAllLocalLights(RpWorldSector *sector, RpLightCallBack callBack, void *pData)
{
    RwLLLink *cur, *end, *next;

    cur = rwLinkListGetFirstLLLink(&sector->lightsInWorldSector);
    end = rwLinkListGetTerminator(&sector->lightsInWorldSector);
    while (cur != end)
    {
        RpLightTie *lightTie = rwLLLinkGetData(cur, RpLightTie, lightInWorldSector);

        next = rwLLLinkGetNext(cur);
        if (lightTie->light)
        {
            if (!callBack(lightTie->light, pData))
            {
                return sector;
            }
        }
        cur = next;
    }

    return sector;
}

extern RpWorldSector *_rpSectorDefaultRenderCallBack(RpWorldSector *sector);

RpWorld *RpWorldSetSectorRenderCallBack(RpWorld *world, RpWorldSectorCallBackRender fpCallBack)
{
    if (fpCallBack == NULL)
    {
        fpCallBack = _rpSectorDefaultRenderCallBack;
    }

    world->renderCallBack = fpCallBack;

    return world;
}

RpWorldSectorCallBackRender RpWorldGetSectorRenderCallBack(const RpWorld *world)
{
    return world->renderCallBack;
}

enum { rpWORLDNATIVE = 0x01000000, rpWORLDNATIVEINSTANCE = 0x02000000 };

extern void func_003910D8(RpWorldSector *sector);
extern RpWorldSector *RpWorldSectorRender(RpWorldSector *sector);

/* Inferred name for the sector instancing callback at 0x0038A4D8. */
static RpWorldSector *WorldSectorInstance(RpWorldSector *sector, void *data)
{
    func_003910D8(sector);
    RpWorldSectorRender(sector);

    return sector;
}

RwBool RpWorldInstance(RpWorld *world)
{
    if (world->flags & rpWORLDNATIVE)
    {
        return TRUE;
    }

    world->flags |= rpWORLDNATIVEINSTANCE;
    func_00389FA0(world, WorldSectorInstance, NULL);
    world->flags = (world->flags & ~rpWORLDNATIVEINSTANCE) | rpWORLDNATIVE;

    return TRUE;
}

extern RxPipeline *func_0036B7D8(RxPipeline *pipe, void *data, RwBool tight);

RpWorldSector *_rpSectorDefaultRenderCallBack(RpWorldSector *sector)
{
    RxPipeline *pipeline;

    if (sector->numTriangles <= 0)
    {
        return sector;
    }

    pipeline = sector->pipeline;
    if (!pipeline)
    {
        pipeline = ((RpWorld *)RWSRCGLOBAL(curWorld))->pipeline;
        if (!pipeline)
        {
            pipeline = RXPIPELINEGLOBAL(currentWorldSectorPipeline);
        }
    }

    if (!func_0036B7D8(pipeline, sector, TRUE))
    {
        return NULL;
    }

    return sector;
}

extern RwCamera *func_0038BA38(RwCamera *camera, RpWorldSectorCallBack callback, void *data);
extern const RwSphere *func_00377A48(RpAtomic *atomic);

/* The sector link is followed by the atomic pointer at offset 0x8. */
typedef struct RpTie
{
    RwLLLink lAtomicInWorldSector;
    RpAtomic *apAtom;
} RpTie;

static RpWorldSector *WorldSectorRender(RpWorldSector *sector, void *pData)
{
    if (RpWorldSectorRender(sector))
    {
        RwLLLink *cur, *end;

        cur = rwLinkListGetFirstLLLink(&sector->collAtomicsInWorldSector);
        end = rwLinkListGetTerminator(&sector->collAtomicsInWorldSector);
        while (cur != end)
        {
            RpTie *tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);
            RpAtomic *atomic = tie->apAtom;

            if (rwObjectTestFlags(atomic, rpATOMICRENDER))
            {
                if (atomic->renderFrame != RWSRCGLOBAL(renderFrame))
                {
                    if (RwCameraFrustumTestSphere((RwCamera *)RWSRCGLOBAL(curCamera),
                                                  func_00377A48(atomic)) != rwSPHEREOUTSIDE)
                    {
                        atomic->renderCallBack(atomic);
                    }

                    atomic->renderFrame = RWSRCGLOBAL(renderFrame);
                }
            }

            cur = rwLLLinkGetNext(cur);
        }
    }

    return sector;
}

RpWorld *RpWorldRender(RpWorld *world)
{
    func_0038BA38((RwCamera *)RWSRCGLOBAL(curCamera), WorldSectorRender, world);

    return world;
}

void _rpWorldRegisterWorld(RpWorld *world, RwUInt32 memorySize)
{
    RpListedWorld *listedWorld;

    listedWorld = (RpListedWorld *)RWSRCGLOBAL(memoryAlloc)(RWWORLDGLOBAL(worldListFreeList),
                                                          rwMEMHINTDUR_GLOBAL | rwID_WORLDMODULE);
    if (listedWorld)
    {
        listedWorld->world = world;
        listedWorld->memorySize = memorySize;
        rwLinkListAddLLLink(&RWWORLDGLOBAL(worldListHead), &listedWorld->nextEl);
    }
}

void _rpWorldUnregisterWorld(RpWorld *world)
{
    RwLLLink *cur, *end;

    end = rwLinkListGetTerminator(&RWWORLDGLOBAL(worldListHead));
    cur = end;
    while ((cur = rwLLLinkGetNext(cur)) != end)
    {
        RpListedWorld *listedWorld = rwLLLinkGetData(cur, RpListedWorld, nextEl);

        if (listedWorld->world == world)
        {
            rwLinkListRemoveLLLink(&listedWorld->nextEl);
            RWSRCGLOBAL(memoryFree)(RWWORLDGLOBAL(worldListFreeList), listedWorld);
            return;
        }
    }
}

static void *WorldOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    D_0066C3D0.globalsOffset = offset;

    if (!_rpWorldPipelineOpen())
    {
        return NULL;
    }

    RWWORLDGLOBAL(worldListFreeList) = func_00335D38(
        sizeof(RpListedWorld), rpWORLDLISTFREELISTBLOCKSIZE, rpWORLDLISTFREELISTALIGNMENT,
        rpWORLDLISTFREELISTPREALLOCBLOCKS, &D_0082A9C8, rwMEMHINTDUR_GLOBAL | rwID_WORLD);
    if (!RWWORLDGLOBAL(worldListFreeList))
    {
        return NULL;
    }

    rwLinkListInitialize(&RWWORLDGLOBAL(worldListHead));

    D_0066C3D0.numInstances++;

    return instance;
}
