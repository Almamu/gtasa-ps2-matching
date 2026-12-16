#include <rwcore.h>
#include <rpworld.h>

#include <string.h>

#include "../src/plcore/batkreg.h"

extern RwStream *func_00332F40(RwStream *stream, const void *data, RwUInt32 bytes);

extern RwUInt32 lastSeenSectExtraData;
extern RwUInt32 lastSeenWorldExtraData;
extern RwUInt32 lastSeenWorldRightsPluginId;
extern RwUInt32 lastSeenSectRightsPluginId;

static RwModuleInfo binWorldModule;

void *_rpBinaryWorldClose(void *instance, RwInt32 offset, RwInt32 size)
{
    binWorldModule.numInstances--;

    return instance;
}

void *_rpBinaryWorldOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    binWorldModule.numInstances++;

    return instance;
}

RwStream *_rpReadWorldRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size)
{
    if (!RwStreamReadInt32(s, &lastSeenWorldRightsPluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (len == sizeof(RwInt32) * 2)
    {
        if (!RwStreamReadInt32(s, &lastSeenWorldExtraData, sizeof(RwInt32)))
        {
            return NULL;
        }
    }

    return s;
}

RwStream *_rpWriteWorldRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorld *world = (const RpWorld *)obj;

    if (!func_00332F40(s, &world->pipeline->pluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!func_00332F40(s, &world->pipeline->pluginData, sizeof(RwInt32)))
    {
        return NULL;
    }

    return s;
}

RwInt32 _rpSizeWorldRights(const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorld *world = (const RpWorld *)obj;

    if (world->pipeline && world->pipeline->pluginId)
    {
        return sizeof(RwInt32) * 2;
    }

    return 0;
}

RwStream *_rpReadSectRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size)
{
    if (!RwStreamReadInt32(s, &lastSeenSectRightsPluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (len == sizeof(RwInt32) * 2)
    {
        if (!RwStreamReadInt32(s, &lastSeenSectExtraData, sizeof(RwInt32)))
        {
            return NULL;
        }
    }

    return s;
}

RwStream *_rpWriteSectRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorldSector *sector = (const RpWorldSector *)obj;

    if (!func_00332F40(s, &sector->pipeline->pluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!func_00332F40(s, &sector->pipeline->pluginData, sizeof(RwInt32)))
    {
        return NULL;
    }

    return s;
}

RwInt32 _rpSizeSectRights(const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorldSector *sector = (const RpWorldSector *)obj;

    if (sector->pipeline && sector->pipeline->pluginId)
    {
        return sizeof(RwInt32) * 2;
    }

    return 0;
}

enum
{
    rwCHUNKHEADERSIZE = 12,
    rwID_WORLDPLUGIN = 2,
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYVERSION34001 = 0x34001,
    rwLIBRARYCURRENTVERSION = 0x36003,
    E_RW_BADVERSION = 0x80000004
};

#define SetWorldError(code) \
    do \
    { \
        RegistryError error; \
        error.pluginID = rwID_WORLDPLUGIN; \
        error.errorCode = func_003331D8(code); \
        func_003332A0(&error); \
    } while (0)

typedef struct _rpWorldSector
{
    RwInt32 matListWindowBase;
    RwInt32 numTriangles;
    RwInt32 numVertices;
    RwV3d inf;
    RwV3d sup;
    /* The writer at 0x003754A0 leaves this word reserved. */
    RwInt32 reserved;
    RwInt32 unused;
} _rpWorldSector;

typedef struct _rpPlaneSector
{
    RwInt32 type;
    RwReal value;
    RwBool leftIsWorldSector;
    RwBool rightIsWorldSector;
    RwReal leftValue;
    RwReal rightValue;
} _rpPlaneSector;

typedef struct _rpWorld
{
    RwBool rootIsWorldSector;
    RwV3d invWorldOrigin;
    RwInt32 numTriangles;
    RwInt32 numVertices;
    RwInt32 numPlaneSectors;
    RwInt32 numWorldSectors;
    RwInt32 colSectorSize;
    RwInt32 format;
    RwBBox boundingBox;
} _rpWorld;

typedef struct rpWorldChunkInfo34000
{
    RwBool rootIsWorldSector;
    RwV3d invWorldOrigin;
    RwSurfaceProperties surfaceProps;
    RwInt32 numTriangles;
    RwInt32 numVertices;
    RwInt32 numPlaneSectors;
    RwInt32 numWorldSectors;
    RwInt32 colSectorSize;
    RwInt32 format;
} rpWorldChunkInfo34000;

_rpWorldSector *_rpWorldSectorChunkInfoRead(RwStream *stream, _rpWorldSector *worldSectorChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
    {
        return NULL;
    }

    memset(worldSectorChunkInfo, 0, sizeof(_rpWorldSector));

    if (RwStreamRead(stream, worldSectorChunkInfo, sizeof(_rpWorldSector)) != sizeof(_rpWorldSector))
    {
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;
    RwStreamSkip(stream, size - sizeof(_rpWorldSector));

    return worldSectorChunkInfo;
}

_rpPlaneSector *_rpPlaneSectorChunkInfoRead(RwStream *stream, _rpPlaneSector *planeSectorChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
    {
        return NULL;
    }

    memset(planeSectorChunkInfo, 0, sizeof(_rpPlaneSector));

    if (RwStreamRead(stream, planeSectorChunkInfo, sizeof(_rpPlaneSector)) != sizeof(_rpPlaneSector))
    {
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;
    RwStreamSkip(stream, size - sizeof(_rpPlaneSector));

    return planeSectorChunkInfo;
}

_rpWorld *_rpWorldChunkInfoRead(RwStream *stream, _rpWorld *worldChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        SetWorldError(E_RW_BADVERSION);
        return NULL;
    }

    memset(worldChunkInfo, 0, sizeof(_rpWorld));

    if (version < rwLIBRARYVERSION34001)
    {
        rpWorldChunkInfo34000 old;

        memset(&old, 0, sizeof(old));

        if (RwStreamRead(stream, &old, size) != size)
        {
            return NULL;
        }

        worldChunkInfo->rootIsWorldSector = old.rootIsWorldSector;
        worldChunkInfo->invWorldOrigin = old.invWorldOrigin;
        worldChunkInfo->numTriangles = old.numTriangles;
        worldChunkInfo->numVertices = old.numVertices;
        worldChunkInfo->numPlaneSectors = old.numPlaneSectors;
        worldChunkInfo->numWorldSectors = old.numWorldSectors;
        worldChunkInfo->colSectorSize = old.colSectorSize;
        worldChunkInfo->format = old.format;
    }
    else
    {
        if (RwStreamRead(stream, worldChunkInfo, size) != size)
        {
            return NULL;
        }
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;

    return worldChunkInfo;
}

/* The BSP tree: a sector is a world sector (type < 0) or a plane sector splitting space in two (baworldapi.c has the
   same) */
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
    rpWORLDPRELIT = 0x00000008,
    rpWORLDNORMALS = 0x00000010,
    rpWORLDSECTORSOVERLAP = 0x40000000,
    rpWORLDNATIVE = 0x01000000,
    rwLIBRARYBUILD = 0xFFFF
};

#define RpWorldGetFlags(world) ((world)->flags)

/* a world's texture coordinate sets' count, as its format holds it (rpworld.h's rpWORLDTEXCOORDSETS) */
#define rpWORLDTEXCOORDSETS(_n) (((_n) & 0xff) << 16)

extern RwPluginRegistry sectorTKList;
extern RwPluginRegistry worldTKList;
extern RwInt32 _rwPluginRegistryGetSize(const RwPluginRegistry *registry, const void *object);
extern const RwPluginRegistry *_rwPluginRegistryWriteDataChunks(const RwPluginRegistry *registry, RwStream *stream,
                                                                const void *object);
extern RwUInt32 _rpMaterialListStreamGetSize(const RpMaterialList *matList);
extern const RpMaterialList *_rpMaterialListStreamWrite(const RpMaterialList *matList, RwStream *stream);
/* _rwStreamWriteVersionedChunkHeader */
extern RwStream *func_00332E50(RwStream *stream, RwInt32 type, RwInt32 size, RwUInt32 version, RwUInt32 buildNum);

#define RwStreamWriteChunkHeader(stream, type, size) \
    func_00332E50(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)

static RwUInt32 WorldSectorStreamGetSizeActual(const RpWorldSector *worldSector, const RpWorld *world, RwUInt32 flags)
{
    RwUInt32 size;

    size = sizeof(_rpWorldSector);

    if (!(RpWorldGetFlags(world) & rpWORLDNATIVE))
    {
        size += sizeof(RwV3d) * worldSector->numVertices;

        if (flags & rpWORLDNORMALS)
        {
            size += sizeof(RpVertexNormal) * worldSector->numVertices;
        }

        if (flags & rpWORLDPRELIT)
        {
            size += sizeof(RwRGBA) * worldSector->numVertices;
        }

        size += sizeof(RwTexCoords) * worldSector->numVertices * world->numTexCoordSets;
        size += sizeof(RpTriangle) * worldSector->numTriangles;
    }

    return size;
}

static RwUInt32 WorldSectorStreamGetSize(const RpWorldSector *worldSector, const RpWorld *world, RwUInt32 flags)
{
    RwUInt32 size;

    size = WorldSectorStreamGetSizeActual(worldSector, world, flags) + rwCHUNKHEADERSIZE;
    size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&sectorTKList, worldSector);

    return size;
}

static RwUInt32 PlaneSectorStreamGetSize(const RpPlaneSector *planeSector, const RpWorld *world, RwUInt32 flags)
{
    RwUInt32 size;

    size = sizeof(_rpPlaneSector) + rwCHUNKHEADERSIZE;

    if (planeSector->leftSubTree->type < 0)
    {
        size += rwCHUNKHEADERSIZE + WorldSectorStreamGetSize((RpWorldSector *)planeSector->leftSubTree, world, flags);
    }
    else
    {
        size += rwCHUNKHEADERSIZE + PlaneSectorStreamGetSize((RpPlaneSector *)planeSector->leftSubTree, world, flags);
    }

    if (planeSector->rightSubTree->type < 0)
    {
        size += rwCHUNKHEADERSIZE + WorldSectorStreamGetSize((RpWorldSector *)planeSector->rightSubTree, world, flags);
    }
    else
    {
        size += rwCHUNKHEADERSIZE + PlaneSectorStreamGetSize((RpPlaneSector *)planeSector->rightSubTree, world, flags);
    }

    return size;
}

RwUInt32 RpWorldStreamGetSize(const RpWorld *world)
{
    RwUInt32 size;
    RwUInt32 flags = RpWorldGetFlags(world);

    size = sizeof(_rpWorld) + rwCHUNKHEADERSIZE;
    size += _rpMaterialListStreamGetSize(&world->matList) + rwCHUNKHEADERSIZE;

    if (world->rootSector->type < 0)
    {
        size += rwCHUNKHEADERSIZE + WorldSectorStreamGetSize((RpWorldSector *)world->rootSector, world, flags);
    }
    else
    {
        size += rwCHUNKHEADERSIZE + PlaneSectorStreamGetSize((RpPlaneSector *)world->rootSector, world, flags);
    }

    size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&worldTKList, world);

    return size;
}

extern RwStream *RwStreamWriteInt16(RwStream *stream, const RwInt16 *ints, RwUInt32 numBytes);

static const RpWorldSector *WorldSectorStreamWrite(const RpWorldSector *worldSector, RwStream *stream, const RpWorld *world,
                                                   RwUInt32 flags);
static const RpPlaneSector *PlaneSectorStreamWrite(const RpPlaneSector *planeSector, RwStream *stream, const RpWorld *world,
                                                   RwUInt32 flags);

static void WorldFindSize(const RpWorld *world, RwInt32 *numTriangles, RwInt32 *numVertices, RwInt32 *numPlaneSectors,
                          RwInt32 *numWorldSectors)
{
    RwInt32 nStack = 0;
    RpSector *spaStack[rpWORLDMAXBSPDEPTH];
    RpSector *spSect = world->rootSector;

    *numTriangles = 0;
    *numVertices = 0;
    *numPlaneSectors = 0;
    *numWorldSectors = 0;

    do
    {
        if (spSect->type < 0)
        {
            RpWorldSector *worldSector = (RpWorldSector *)spSect;

            (*numWorldSectors)++;
            (*numTriangles) += worldSector->numTriangles;
            (*numVertices) += worldSector->numVertices;

            spSect = spaStack[nStack--];
        }
        else
        {
            RpPlaneSector *pspPlane = (RpPlaneSector *)spSect;

            (*numPlaneSectors)++;

            spSect = pspPlane->leftSubTree;
            spaStack[++nStack] = pspPlane->rightSubTree;
        }
    } while (nStack >= 0);
}

const RpWorld *RpWorldStreamWrite(const RpWorld *world, RwStream *stream)
{
    _rpWorld w;
    RwInt32 numTriangles, numVertices;
    RwInt32 numPlaneSectors, numWorldSectors;
    RwUInt32 flags;

    flags = RpWorldGetFlags(world);

    if (!RwStreamWriteChunkHeader(stream, rwID_WORLD, RpWorldStreamGetSize(world)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(w)))
    {
        return NULL;
    }

    WorldFindSize(world, &numTriangles, &numVertices, &numPlaneSectors, &numWorldSectors);

    w.format = flags | rpWORLDTEXCOORDSETS(world->numTexCoordSets) | rpWORLDSECTORSOVERLAP;
    w.rootIsWorldSector = (world->rootSector->type < 0);
    RwV3dScale(&w.invWorldOrigin, &world->worldOrigin, -1.0f);
    w.numVertices = numVertices;
    w.numTriangles = numTriangles;
    w.numPlaneSectors = numPlaneSectors;
    w.numWorldSectors = numWorldSectors;
    w.colSectorSize = 0;
    w.boundingBox = world->boundingBox;

    if (!RwStreamWrite(stream, &w, sizeof(w)))
    {
        return NULL;
    }

    if (!_rpMaterialListStreamWrite(&world->matList, stream))
    {
        return NULL;
    }

    if (world->rootSector->type < 0)
    {
        if (!WorldSectorStreamWrite((const RpWorldSector *)world->rootSector, stream, world, flags))
        {
            return NULL;
        }
    }
    else
    {
        if (!PlaneSectorStreamWrite((const RpPlaneSector *)world->rootSector, stream, world, flags))
        {
            return NULL;
        }
    }

    if (!_rwPluginRegistryWriteDataChunks(&worldTKList, stream, world))
    {
        return NULL;
    }

    return world;
}

static const RpWorldSector *WorldSectorStreamWrite(const RpWorldSector *worldSector, RwStream *stream,
                                                   const RpWorld *world, RwUInt32 flags)
{
    _rpWorldSector ws;

    if (!RwStreamWriteChunkHeader(stream, rwID_ATOMICSECT, WorldSectorStreamGetSize(worldSector, world, flags)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, WorldSectorStreamGetSizeActual(worldSector, world, flags)))
    {
        return NULL;
    }

    ws.matListWindowBase = worldSector->matListWindowBase;
    ws.numTriangles = worldSector->numTriangles;
    ws.numVertices = worldSector->numVertices;
    ws.inf = worldSector->tightBoundingBox.inf;
    ws.sup = worldSector->tightBoundingBox.sup;
    ws.unused = 0;

    if (!RwStreamWrite(stream, &ws, sizeof(ws)))
    {
        return NULL;
    }

    if (!(world->flags & rpWORLDNATIVE))
    {
        if (worldSector->numVertices)
        {
            RwInt32 vertexSize = sizeof(RwV3d) * worldSector->numVertices;

            if (!RwStreamWriteReal(stream, (const RwReal *)worldSector->vertices, vertexSize))
            {
                return NULL;
            }

            if (flags & rpWORLDNORMALS)
            {
                RwInt32 normalSize = sizeof(RpVertexNormal) * worldSector->numVertices;

                if (!RwStreamWrite(stream, worldSector->normals, normalSize))
                {
                    return NULL;
                }
            }

            if (flags & rpWORLDPRELIT)
            {
                RwInt32 preLitLumSize = sizeof(RwRGBA) * worldSector->numVertices;

                if (!RwStreamWrite(stream, worldSector->preLitLum, preLitLumSize))
                {
                    return NULL;
                }
            }

            if (world->numTexCoordSets > 0)
            {
                RwInt32 i;
                RwInt32 texCoordsSize = worldSector->numVertices * sizeof(RwTexCoords);

                for (i = 0; i < world->numTexCoordSets; i++)
                {
                    if (!RwStreamWriteReal(stream, (RwReal *)worldSector->texCoords[i], texCoordsSize))
                    {
                        return NULL;
                    }
                }
            }
        }

        if (worldSector->numTriangles)
        {
            RwInt32 triangleSize = sizeof(RpTriangle) * worldSector->numTriangles;

            if (!RwStreamWriteInt16(stream, (const RwInt16 *)worldSector->triangles, triangleSize))
            {
                return NULL;
            }
        }
    }

    if (!_rwPluginRegistryWriteDataChunks(&sectorTKList, stream, worldSector))
    {
        return NULL;
    }

    return worldSector;
}

static const RpPlaneSector *PlaneSectorStreamWrite(const RpPlaneSector *planeSector, RwStream *stream, const RpWorld *world,
                                                   RwUInt32 flags)
{
    _rpPlaneSector ps;
    const RpSector *sector;

    if (!RwStreamWriteChunkHeader(stream, rwID_PLANESECT, PlaneSectorStreamGetSize(planeSector, world, flags)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(ps)))
    {
        return NULL;
    }

    ps.type = planeSector->type;
    ps.value = planeSector->value;
    ps.leftIsWorldSector = (planeSector->leftSubTree->type < 0);
    ps.rightIsWorldSector = (planeSector->rightSubTree->type < 0);
    ps.leftValue = planeSector->leftValue;
    ps.rightValue = planeSector->rightValue;

    if (!RwStreamWrite(stream, &ps, sizeof(ps)))
    {
        return NULL;
    }

    sector = planeSector->leftSubTree;
    if (sector->type < 0)
    {
        if (!WorldSectorStreamWrite((const RpWorldSector *)sector, stream, world, flags))
        {
            return NULL;
        }
    }
    else
    {
        if (!PlaneSectorStreamWrite((const RpPlaneSector *)sector, stream, world, flags))
        {
            return NULL;
        }
    }

    sector = planeSector->rightSubTree;
    if (sector->type < 0)
    {
        if (!WorldSectorStreamWrite((const RpWorldSector *)sector, stream, world, flags))
        {
            return NULL;
        }
    }
    else
    {
        if (!PlaneSectorStreamWrite((const RpPlaneSector *)sector, stream, world, flags))
        {
            return NULL;
        }
    }

    return planeSector;
}

enum
{
    rwSECTORATOMIC = -1,
    rpWORLDTEXTURED = 0x00000004,
    rpWORLDTEXTURED2 = 0x00000080,
    rpWORLDSINGLEMALLOC = 0x01,
    rwLIBRARYVERSION34003 = 0x34003,
    rwLIBRARYVERSION36002 = 0x36002,
    rwMEMHINTDUR_EVENT = 0x30000,
    E_RW_NOMEM = 0x80000013
};

/* a world's format: its texture coordinate sets' count, where rpWORLDTEXCOORDSETS puts it (real names unknown) */
#define rpWORLDTEXCOORDSETSMASK 0x00ff0000
#define rpWORLDTEXCOORDSETSSHIFT 16

#define rwObjectTestPrivateFlags(o, f) ((((const RwObject *)(o))->privateFlags) & (RwUInt8)(f))

/* RenderWare's release RWERROR, with the world plugin's ID */
#define RWERROR(ecode) \
    MACRO_START \
    { \
        RwError _rwErrorCode; \
        _rwErrorCode.pluginID = rwID_WORLDPLUGIN; \
        _rwErrorCode.errorCode = func_003331D8 ecode; \
        func_003332A0(&_rwErrorCode); \
    } \
    MACRO_STOP

extern RwStream *RwStreamReadInt16(RwStream *stream, RwInt16 *ints, RwUInt32 numBytes);
extern const RwPluginRegistry *_rwPluginRegistryInitObject(const RwPluginRegistry *registry, void *object);
extern const RwPluginRegistry *_rwPluginRegistryReadDataChunks(const RwPluginRegistry *registry, RwStream *stream,
                                                               void *object);
extern const RwPluginRegistry *_rwPluginRegistryInvokeRights(const RwPluginRegistry *registry, RwUInt32 id,
                                                             void *obj, RwUInt32 extraData);
extern RpSector *_rpWorldSectorDeinstanceAll(RpSector *sector);
extern RpSector *_rpWorldSectorDestroyRecurse(RpSector *sector);
extern RpMaterialList *_rpMaterialListStreamRead(RwStream *stream, RpMaterialList *matList);
extern RpWorld *_rpWorldRegisterWorld(RpWorld *world, RwUInt32 memorySize);
extern RpWorld *_rpWorldUnregisterWorld(RpWorld *world);
extern RpWorld *_rpWorldFindBBox(RpWorld *world, RwBBox *boundingBox);
extern RpWorld *_rpWorldSetupSectorBoundingBoxes(RpWorld *world);
extern RpWorld *RpWorldSetSectorRenderCallBack(RpWorld *world, RpWorldSectorCallBackRender fpCallBack);
extern RpWorld *RpWorldUnlock(RpWorld *world);
extern RwBool RpWorldDestroy(RpWorld *world);
extern RpMaterial *RpMaterialSetTexture(RpMaterial *material, RwTexture *texture);

/* the world's single allocation handed out in order */
static void *BinaryWorldMalloc(RwUInt8 **binaryWorldMallocAddr, RwInt32 size)
{
    void *pMemory;

    pMemory = *binaryWorldMallocAddr;
    *binaryWorldMallocAddr += size;

    return pMemory;
}

static RpWorldSector *WorldSectorStreamRead(RwStream *stream, RwUInt8 **memory, RpWorld *world, RwUInt32 flags)
{
    RwUInt32 version;
    RwBool status = TRUE;
    _rpWorldSector ws;
    RpWorldSector *worldSector;
    RwInt32 i;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, NULL, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    if (RwStreamRead(stream, &ws, sizeof(ws)) != sizeof(ws))
    {
        return NULL;
    }

    worldSector = (RpWorldSector *)BinaryWorldMalloc(memory, sectorTKList.sizeOfStruct);
    if (!worldSector)
    {
        RWERROR((E_RW_NOMEM, sectorTKList.sizeOfStruct));
        return NULL;
    }

    worldSector->type = rwSECTORATOMIC;
    worldSector->tightBoundingBox.inf = ws.inf;
    worldSector->tightBoundingBox.sup = ws.sup;
    worldSector->matListWindowBase = (RwUInt16)ws.matListWindowBase;
    worldSector->numTriangles = (RwUInt16)ws.numTriangles;
    worldSector->numVertices = (RwUInt16)ws.numVertices;
    worldSector->triangles = NULL;
    worldSector->vertices = NULL;
    worldSector->preLitLum = NULL;
    worldSector->normals = NULL;
    memset(worldSector->texCoords, 0, sizeof(worldSector->texCoords));
    worldSector->pipeline = NULL;
    worldSector->repEntry = NULL;
    worldSector->mesh = NULL;
    rwLinkListInitialize(&worldSector->collAtomicsInWorldSector);
    rwLinkListInitialize(&worldSector->lightsInWorldSector);

    if (!(world->flags & rpWORLDNATIVE))
    {
        if (ws.numVertices)
        {
            RwInt32 vertexSize = sizeof(RwV3d) * ws.numVertices;

            worldSector->vertices = (RwV3d *)BinaryWorldMalloc(memory, vertexSize);
            if (!worldSector->vertices)
            {
                RWERROR((E_RW_NOMEM, vertexSize));
                status = FALSE;
            }

            if (status && !RwStreamReadReal(stream, (RwReal *)worldSector->vertices, vertexSize))
            {
                status = FALSE;
            }

            if (status && (flags & rpWORLDNORMALS))
            {
                RwInt32 normalSize = sizeof(RpVertexNormal) * ws.numVertices;

                worldSector->normals = (RpVertexNormal *)BinaryWorldMalloc(memory, normalSize);
                if (!worldSector->normals)
                {
                    RWERROR((E_RW_NOMEM, normalSize));
                    status = FALSE;
                }

                if (status && (RwStreamRead(stream, worldSector->normals, normalSize) != (RwUInt32)normalSize))
                {
                    status = FALSE;
                }
            }

            if (status && (flags & rpWORLDPRELIT))
            {
                RwInt32 preLitLumSize = sizeof(RwRGBA) * ws.numVertices;

                worldSector->preLitLum = (RwRGBA *)BinaryWorldMalloc(memory, preLitLumSize);
                if (!worldSector->preLitLum)
                {
                    RWERROR((E_RW_NOMEM, preLitLumSize));
                    status = FALSE;
                }

                if (status && !RwStreamRead(stream, worldSector->preLitLum, preLitLumSize))
                {
                    status = FALSE;
                }
            }

            if (status && (world->numTexCoordSets > 0))
            {
                RwInt32 texCoordSize = sizeof(RwTexCoords) * worldSector->numVertices;

                for (i = 0; i < world->numTexCoordSets; i++)
                {
                    worldSector->texCoords[i] = (RwTexCoords *)BinaryWorldMalloc(memory, texCoordSize);
                    if (status)
                    {
                        if (!worldSector->texCoords[i])
                        {
                            RWERROR((E_RW_NOMEM, texCoordSize));
                            status = FALSE;
                            break;
                        }

                        if (!RwStreamReadReal(stream, (RwReal *)worldSector->texCoords[i], texCoordSize))
                        {
                            status = FALSE;
                            break;
                        }
                    }
                }
            }
        }

        if (status && ws.numTriangles)
        {
            RwInt32 triangleSize = sizeof(RpTriangle) * ws.numTriangles;

            worldSector->triangles = (RpTriangle *)BinaryWorldMalloc(memory, triangleSize);
            if (!worldSector->triangles)
            {
                RWERROR((E_RW_NOMEM, triangleSize));
                status = FALSE;
            }

            if (status && !RwStreamReadInt16(stream, (RwInt16 *)worldSector->triangles, triangleSize))
            {
                status = FALSE;
            }

            /* Before 3.6.0.2 the material came first */
            if (status && (version < rwLIBRARYVERSION36002))
            {
                for (i = 0; i < ws.numTriangles; i++)
                {
                    RpTriangle tri = worldSector->triangles[i];

                    worldSector->triangles[i].vertIndex[0] = tri.vertIndex[1];
                    worldSector->triangles[i].vertIndex[1] = tri.vertIndex[2];
                    worldSector->triangles[i].vertIndex[2] = tri.matIndex;
                    worldSector->triangles[i].matIndex = tri.vertIndex[0];
                }
            }
        }
    }

    if (status)
    {
        _rwPluginRegistryInitObject(&sectorTKList, worldSector);
        lastSeenSectRightsPluginId = 0;
        lastSeenSectExtraData = 0;

        if (!_rwPluginRegistryReadDataChunks(&sectorTKList, stream, worldSector))
        {
            status = FALSE;
        }
    }

    if (status)
    {
        if (lastSeenSectRightsPluginId)
        {
            _rwPluginRegistryInvokeRights(&sectorTKList, lastSeenSectRightsPluginId, worldSector, lastSeenSectExtraData);
        }
    }
    else
    {
        if (rwObjectTestPrivateFlags(world, rpWORLDSINGLEMALLOC))
        {
            _rpWorldSectorDeinstanceAll((RpSector *)worldSector);
        }
        else
        {
            _rpWorldSectorDestroyRecurse((RpSector *)worldSector);
        }

        return NULL;
    }

    return worldSector;
}

static RpPlaneSector *PlaneSectorStreamRead(RwStream *stream, RwUInt8 **memory, RpWorld *world, RwUInt32 flags)
{
    RwUInt32 size;
    RwUInt32 version;
    RwBool status = TRUE;
    _rpPlaneSector ps;
    RpPlaneSector *planeSector;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    memset(&ps, 0, sizeof(ps));

    if (RwStreamRead(stream, &ps, size) != size)
    {
        return NULL;
    }

    planeSector = (RpPlaneSector *)BinaryWorldMalloc(memory, sizeof(RpPlaneSector));
    if (!planeSector)
    {
        RWERROR((E_RW_NOMEM, sizeof(RpPlaneSector)));
        return NULL;
    }

    planeSector->type = ps.type;
    planeSector->value = ps.value;

    if (flags & rpWORLDSECTORSOVERLAP)
    {
        planeSector->leftValue = ps.leftValue;
        planeSector->rightValue = ps.rightValue;
    }
    else
    {
        planeSector->leftValue = ps.value;
        planeSector->rightValue = ps.value;
    }

    if (ps.leftIsWorldSector)
    {
        if (!RwStreamFindChunk(stream, rwID_ATOMICSECT, NULL, &version))
        {
            status = FALSE;
        }

        if (status && ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION)))
        {
            RWERROR((E_RW_BADVERSION));
            status = FALSE;
        }

        if (status)
        {
            planeSector->leftSubTree = (RpSector *)WorldSectorStreamRead(stream, memory, world, flags);
            if (!planeSector->leftSubTree)
            {
                status = FALSE;
            }
        }
    }
    else
    {
        if (!RwStreamFindChunk(stream, rwID_PLANESECT, NULL, &version))
        {
            return NULL;
        }

        if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
        {
            RWERROR((E_RW_BADVERSION));
            status = FALSE;
        }

        if (status)
        {
            planeSector->leftSubTree = (RpSector *)PlaneSectorStreamRead(stream, memory, world, flags);
            if (!planeSector->leftSubTree)
            {
                status = FALSE;
            }
        }
    }

    if (status)
    {
        if (ps.rightIsWorldSector)
        {
            if (!RwStreamFindChunk(stream, rwID_ATOMICSECT, NULL, &version))
            {
                status = FALSE;
            }

            if (status && ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION)))
            {
                RWERROR((E_RW_BADVERSION));
                status = FALSE;
            }

            if (status)
            {
                planeSector->rightSubTree = (RpSector *)WorldSectorStreamRead(stream, memory, world, flags);
                if (!planeSector->rightSubTree)
                {
                    status = FALSE;
                }
            }
        }
        else
        {
            if (!RwStreamFindChunk(stream, rwID_PLANESECT, NULL, &version))
            {
                status = FALSE;
            }

            if (status && ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION)))
            {
                RWERROR((E_RW_BADVERSION));
                status = FALSE;
            }

            if (status)
            {
                planeSector->rightSubTree = (RpSector *)PlaneSectorStreamRead(stream, memory, world, flags);
                if (!planeSector->rightSubTree)
                {
                    status = FALSE;
                }
            }
        }
    }

    if (!status)
    {
        if (planeSector->leftSubTree)
        {
            if (rwObjectTestPrivateFlags(world, rpWORLDSINGLEMALLOC))
            {
                _rpWorldSectorDeinstanceAll(planeSector->leftSubTree);
            }
            else
            {
                _rpWorldSectorDestroyRecurse(planeSector->leftSubTree);
            }

            planeSector->leftSubTree = NULL;
        }

        return NULL;
    }

    return planeSector;
}

