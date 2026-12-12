#include <rwcore.h>
#include <rpworld.h>

enum
{
    rwMEMHINTDUR_EVENT = 0x30000,
    rwID_MESHMODULE = 0x502,
    rpWORLDNATIVE = 0x01000000
};

/* RenderWare mesh module offset at 0x0066C3C0. */
extern RwInt32 D_0066C3C0;

/* The mesh globals begin with a 16-bit mesh serial number. */
typedef struct rpMeshGlobals
{
    RwInt16 nextSerialNum;
} rpMeshGlobals;

#define RPMESHGLOBAL(var) (RWPLUGINOFFSET(rpMeshGlobals, RwEngineInstance, D_0066C3C0)->var)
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
