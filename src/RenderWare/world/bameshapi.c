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
RwModuleInfo meshModule;

/* The Sky primitive lookup uses the reverse table at offset 0x27 (0x003943F0). */
typedef struct rpMeshGlobals
{
    RwInt16 nextSerialNum;
    RwFreeList *triStripListEntryFreeList;
    RwUInt8 meshFlagsToPrimType[rpMESHHEADERPRIMMASK];
    RwUInt8 primTypeToMeshFlags[rwPRIMTYPEPOINTLIST + 1];
} rpMeshGlobals;

#define RPMESHGLOBAL(var) (RWPLUGINOFFSET(rpMeshGlobals, RwEngineInstance, meshModule.globalsOffset)->var)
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

/* the mesh module's functions, in the original's order: ee-gcc writes the small ones at the end of the file in the
   order of these first declarations */
void *_rpMeshClose(void *instance, RwInt32 offset, RwInt32 size);
RwInt16 _rpMeshGetNextSerialNumber(void);
RpBuildMesh *_rpBuildMeshCreate(RwUInt32 bufferSize);
RwBool _rpBuildMeshDestroy(RpBuildMesh *mesh);
RwBool _rpMeshDestroy(RpMeshHeader *mesh);
RpBuildMesh *_rpBuildMeshAddTriangle(RpBuildMesh *mesh, RpMaterial *material, RwInt32 vert1, RwInt32 vert2,
                                     RwInt32 vert3, RwUInt16 matIndex, RwUInt16 textureIndex, RwUInt16 rasterIndex,
                                     RwUInt16 pipelineIndex);
RpMeshHeader *_rpMeshHeaderForAllMeshes(RpMeshHeader *meshHeader, RpMeshCallBack fpCallBack, void *pData);
RwInt32 _rpMeshSize(const RpMeshHeader *meshHeader, const void *object);
void _rpMeshHeaderDestroy(RpMeshHeader *meshHeader);
RpMeshHeader *_rpMeshHeaderCreate(RwUInt32 size);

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

/* The build-mesh free list is managed by the mesh module. */
RwFreeList *buildMeshFreeList = NULL;

static inline void MeshFreeListsDestroy(void)
{
    if (buildMeshFreeList)
    {
        RwFreeListDestroy(buildMeshFreeList);
        buildMeshFreeList = NULL;
    }
}

static inline RwBool MeshFreeListsCreate(void)
{
    buildMeshFreeList = RwFreeListCreate(sizeof(RpBuildMesh), rpBUILDMESHFREELISTBLOCKSIZE, sizeof(RwUInt32),
                                 rwMEMHINTDUR_GLOBAL | rwID_MESHMODULE);
    return buildMeshFreeList != NULL;
}

void *_rpMeshOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    meshModule.globalsOffset = offset;

    if (meshModule.numInstances == 0)
    {
        if (!MeshFreeListsCreate())
        {
            MeshFreeListsDestroy();
            return NULL;
        }
    }

    RPMESHGLOBAL(nextSerialNum) = 1;
    meshModule.numInstances++;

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

/* how many indices a mesh streams at a time, as 32-bit values: name Android's (bamesh.c) */
#define rpINDEXBUFFERLENGTH 256

typedef RwUInt32 RpIndexBuffer[rpINDEXBUFFERLENGTH];

/* babinary.c's RwStreamWriteInt32 (0x332F40) */
extern RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *ints, RwUInt32 numBytes);

RwStream *_rpMeshWrite(const RpMeshHeader *meshHeader, const void *object, RwStream *stream,
                       const RpMaterialList *matList)
{
    binMeshHeader bmh;
    RwUInt32 numMeshes;
    const RpMesh *mesh;

    bmh.flags = meshHeader->flags;
    bmh.numMeshes = meshHeader->numMeshes;
    bmh.totalIndicesInMesh = meshHeader->totalIndicesInMesh;
    if (!RwStreamWriteInt32(stream, (RwInt32 *)&bmh, sizeof(bmh)))
        return NULL;

    numMeshes = meshHeader->numMeshes;
    mesh = (const RpMesh *)(meshHeader + 1);
    while (numMeshes--)
    {
        binMesh bm;

        bm.numIndices = mesh->numIndices;
        bm.matIndex = _rpMaterialListFindMaterialIndex(matList, mesh->material);
        if (bm.matIndex < 0)
            bm.matIndex = 0;
        if (!RwStreamWriteInt32(stream, (RwInt32 *)&bm, sizeof(bm)))
            return NULL;

        if ((RwObjectGetType(object) == rpGEOMETRY &&
             !(RpGeometryGetFlags((const RpGeometry *)object) & rpGEOMETRYNATIVE)) ||
            (RwObjectGetType(object) == rpWORLD && !(RpWorldGetFlags((const RpWorld *)object) & rpWORLDNATIVE)))
        {
            RwUInt32 numIndices = mesh->numIndices;
            RwImVertexIndex *meshIndices = mesh->indices;

            while (numIndices > 0)
            {
                RpIndexBuffer IndexBuffer;
                RwUInt32 writeIndices = numIndices < rpINDEXBUFFERLENGTH ? numIndices : rpINDEXBUFFERLENGTH;
                RwUInt32 i;

                for (i = 0; i < writeIndices; i++)
                    IndexBuffer[i] = *meshIndices++;

                if (!RwStreamWriteInt32(stream, (RwInt32 *)IndexBuffer, writeIndices * sizeof(RwUInt32)))
                    return NULL;

                numIndices -= writeIndices;
            }
        }

        mesh++;
    }

    return stream;
}

