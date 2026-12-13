#include <rwcore.h>
#include <rpworld.h>

enum
{
    rwMEMHINTDUR_EVENT = 0x30000,
    rwID_MESHMODULE = 0x502,
    rwID_WORLDPLUGIN = 2,
    rwMEMHINTFLAG_RESIZABLE = 0x1000000,
    E_RW_NOMEM = 0x80000013,
    rpWORLDNATIVE = 0x01000000,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rpBUILDMESHFREELISTBLOCKSIZE = 50,
    rpMESHHEADERTRISTRIP = 0x1,
    rpMESHHEADERTRIFAN = 0x2,
    rpMESHHEADERLINELIST = 0x4,
    rpMESHHEADERPOLYLINE = 0x8,
    rpMESHHEADERPOINTLIST = 0x10,
    rpMESHHEADERPRIMMASK = 0x1F
};

/* RenderWare mesh module state at 0x0066C3C0. */
extern RwModuleInfo D_0066C3C0;

/* The Sky primitive lookup uses the reverse table at offset 0x27 (0x003943F0). */
typedef struct rpMeshGlobals
{
    RwInt16 nextSerialNum;
    RwFreeList *triStripListEntryFreeList;
    RwUInt8 meshFlagsToPrimType[rpMESHHEADERPRIMMASK];
    RwUInt8 primTypeToMeshFlags[rwPRIMTYPEPOINTLIST + 1];
} rpMeshGlobals;

#define RPMESHGLOBAL(var) (RWPLUGINOFFSET(rpMeshGlobals, RwEngineInstance, D_0066C3C0.globalsOffset)->var)
#define RpWorldGetFlags(world) ((world)->flags)

typedef struct binMeshHeader binMeshHeader;

struct binMeshHeader
{
    RwUInt32 flags;
    RwUInt32 numMeshes;
    RwUInt32 totalIndicesInMesh;
};

typedef struct binMesh binMesh;

struct binMesh
{
    RwUInt32 numIndices;
    RwInt32 matIndex;
};

void _rpMeshHeaderDestroy(RpMeshHeader *meshHeader)
{
    RwFree(meshHeader);
}

RpMeshHeader *_rpMeshHeaderCreate(RwUInt32 size)
{
    return (RpMeshHeader *)RwMalloc(size, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
}

RwInt32 _rpMeshSize(const RpMeshHeader *meshHeader, const void *object)
{
    if ((RwObjectGetType(object) == rpGEOMETRY &&
         (RpGeometryGetFlags((const RpGeometry *)object) & rpGEOMETRYNATIVE)) ||
        (RwObjectGetType(object) == rpWORLD && (RpWorldGetFlags((const RpWorld *)object) & rpWORLDNATIVE)))
        return sizeof(binMeshHeader) + sizeof(binMesh) * meshHeader->numMeshes;

    return sizeof(binMeshHeader) + sizeof(binMesh) * meshHeader->numMeshes +
           sizeof(RwUInt32) * meshHeader->totalIndicesInMesh;
}

RwInt16 _rpMeshGetNextSerialNumber(void)
{
    RwInt16 serialNum;

    serialNum = RPMESHGLOBAL(nextSerialNum);
    RPMESHGLOBAL(nextSerialNum)++;

    return serialNum;
}

typedef struct RpBuildMeshTriangle
{
    RwUInt16 vertIndex[3];
    RpMaterial *material;
    RwUInt16 matIndex;
    RwUInt16 textureIndex;
    RwUInt16 rasterIndex;
    RwUInt16 pipelineIndex;
} RpBuildMeshTriangle;

typedef struct RpBuildMesh
{
    RwUInt32 triangleBufferSize;
    RwUInt32 numTriangles;
    RpBuildMeshTriangle *meshTriangles;
} RpBuildMesh;

/* The build-mesh free list is managed by the mesh module. */
extern RwFreeList *D_00667B88;

static inline void MeshFreeListsDestroy(void)
{
    if (D_00667B88)
    {
        RwFreeListDestroy(D_00667B88);
        D_00667B88 = NULL;
    }
}

static inline RwBool MeshFreeListsCreate(void)
{
    D_00667B88 = RwFreeListCreate(sizeof(RpBuildMesh), rpBUILDMESHFREELISTBLOCKSIZE, sizeof(RwUInt32),
                                 rwMEMHINTDUR_GLOBAL | rwID_MESHMODULE);
    return D_00667B88 != NULL;
}

void *_rpMeshOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    D_0066C3C0.globalsOffset = offset;

    if (D_0066C3C0.numInstances == 0)
    {
        if (!MeshFreeListsCreate())
        {
            MeshFreeListsDestroy();
            return NULL;
        }
    }

    RPMESHGLOBAL(nextSerialNum) = 1;
    D_0066C3C0.numInstances++;

    RPMESHGLOBAL(meshFlagsToPrimType)[0] = rwPRIMTYPETRILIST;
    RPMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERTRISTRIP] = rwPRIMTYPETRISTRIP;
    RPMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERTRIFAN] = rwPRIMTYPETRIFAN;
    RPMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERLINELIST] = rwPRIMTYPELINELIST;
    RPMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERPOLYLINE] = rwPRIMTYPEPOLYLINE;
    RPMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERPOINTLIST] = rwPRIMTYPEPOINTLIST;

    RPMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPELINELIST] = rpMESHHEADERLINELIST;
    RPMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPEPOLYLINE] = rpMESHHEADERPOLYLINE;
    RPMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPETRILIST] = 0;
    RPMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPETRISTRIP] = rpMESHHEADERTRISTRIP;
    RPMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPETRIFAN] = rpMESHHEADERTRIFAN;
    RPMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPEPOINTLIST] = rpMESHHEADERPOINTLIST;

    return instance;
}

