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
extern void *_rpMeshOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpMeshClose(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpGeometryOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpGeometryClose(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpLightOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpLightClose(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpSectorOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpSectorClose(void *instance, RwInt32 offset, RwInt32 size);
static void *WorldOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpBinaryWorldOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpBinaryWorldClose(void *instance, RwInt32 offset, RwInt32 size);
extern RwBool _rpWorldObjRegisterExtensions(void);
extern RwBool SkyMeshCachePluginAttach(void);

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
RpWorld *RpWorldForAllWorldSectors(RpWorld *world, RpWorldSectorCallBack fpCallBack, void *pData);

/* The BSP tree: a sector is a world sector (type < 0) or a plane sector splitting space in two */
#define rpWORLDMAXBSPDEPTH 64

struct RpSector
{
    RwInt32 type;
};

typedef struct RpPlaneSector
{
    RwInt32 type;
    RwReal value;
    RpSector *leftSubTree;
    RpSector *rightSubTree;
    RwReal leftValue;
    RwReal rightValue;
} RpPlaneSector;

enum
{
    rwSECTORATOMIC = -1,
    rwSECTORBUILD = -2
};

/* the links tying atomics and lights to the world sectors they're in */
typedef struct RpTie
{
    RwLLLink lAtomicInWorldSector;
    RpAtomic *apAtom;
    RwLLLink lWorldSectorInAtomic;
    RpWorldSector *worldSector;
} RpTie;

typedef struct RpLightTie
{
    RwLLLink lightInWorldSector;
    RpLight *light;
    RwLLLink WorldSectorInLight;
    RpWorldSector *sect;
} RpLightTie;

extern RwBool _rpTieDestroy(RpTie *tie);
extern RwBool _rpLightTieDestroy(RpLightTie *tie);
extern RwPluginRegistry sectorTKList;
extern RwBool RwResourcesFreeResEntry(RwResEntry *entry);
extern RwBool _rpMeshDestroy(RpMeshHeader *mesh);
extern const RwPluginRegistry *_rwPluginRegistryDeInitObject(const RwPluginRegistry *registry, void *object);

/* a plane sector's type is the byte offset of the coordinate it splits on */
#define GETCOORD(vect, type) (*(RwReal *)(((RwUInt8 *)(&(vect))) + (type)))
#define SETCOORD(vect, type, value) (GETCOORD(vect, type) = (value))

extern RwModuleInfo D_0066C3D0;
extern void _rpWorldPipelineClose(void);
extern RwBool _rpWorldPipelineOpen(void);
extern RwFreeList D_0082A9C8;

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
    state |= RwEngineRegisterPlugin(rpMESHGLOBALSSIZE, rwID_MESHMODULE, _rpMeshOpen, _rpMeshClose);
    state |= RwEngineRegisterPlugin(sizeof(RwFreeList *), rwID_GEOMETRYMODULE, _rpGeometryOpen, _rpGeometryClose);
    state |= RwEngineRegisterPlugin(sizeof(rpClumpGlobals), rwID_CLUMPMODULE, _rpClumpOpen, _rpClumpClose);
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

    if (!SkyMeshCachePluginAttach())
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
            RpWorldForAllWorldSectors(world, FindWorldSector, &search);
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


/* The game's worlds come from one allocation (rpWORLDSINGLEMALLOC), so unlike RenderWare's this frees no arrays */
void _rpWorldSectorDestroyRecurse(RpSector *sector)
{
    switch (sector->type)
    {
    case rwSECTORATOMIC:
    {
        RpWorldSector *worldSector = (RpWorldSector *)sector;
        RwLLLink *cur, *end;

        if (worldSector->repEntry)
        {
            RwResourcesFreeResEntry(worldSector->repEntry);
        }

        cur = rwLinkListGetFirstLLLink(&worldSector->collAtomicsInWorldSector);
        end = rwLinkListGetTerminator(&worldSector->collAtomicsInWorldSector);
        while (cur != end)
        {
            RpTie *tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);

            cur = rwLLLinkGetNext(cur);
            _rpTieDestroy(tie);
        }

        cur = rwLinkListGetFirstLLLink(&worldSector->lightsInWorldSector);
        end = rwLinkListGetTerminator(&worldSector->lightsInWorldSector);
        while (cur != end)
        {
            RpLightTie *lightTie = rwLLLinkGetData(cur, RpLightTie, lightInWorldSector);

            cur = rwLLLinkGetNext(cur);
            _rpLightTieDestroy(lightTie);
        }

        _rwPluginRegistryDeInitObject(&sectorTKList, worldSector);

        if (worldSector->mesh)
        {
            _rpMeshDestroy(worldSector->mesh);
            worldSector->mesh = NULL;
        }
        break;
    }
    case rwSECTORBUILD:
        break;
    default:
    {
        RpPlaneSector *planeSector = (RpPlaneSector *)sector;

        if (planeSector->leftSubTree)
        {
            _rpWorldSectorDestroyRecurse(planeSector->leftSubTree);
        }
        if (planeSector->rightSubTree)
        {
            _rpWorldSectorDestroyRecurse(planeSector->rightSubTree);
        }
        break;
    }
    }
}

RpWorld *RpWorldLock(RpWorld *world)
{
    RpSector *sector;
    RpSector *sectorStack[rpWORLDMAXBSPDEPTH];
    RwInt32 stack;

    sector = world->rootSector;
    stack = 0;

    /* not in Android: the game tests for a world without sectors */
    if (!sector)
    {
        return NULL;
    }

    while (stack >= 0)
    {
        if (sector->type < 0)
        {
            RpWorldSector *worldSector = (RpWorldSector *)sector;

            if (worldSector->mesh)
            {
                _rpMeshDestroy(worldSector->mesh);
                worldSector->mesh = NULL;
            }

            sector = sectorStack[stack--];
        }
        else
        {
            RpPlaneSector *planeSector = (RpPlaneSector *)sector;

            sector = planeSector->leftSubTree;
            sectorStack[++stack] = planeSector->rightSubTree;
        }
    }

    return world;
}

typedef struct RpBuildMesh RpBuildMesh;

extern RpBuildMesh *_rpBuildMeshCreate(RwUInt32 bufferSize);

/* builds an atomic sector's meshes from its triangles (RenderWare's WorldBuildMeshAtomicSector, a static function there;
   the game's isn't inlined) */
extern RpWorld *func_00388918(RpWorld *world, RpBuildMesh *buildMesh, RpWorldSector *worldSector, RpMaterial **matBase);

RpWorld *RpWorldUnlock(RpWorld *world)
{
    RpSector *sector;
    RpSector *sectorStack[rpWORLDMAXBSPDEPTH];
    RwInt32 stack;

    sector = world->rootSector;
    stack = 0;

    if (!sector)
    {
        /* A do-while(0) around the return: its loop note keeps this `return NULL` the block the mesh builder's
           failures share, right after its second call (0x389B84), as RenderWare's RWRETURN-style statement macros
           would. TODO(#1457): find the RenderWare macro this return came from */
        do
        {
            return NULL;
        } while (0);
    }

    while (stack >= 0)
    {
        if (sector->type < 0)
        {
            RpWorldSector *worldSector = (RpWorldSector *)sector;
            RpMaterial **matBase = &world->matList.materials[worldSector->matListWindowBase];

            if (!worldSector->mesh)
            {
                RpBuildMesh *buildMesh = _rpBuildMeshCreate(worldSector->numTriangles);

                if (!buildMesh)
                {
                    return NULL;
                }

                world = func_00388918(world, buildMesh, worldSector, matBase);
                if (!world)
                {
                    return NULL;
                }
            }

            sector = sectorStack[stack--];
        }
        else
        {
            RpPlaneSector *planeSector = (RpPlaneSector *)sector;

            sector = planeSector->leftSubTree;
            sectorStack[++stack] = planeSector->rightSubTree;
        }
    }

    return world;
}

RwBool _rpWorldFindBBox(RpWorld *world, RwBBox *boundingBox)
{
    RpSector *sector;
    RpSector *sectorStack[rpWORLDMAXBSPDEPTH];
    RwInt32 stack;
    RwBool doneFirst;

    sector = world->rootSector;
    stack = 0;
    doneFirst = FALSE;

    do
    {
        if (sector->type < 0)
        {
            RpWorldSector *worldSector = (RpWorldSector *)sector;

            if (!doneFirst)
            {
                RwBBoxInitialize(boundingBox, &worldSector->tightBoundingBox.inf);
                doneFirst = TRUE;
            }
            else
            {
                RwBBoxAddPoint(boundingBox, &worldSector->tightBoundingBox.inf);
            }
            RwBBoxAddPoint(boundingBox, &worldSector->tightBoundingBox.sup);

            sector = sectorStack[stack--];
        }
        else
        {
            RpPlaneSector *planeSector = (RpPlaneSector *)sector;

            sector = planeSector->leftSubTree;
            sectorStack[++stack] = planeSector->rightSubTree;
        }
    } while (stack >= 0);

    return TRUE;
}


RpWorld *_rpWorldSetupSectorBoundingBoxes(RpWorld *world)
{
    RwInt32 nStack;
    RpSector *sector, *sectorStack[rpWORLDMAXBSPDEPTH];
    RwBBox bbox, bboxStack[rpWORLDMAXBSPDEPTH];

    sector = world->rootSector;
    nStack = 0;
    bbox = world->boundingBox;

    while (nStack >= 0)
    {
        if (sector->type < 0)
        {
            RpWorldSector *worldSector = (RpWorldSector *)sector;

            worldSector->boundingBox = bbox;

            sector = sectorStack[nStack];
            bbox = bboxStack[nStack];
            nStack--;
        }
        else
        {
            RpPlaneSector *plane = (RpPlaneSector *)sector;

            nStack++;
            sectorStack[nStack] = plane->rightSubTree;
            bboxStack[nStack] = bbox;
            SETCOORD(bboxStack[nStack].inf, plane->type, plane->rightValue);

            SETCOORD(bbox.sup, plane->type, plane->leftValue);
            sector = plane->leftSubTree;
        }
    }

    return world;
}


RpWorld *RpWorldForAllMaterials(RpWorld *world, RpMaterialCallBack fpCallBack, void *pData)
{
    RwInt32 numMaterials = world->matList.numMaterials;
    RwInt32 i;
    for (i = 0; i < numMaterials; i++)
    {
        if (!fpCallBack(world->matList.materials[i], pData))
            return world;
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
    RpWorldForAllWorldSectors(world, WorldSectorInstance, NULL);
    world->flags = (world->flags & ~rpWORLDNATIVEINSTANCE) | rpWORLDNATIVE;

    return TRUE;
}

/* defined after RpWorldSectorGetWorld and RpWorldInstance, which call it rather than inline it (0x38a1a4,
   0x38a0bc) */
RpWorld *RpWorldForAllWorldSectors(RpWorld *world, RpWorldSectorCallBack fpCallBack, void *pData)
{
    RpSector *spaStack[rpWORLDMAXBSPDEPTH];
    RwInt32 nStack = 0;
    RpSector *spSect;

    spSect = world->rootSector;

    do
    {
        if (spSect->type < 0)
        {
            if (!fpCallBack((RpWorldSector *)spSect, pData))
            {
                return world;
            }

            spSect = spaStack[nStack--];
        }
        else
        {
            RpPlaneSector *pspPlane = (RpPlaneSector *)spSect;

            spSect = pspPlane->leftSubTree;
            spaStack[++nStack] = pspPlane->rightSubTree;
        }
    } while (nStack >= 0);

    return world;
}

extern RxPipeline *RxPipelineExecute(RxPipeline *pipe, void *data, RwBool tight);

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

    if (!RxPipelineExecute(pipeline, sector, TRUE))
    {
        return NULL;
    }

    return sector;
}

extern RwCamera *RwCameraForAllSectorsInFrustum(RwCamera *camera, RpWorldSectorCallBack callback, void *data);
extern const RwSphere *func_00377A48(RpAtomic *atomic);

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
    RwCameraForAllSectorsInFrustum((RwCamera *)RWSRCGLOBAL(curCamera), WorldSectorRender, world);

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

    RWWORLDGLOBAL(worldListFreeList) = RwFreeListCreateAndPreallocateSpace(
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