RpMeshHeader *_rpMeshRead(RwStream *stream, const void *object, const RpMaterialList *matList)
{
    binMeshHeader bmh;
    RpMeshHeader *meshHeader;
    RwUInt32 size;

    if (!RwStreamReadInt32(stream, (RwInt32 *)&bmh, sizeof(bmh)))
        return NULL;

    size = sizeof(RpMeshHeader) + (sizeof(RpMesh) + sizeof(RwUInt32)) * bmh.numMeshes;
    if ((RwObjectGetType(object) == rpGEOMETRY &&
         !(RpGeometryGetFlags((const RpGeometry *)object) & rpGEOMETRYNATIVE)) ||
        (RwObjectGetType(object) == rpWORLD && !(RpWorldGetFlags((const RpWorld *)object) & rpWORLDNATIVE)))
        size += sizeof(RwImVertexIndex) * bmh.totalIndicesInMesh;

    meshHeader = _rpMeshHeaderCreate(size);
    if (meshHeader)
    {
        RpMesh *mesh;
        RwImVertexIndex *meshIndices;
        RwInt32 numMeshes;

        mesh = (RpMesh *)(meshHeader + 1);
        meshIndices = (RwImVertexIndex *)(mesh + bmh.numMeshes);

        meshHeader->flags = bmh.flags;
        meshHeader->numMeshes = (RwUInt16)bmh.numMeshes;
        meshHeader->serialNum = RPMESHGLOBAL(nextSerialNum);
        meshHeader->totalIndicesInMesh = bmh.totalIndicesInMesh;
        meshHeader->firstMeshOffset = 0;
        RPMESHGLOBAL(nextSerialNum)++;

        numMeshes = meshHeader->numMeshes;
        while (numMeshes--)
        {
            binMesh bm;

            if (!RwStreamReadInt32(stream, (RwInt32 *)&bm, sizeof(bm)))
                return NULL;

            mesh->numIndices = bm.numIndices;
            mesh->material = _rpMaterialListGetMaterial(matList, bm.matIndex);
            mesh->indices = meshIndices;

            if ((RwObjectGetType(object) == rpGEOMETRY &&
                 !(RpGeometryGetFlags((const RpGeometry *)object) & rpGEOMETRYNATIVE)) ||
                (RwObjectGetType(object) == rpWORLD && !(RpWorldGetFlags((const RpWorld *)object) & rpWORLDNATIVE)))
            {
                RwUInt32 remainingIndices = mesh->numIndices;

                while (remainingIndices > 0)
                {
                    RpIndexBuffer IndexBuffer;
                    RwInt32 *source = (RwInt32 *)IndexBuffer;
                    RwInt32 readIndices =
                        remainingIndices < rpINDEXBUFFERLENGTH ? remainingIndices : rpINDEXBUFFERLENGTH;

                    if (!RwStreamReadInt32(stream, IndexBuffer, readIndices * sizeof(RwInt32)))
                        return NULL;

                    remainingIndices -= readIndices;

                    while (readIndices--)
                        *meshIndices++ = (RwImVertexIndex)*source++;
                }
            }

            mesh++;
        }
    }

    return meshHeader;
}

void *_rpMeshClose(void *instance, RwInt32 offset, RwInt32 size)
{
    meshModule.numInstances--;
    if (meshModule.numInstances == 0)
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

    RWSRCGLOBAL(memoryFree)(buildMeshFreeList, mesh);

    return TRUE;
}

RwBool _rpMeshDestroy(RpMeshHeader *mesh)
{
    if (mesh->flags != 0 || mesh->numMeshes != 0 || mesh->serialNum != 0 || mesh->totalIndicesInMesh != 0 ||
        mesh->firstMeshOffset != 0)
        RwFree(mesh);

    return TRUE;
}

extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);

#define MeshOutOfMemory(size) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_WORLDPLUGIN; \
        error.errorCode = _rwerror(E_RW_NOMEM, size); \
        RwErrorSet(&error); \
    } while (0)

RpBuildMesh *_rpBuildMeshCreate(RwUInt32 bufferSize)
{
    RpBuildMesh *mesh;

    mesh = (RpBuildMesh *)RWSRCGLOBAL(memoryAlloc)(buildMeshFreeList, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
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
                RWSRCGLOBAL(memoryFree)(buildMeshFreeList, mesh);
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


RpMeshHeader *_rpMeshHeaderForAllMeshes(RpMeshHeader *meshHeader, RpMeshCallBack fpCallBack, void *pData)
{
    RwInt32 numMeshes;
    RpMesh *mesh;

    mesh = (RpMesh *)((RwUInt8 *)(meshHeader + 1) + meshHeader->firstMeshOffset);
    numMeshes = meshHeader->numMeshes;
    while (numMeshes--)
    {
        if (!fpCallBack(mesh, meshHeader, pData))
            return meshHeader;
        mesh++;
    }

    return meshHeader;
}

/* two words at the end of the file's .sdata that nothing refers to: unreferenced small static consts, which ee-gcc
 * keeps (names invented) */
static const RwInt32 meshUnused0 = 0;
static const RwInt32 meshUnused1 = 0;