void *_rpMeshClose(void *instance, RwInt32 offset, RwInt32 size)
{
    D_0066C3C0.numInstances--;
    if (D_0066C3C0.numInstances == 0)
    {
        MeshFreeListsDestroy();
    }

    return instance;
}

RwBool _rpBuildMeshDestroy(RpBuildMesh *mesh)
{
    if (mesh->meshTriangles)
    {
        RwFree(mesh->meshTriangles);
        mesh->meshTriangles = NULL;
    }

    RWSRCGLOBAL(memoryFree)(D_00667B88, mesh);

    return TRUE;
}

RwBool _rpMeshDestroy(RpMeshHeader *mesh)
{
    if (mesh->flags != 0 || mesh->numMeshes != 0 || mesh->serialNum != 0 || mesh->totalIndicesInMesh != 0 ||
        mesh->firstMeshOffset != 0)
        RwFree(mesh);

    return TRUE;
}

extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);

#define MeshOutOfMemory(size) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_WORLDPLUGIN; \
        error.errorCode = func_003331D8(E_RW_NOMEM, size); \
        func_003332A0(&error); \
    } while (0)

RpBuildMesh *_rpBuildMeshCreate(RwUInt32 bufferSize)
{
    RpBuildMesh *mesh;

    mesh = (RpBuildMesh *)RWSRCGLOBAL(memoryAlloc)(D_00667B88, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    if (mesh)
    {
        mesh->numTriangles = 0;

        if (bufferSize)
        {
            RwUInt32 size = sizeof(RpBuildMeshTriangle) * bufferSize;

            mesh->meshTriangles = (RpBuildMeshTriangle *)RwMalloc(
                size, rwMEMHINTDUR_EVENT | rwMEMHINTFLAG_RESIZABLE | rwID_MESHMODULE);
            if (!mesh->meshTriangles)
            {
                RWSRCGLOBAL(memoryFree)(D_00667B88, mesh);
                MeshOutOfMemory(size);
                return NULL;
            }

            mesh->triangleBufferSize = bufferSize;
        }
        else
        {
            mesh->meshTriangles = NULL;
            mesh->triangleBufferSize = 0;
        }

        return mesh;
    }

    MeshOutOfMemory(sizeof(RpBuildMesh));
    return NULL;
}

RpBuildMesh *_rpBuildMeshAddTriangle(RpBuildMesh *mesh, RpMaterial *material, RwInt32 vert1, RwInt32 vert2,
                                     RwInt32 vert3, RwUInt16 matIndex, RwUInt16 textureIndex, RwUInt16 rasterIndex,
                                     RwUInt16 pipelineIndex)
{
    if (mesh->numTriangles >= mesh->triangleBufferSize)
    {
        RpBuildMeshTriangle *newMeshTriangles;
        RwUInt32 size = sizeof(RpBuildMeshTriangle) * (mesh->numTriangles + 1);

        if (mesh->numTriangles)
            newMeshTriangles = (RpBuildMeshTriangle *)RwRealloc(mesh->meshTriangles, size,
                rwMEMHINTDUR_EVENT | rwMEMHINTFLAG_RESIZABLE | rwID_MESHMODULE);
        else
            newMeshTriangles = (RpBuildMeshTriangle *)RwMalloc(size,
                rwMEMHINTDUR_EVENT | rwMEMHINTFLAG_RESIZABLE | rwID_MESHMODULE);

        if (!newMeshTriangles)
        {
            MeshOutOfMemory(size);
            return NULL;
        }

        mesh->meshTriangles = newMeshTriangles;
        mesh->triangleBufferSize = mesh->numTriangles + 1;
    }

    mesh->meshTriangles[mesh->numTriangles].material = material;
    mesh->meshTriangles[mesh->numTriangles].vertIndex[0] = (RwUInt16)vert1;
    mesh->meshTriangles[mesh->numTriangles].vertIndex[1] = (RwUInt16)vert2;
    mesh->meshTriangles[mesh->numTriangles].vertIndex[2] = (RwUInt16)vert3;
    mesh->meshTriangles[mesh->numTriangles].matIndex = matIndex;
    mesh->meshTriangles[mesh->numTriangles].textureIndex = textureIndex;
    mesh->meshTriangles[mesh->numTriangles].rasterIndex = rasterIndex;
    mesh->meshTriangles[mesh->numTriangles].pipelineIndex = pipelineIndex;
    mesh->numTriangles++;

    return mesh;
}
