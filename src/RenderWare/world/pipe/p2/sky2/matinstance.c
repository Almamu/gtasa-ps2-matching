#include <rpworld.h>
#include <eetypes.h>
#include <eekernel.h>

/* world/pipe/p2/sky2/matinstance.c by its RCS id (0x0054F870), the code from 0x0038DEB8 to 0x0038FD68: the PS2All
 * material pipelines' bridge functions, the function versions of the RpMeshPS2All*Macro statements (ps2allmaterial.c's
 * func_00394530 and the game's bridges, DefaultPipelinePS2.cpp, use the macros: each a MACRO_START/MACRO_STOP block,
 * which is why every body is one), the instance code (0x0038E710-0x0038FCD4, not written yet) and the mesh tests. The
 * function names are RenderWare's macros' without the Macro; the game's names for them aren't known. */

/* RenderWare's PS2All pipeline data (nodePS2All.h), as ps2allmaterial.c has it */
typedef struct RxPS2AllPipeData
{
    void *objPvtData;
    void *matPvtData;
    void *sourceObject;
    RpMeshHeader *meshHeader;
    RwMeshCache *meshCache;
    RwUInt32 objInstance;
    RwUInt32 objIdentifier;
    RwReal spExtra;
    RwInt32 numMorphTargets;
    RwUInt32 fastMorphing;
    RwUInt8 transType;
    RwUInt8 primType;
    RwUInt8 matModulate;
    RwUInt8 vu1CodeIndex;
    const RpMesh *mesh;
    RwResEntry **cacheEntryRef;
    RwUInt32 meshInstance;
    RwUInt32 meshIdentifier;
    const RwSurfaceProperties *surfProps;
    RwTexture *texture;
    RwRGBA matCol;
} RxPS2AllPipeData;

/* The start of PS2AllMat.csl's private data (ps2allmaterial.c's SkyMaterialNodeData) */
typedef struct SkyMaterialNodeData
{
    void *preInstance;
    void *allocate;
    void *instance;
    void *bridge;
    void *postMesh;
    RwUInt32 vuDataSize;
    const void **vifPrograms;
    RwUInt32 numVifPrograms;
} SkyMaterialNodeData;

/* The instance data's header after its resource entry (ps2allpipe.h's rwPS2AllResEntryHeader, the members used here) */
typedef struct SkyResEntryHeader
{
    RwInt32 refCnt;
    RwInt32 clrCnt;
    RwUInt128 *data;
    RwUInt32 numVerts;
    RwUInt32 objIdentifier;
    RwUInt32 meshIdentifier;
} SkyResEntryHeader;

#define rxINSTANCEINPUTDATACHANGE 0x08 /* rwPS2AllInstanceFlags: the mesh changed */
#define rpMESHHEADERTRIFAN 0x0002     /* RpMeshHeaderFlags, as ps2allmaterial.c has it */

#include "ps2allbridge.h"

void func_0038E5F0(RwTextureFilterMode filtering);
void func_0038E648(const RwRGBA *colour, RwReal scale);
void func_0038E6C0(const RwSurfaceProperties *surfProps, RwReal extra);

/* The texture filter mode's TEX1_1 bits, the bridges' function */
void func_0038E5F0(RwTextureFilterMode filtering)
{
    SkyTex1FilterSetup(filtering);
}

/* RpMeshPS2AllSyncTextureUpload. Name from the macro the game's bridges use. */
void func_0038DEB8(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllSyncTextureUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllGIFTagUpload */
void func_0038E018(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllGIFTagUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllClipInfoUpload */
void func_0038E0E8(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllClipInfoUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllTextureStateUpload */
void func_0038E1F8(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllTextureStateUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllAsyncTextureUpload */
void func_0038E300(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllAsyncTextureUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllStartVIFUploads */
void func_0038E328(RwUInt32 numInitialQW, RwUInt32 numExtraQW)
{
    RpMeshPS2AllStartVIFUploadsMacro(numInitialQW, numExtraQW);
}

/* RpMeshPS2AllMatColUpload */
void func_0038E388(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllMatColUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllSurfPropsUpload */
void func_0038E448(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllSurfPropsUploadMacro(ps2AllPipeData);
}

/* The material colour upload (RenderWare's own function for the bridges, the game's call it) */
void func_0038E648(const RwRGBA *colour, RwReal scale)
{
    SkyUploadMatColour(colour, scale);
}

/* The surface properties upload */
void func_0038E6C0(const RwSurfaceProperties *surfProps, RwReal extra)
{
    SkyUploadSurfaceProperties(surfProps, extra);
}

/* RpMeshPS2AllVU1CodeIndexSetup */
void func_0038E4C8(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllVU1CodeIndexSetupMacro(ps2AllPipeData);
}

/* RpMeshPS2AllVU1CodeUpload */
void func_0038E4F0(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllVU1CodeUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllEndVIFUploads */
void func_0038E540(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllEndVIFUploadsMacro(ps2AllPipeData);
}

/* A mesh's vertex count as instanced: a fan's indices expanded to a list's, three for each triangle after the first
 * two. A statement of its own: the game works the instance header out first (0x0038FCDC-0x0038FCE4, and in
 * ps2allatomic.c's func_00393E18) */
#define SkyMeshGetNumVertsMacro(_numVerts, _p2apd)                                                                      \
    MACRO_START                                                                                                         \
    {                                                                                                                   \
        (_numVerts) = (_p2apd)->mesh->numIndices;                                                                       \
        if ((_p2apd)->meshHeader->flags & rpMESHHEADERTRIFAN)                                                           \
            (_numVerts) = ((_numVerts) - 2) * 3;                                                                        \
    }                                                                                                                   \
    MACRO_STOP

/* RpMeshPS2AllTestNumVerts: a mesh whose vertex count isn't its instance data's is reinstanced */
void func_0038FCD8(RxPS2AllPipeData *ps2AllPipeData)
{
    MACRO_START
    {
        SkyResEntryHeader *header = (SkyResEntryHeader *)(*ps2AllPipeData->cacheEntryRef + 1);
        RwUInt32 numVerts;

        SkyMeshGetNumVertsMacro(numVerts, ps2AllPipeData);
        if (numVerts != header->numVerts)
            ps2AllPipeData->meshInstance |= rxINSTANCEINPUTDATACHANGE;
    }
    MACRO_STOP;
}

/* RpMeshPS2AllTestMeshID: so is one whose mesh header flags changed since it was instanced */
void func_0038FD30(RxPS2AllPipeData *ps2AllPipeData)
{
    MACRO_START
    {
        SkyResEntryHeader *header = (SkyResEntryHeader *)(*ps2AllPipeData->cacheEntryRef + 1);

        ps2AllPipeData->meshIdentifier = ps2AllPipeData->meshHeader->flags;
        if (ps2AllPipeData->meshIdentifier != header->meshIdentifier)
            ps2AllPipeData->meshInstance |= rxINSTANCEINPUTDATACHANGE;
    }
    MACRO_STOP;
}
