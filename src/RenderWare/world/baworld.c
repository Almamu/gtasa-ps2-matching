#include <rwcore.h>
#include <rpworld.h>

#include <string.h>

#include "balight.h"
#include "baworobj.h"
#include "pipe/p2/mbr/wrldpipe.h"
/* RWERROR: rpdbgerr.h's release one, with the world plugin's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/baworld.c#2 $";

#include "baclump.h"

typedef struct RpListedWorld RpListedWorld;

struct RpListedWorld
{
    RpWorld *world;
    RwUInt32 memorySize;
    RwLLLink nextEl;
};

typedef struct rpWorldGlobals rpWorldGlobals;

struct rpWorldGlobals
{
    RwFreeList *worldListFreeList;
    RwLinkList worldListHead;
};

/* Android's module functions (bamateri.h, bageomet.h, baclump.h, basector.h, babinwor.h, baworobj.h, bapipew.h): not in
 * the SDK's headers */
#include "bamateri.h"
#include "bageomet.h"
#include "basector.h"
#include "babinwor.h"
#include "pipe/p2/bapipew.h"

/* RenderWare's (not in the DWARF) */
#define RWWORLDGLOBAL(var) (RWPLUGINOFFSET(rpWorldGlobals, RwEngineInstance, worldModule.globalsOffset)->var)

static RwModuleInfo worldModule;
static RwFreeList _rpWorldListFreeList;

/* the listed worlds' free list (the engine's worlds): entries per block, alignment and blocks made up front */
#define rpWORLDLISTFREELISTBLOCKSIZE 8  /* real name unknown */
#define rpWORLDLISTFREELISTALIGNMENT 4  /* real name unknown */
#define rpWORLDLISTFREELISTPREALLOCBLOCKS 1  /* real name unknown */

/* Android's (sizeof(RpWorld) is the original's 0x70), declared in rpworld.h: the file's .data (8d62d0) */
RwPluginRegistry worldTKList = {sizeof(RpWorld), sizeof(RpWorld), 0, 0, NULL, NULL};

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

void _rpWorldRegisterWorld(RpWorld *world, RwUInt32 memorySize)
{
    RpListedWorld *listedWorld;

    listedWorld = (RpListedWorld *)RwFreeListAlloc(RWWORLDGLOBAL(worldListFreeList),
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
            RwFreeListFree(RWWORLDGLOBAL(worldListFreeList), listedWorld);
            return;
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

RpWorld *RpWorldUnlock(RpWorld *world)
{
    RpSector *sector;
    RpSector *sectorStack[rpWORLDMAXBSPDEPTH];
    RwInt32 stack;

    sector = world->rootSector;
    stack = 0;

    /* not in Android: the game tests for a world without sectors, as in RpWorldLock */
    if (!sector)
    {
        return NULL;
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

                if (!WorldBuildMeshAtomicSector(world, buildMesh, worldSector, matBase))
                {
                    _rpBuildMeshDestroy(buildMesh);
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

RpWorld *RpWorldForAllMaterials(RpWorld *world, RpMaterialCallBack fpCallBack, void *pData)
{
    RwInt32 numMaterials = world->matList.numMaterials;
    RwInt32 i;

    for (i = 0; i < numMaterials; i++)
    {
        RpMaterial *material = world->matList.materials[i];

        if (!fpCallBack(material, pData))
        {
            break;
        }
    }

    return world;
}

RpWorld *RpWorldForAllWorldSectors(RpWorld *world, RpWorldSectorCallBack fpCallBack, void *pData)
{
    RpSector *spSect;
    RpSector *spaStack[rpWORLDMAXBSPDEPTH];
    RwInt32 nStack;

    spSect = world->rootSector;
    nStack = 0;

    while (nStack >= 0)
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
    }

    return world;
}

static void *WorldOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    worldModule.globalsOffset = offset;

    if (!_rpWorldPipelineOpen())
    {
        return NULL;
    }

    RWWORLDGLOBAL(worldListFreeList) = RwFreeListCreateAndPreallocateSpace(
        sizeof(RpListedWorld), rpWORLDLISTFREELISTBLOCKSIZE, rpWORLDLISTFREELISTALIGNMENT,
        rpWORLDLISTFREELISTPREALLOCBLOCKS, &_rpWorldListFreeList, rwMEMHINTDUR_GLOBAL | rwID_WORLD);
    if (!RWWORLDGLOBAL(worldListFreeList))
    {
        return NULL;
    }

    rwLinkListInitialize(&RWWORLDGLOBAL(worldListHead));

    worldModule.numInstances++;

    return instance;
}