RpWorld *RpWorldStreamRead(RwStream *stream)
{
    RwUInt32 size;
    RwUInt32 version;
    RwUInt32 chunkVersion;
    _rpWorld w;
    RwInt32 format;
    RwUInt32 memSize;
    RwUInt32 numTexCoordSets;
    RwUInt8 *memory;
    RpWorld *world;
    RwInt32 i;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    memset(&w, 0, sizeof(w));

    if (version < rwLIBRARYVERSION34001)
    {
        rpWorldChunkInfo34000 old;

        memset(&old, 0, sizeof(old));

        if (RwStreamRead(stream, &old, size) != size)
        {
            return NULL;
        }

        w.rootIsWorldSector = old.rootIsWorldSector;
        w.invWorldOrigin = old.invWorldOrigin;
        w.numTriangles = old.numTriangles;
        w.numVertices = old.numVertices;
        w.numPlaneSectors = old.numPlaneSectors;
        w.numWorldSectors = old.numWorldSectors;
        w.colSectorSize = old.colSectorSize;
        w.format = old.format;
    }
    else
    {
        if (RwStreamRead(stream, &w, size) != size)
        {
            return NULL;
        }
    }

    if (w.colSectorSize > 0)
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    memSize = worldTKList.sizeOfStruct;
    memSize += w.numPlaneSectors * sizeof(RpPlaneSector);
    memSize += w.numWorldSectors * sectorTKList.sizeOfStruct;
    format = w.format;

    if (format & rpWORLDTEXCOORDSETSMASK)
    {
        numTexCoordSets = (format & rpWORLDTEXCOORDSETSMASK) >> rpWORLDTEXCOORDSETSSHIFT;
    }
    else
    {
        numTexCoordSets = (format & rpWORLDTEXTURED2) ? 2 : ((format & rpWORLDTEXTURED) ? 1 : 0);
    }

    if (!(format & rpWORLDNATIVE))
    {
        memSize += w.numVertices * sizeof(RwV3d);

        if (format & rpWORLDNORMALS)
        {
            memSize += w.numVertices * sizeof(RpVertexNormal);
        }

        if (format & rpWORLDPRELIT)
        {
            memSize += w.numVertices * sizeof(RwRGBA);
        }

        if (numTexCoordSets > 0)
        {
            memSize += numTexCoordSets * w.numVertices * sizeof(RwTexCoords);
        }

        memSize += w.numTriangles * sizeof(RpTriangle);
    }

    world = (RpWorld *)RwMalloc(memSize, rwMEMHINTDUR_EVENT | rwID_WORLD);
    if (!world)
    {
        RWERROR((E_RW_NOMEM, memSize));
        return NULL;
    }

    memset(world, 0, memSize);
    memory = (RwUInt8 *)world + worldTKList.sizeOfStruct;

    rwObjectInitialize(world, rpWORLD, 0);
    rwObjectSetPrivateFlags(world, rpWORLDSINGLEMALLOC);

    _rpWorldRegisterWorld(world, memSize);

    world->flags = format;
    world->renderOrder = rpWORLDRENDERBACK2FRONT;

    RwV3dScale(&world->worldOrigin, &w.invWorldOrigin, -1.0f);

    world->numTexCoordSets = numTexCoordSets;
    world->rootSector = NULL;
    world->pipeline = NULL;
    rwLinkListInitialize(&world->clumpList);
    rwLinkListInitialize(&world->lightList);
    rwLinkListInitialize(&world->directionalLightList);

    if (!RwStreamFindChunk(stream, rwID_MATLIST, NULL, &chunkVersion))
    {
        RpWorldDestroy(world);
        return NULL;
    }

    if ((chunkVersion < rwLIBRARYBASEVERSION) || (chunkVersion > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        RpWorldDestroy(world);
        return NULL;
    }

    if (!_rpMaterialListStreamRead(stream, &world->matList))
    {
        RpWorldDestroy(world);
        return NULL;
    }

    if (w.rootIsWorldSector)
    {
        if (!RwStreamFindChunk(stream, rwID_ATOMICSECT, NULL, &chunkVersion))
        {
            RpWorldDestroy(world);
            return NULL;
        }

        if ((chunkVersion < rwLIBRARYBASEVERSION) || (chunkVersion > rwLIBRARYCURRENTVERSION))
        {
            RWERROR((E_RW_BADVERSION));
            RpWorldDestroy(world);
            return NULL;
        }

        world->rootSector = (RpSector *)WorldSectorStreamRead(stream, &memory, world, format);

        if (!world->rootSector)
        {
            RpWorldDestroy(world);
            return NULL;
        }
    }
    else
    {
        if (!RwStreamFindChunk(stream, rwID_PLANESECT, NULL, &chunkVersion))
        {
            RpWorldDestroy(world);
            return NULL;
        }

        if ((chunkVersion < rwLIBRARYBASEVERSION) || (chunkVersion > rwLIBRARYCURRENTVERSION))
        {
            RWERROR((E_RW_BADVERSION));
            RpWorldDestroy(world);
            return NULL;
        }

        world->rootSector = (RpSector *)PlaneSectorStreamRead(stream, &memory, world, format);

        if (!world->rootSector)
        {
            RpWorldDestroy(world);
            return NULL;
        }
    }

    world->numClumpsInWorld = 0;
    world->currentClumpLink = rwLinkListGetTerminator(&world->clumpList);

    if (version < rwLIBRARYVERSION34003)
    {
        _rpWorldFindBBox(world, &world->boundingBox);
    }
    else
    {
        world->boundingBox = w.boundingBox;
    }

    _rpWorldSetupSectorBoundingBoxes(world);
    RpWorldSetSectorRenderCallBack(world, NULL);

    for (i = 0; i < world->matList.numMaterials; i++)
    {
        RpMaterial *material = world->matList.materials[i];

        if (material->texture)
        {
            RpMaterialSetTexture(material, material->texture);
        }
    }

    _rwPluginRegistryInitObject(&worldTKList, world);
    lastSeenWorldRightsPluginId = 0;
    lastSeenWorldExtraData = 0;

    if (!_rwPluginRegistryReadDataChunks(&worldTKList, stream, world))
    {
        _rpWorldUnregisterWorld(world);
        RwFree(world);
        return NULL;
    }

    if (lastSeenWorldRightsPluginId)
    {
        _rwPluginRegistryInvokeRights(&worldTKList, lastSeenWorldRightsPluginId, world, lastSeenWorldExtraData);
    }

    if (!RpWorldUnlock(world))
    {
        RpWorldDestroy(world);
        return NULL;
    }

    return world;
}
