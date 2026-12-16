#include <rpworld.h>
#include <eetypes.h>
#include <eekernel.h>

/* world/pipe/p2/sky2/matinstance.c by its RCS id (0x0054F870), the code from 0x0038DEB8 to 0x0038FD68: the PS2All
 * material pipelines' bridge functions, the function versions of the RpMeshPS2All*Macro statements (ps2allmaterial.c's
 * func_00394530 and the game's bridges, DefaultPipelinePS2.cpp, use the macros: each a MACRO_START/MACRO_STOP block,
 * which is why every body is one), the instance layout code (0x0038E710-0x0038FCD4; the DMA chain at 0x0038F518 isn't
 * written yet) and the mesh tests. The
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

/* A cluster's place in the instance data (ps2allpipe.h's rwPS2AllFieldRec), ps2allatomic.c's SkyFieldRec */
typedef struct SkyFieldRec
{
    RwInt32 numVerts;
    RwInt32 morphNumVerts;
    RwInt32 dataoffset;
    RwInt32 morphDataoffset;
    RwInt16 skip;
    RwInt16 morphSkip;
    RwInt16 reverse;
    RwUInt8 vuoffset;
    RwUInt8 pad;
} SkyFieldRec;

/* How the node uploads each cluster (ps2allmaterial.c's) */
typedef struct SkyClusterInstanceInfo
{
    RwUInt32 attrib;
    RwUInt32 stride;
} SkyClusterInstanceInfo;

/* The instance layout of one kind of mesh, strips or lists (ps2allpipe.h's rwPS2AllResEntryFormat) */
typedef struct SkyResEntryFormat
{
    RwUInt8 batchRound;
    RwUInt8 stripReverse;
    RwUInt8 pad[2];
    RwUInt32 maxInputSize;
    RwInt32 batchSize;
    RwInt32 batchesPerTag;
    RwInt32 morphBatchSize;
    RwInt32 morphBatchesPerTag;
    SkyFieldRec fieldRec[12];
} SkyResEntryFormat;

/* PS2AllMat.csl's private data (ps2allmaterial.c's SkyMaterialNodeData, ps2allpipe.h's rxNodePS2AllMatPvtData) */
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
    SkyClusterInstanceInfo clinfo[12];
    RwUInt32 cliIndex[12];
    RwUInt32 pipeType;
    RwUInt8 totallyOpaque;
    RwUInt8 numBreakOuts;
    RwUInt8 sizeOnVU;
    RwUInt8 pad;
    SkyResEntryFormat strip;
    SkyResEntryFormat list;
    RwUInt32 magicValue;
} SkyMaterialNodeData;

/* The instance data's header after its resource entry (ps2allpipe.h's rwPS2AllResEntryHeader, ps2allatomic.c's
 * SkyResEntryHeaderFull) */
typedef struct SkyClusterQuickInfo
{
    RwUInt128 *data;
    RwUInt32 stride;
} SkyClusterQuickInfo;

typedef struct SkyResEntryHeader
{
    RwInt32 refCnt;
    RwInt32 clrCnt;
    RwUInt128 *data;
    RwUInt32 numVerts;
    RwUInt32 objIdentifier;
    RwUInt32 meshIdentifier;
    RwInt32 batchSize;
    RwInt32 numBatches;
    RwInt32 batchesPerTag;
    RwInt32 morphStart;
    RwInt32 morphFinish;
    RwInt32 morphNum;
    SkyClusterQuickInfo clquickinfo[12];
    SkyFieldRec fieldRec[12];
} SkyResEntryHeader;

#define rxINSTANCEINPUTDATACHANGE 0x08 /* rwPS2AllInstanceFlags: the mesh changed */
#define rpMESHHEADERTRIFAN 0x0002     /* RpMeshHeaderFlags, as ps2allmaterial.c has it */

#define rpMESHHEADERTRISTRIP 0x0001
#define rpMESHHEADERPOLYLINE 0x0008

/* RenderWare's cluster types and PS2 cluster attributes (ps2allmaterial.c's) */
#define CL_XYZ 0
#define CL_XYZUV 1
#define CL_UV 2
#define CL_UV2 3
#define CL_RGBA 4
#define CL_NORMAL 5
#define CL_MAXCL 10
#define CL_ATTRIB_REQUIRED 0x00000001
#define CL_ATTRIB_PLACEHOLDER 0x00000010
#define CL_ATTRIB_OPAQUE 0x00002000
#define CL_V3_32 0x68000000
#define CL_V4_8 0x6E000000
#define rpMESHHEADERLINELIST 0x0004
#define rpMESHHEADERPRIMMASK 0x00FF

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

/* The VU layout of the node's clusters (name invented), from the clusters and buffer sizes the node was set up with
 * (PS2AllMatProcessInitData's last step): how many vertices a batch holds and how many batches a DMA tag takes for
 * strips and lists, and where each cluster goes in a batch on VU1 and in the instance data.
 * TODO(#1121): draft, the same flow (501 instructions to the original's 498). The game unrolls the cluster count's loop
 * five times (0x0038E7B8-0x0038E8B4): the unit is built with -funroll-loops. Left: that loop ends on a pointer compare
 * (0x0038E8B8) where gcc counts here, the constant 1 the game keeps in $t9 for the first setup's stores (0x0038E72C),
 * register allocation (the second pass and the strip format in $s1 and $s0, the cluster count in $t7) and the order of
 * the opaque batch sizes' divisions (0x0038E914). */
RwBool func_0038E710(SkyMaterialNodeData *matPvtData)
{
    SkyResEntryFormat *format;
    RwUInt8 numClusters;
    RwBool totallyOpaque;
    RwUInt32 pass;
    RwUInt32 i;

    if ((matPvtData->pipeType & rpMESHHEADERTRISTRIP) || !(matPvtData->pipeType & rpMESHHEADERPRIMMASK))
    {
        matPvtData->list.batchRound = 12;
        matPvtData->strip.batchRound = 4;
        matPvtData->strip.stripReverse = 2;
        matPvtData->list.stripReverse = 0;
    }
    else if (matPvtData->pipeType & (rpMESHHEADERLINELIST | rpMESHHEADERPOLYLINE))
    {
        matPvtData->strip.stripReverse = 1;
        matPvtData->strip.batchRound = 4;
        matPvtData->list.batchRound = 4;
        matPvtData->list.stripReverse = 0;
    }
    else
    {
        matPvtData->list.stripReverse = 0;
        matPvtData->strip.batchRound = 4;
        matPvtData->list.batchRound = 4;
        matPvtData->strip.stripReverse = 0;
    }

    /* fast morphing's second positions and normals */
    matPvtData->clinfo[CL_MAXCL].attrib = CL_V3_32 | CL_ATTRIB_OPAQUE | CL_ATTRIB_REQUIRED;
    matPvtData->clinfo[CL_MAXCL + 1].attrib = CL_V4_8 | CL_ATTRIB_OPAQUE | CL_ATTRIB_REQUIRED;

    totallyOpaque = TRUE;
    numClusters = 0;
    for (i = 0; i < CL_MAXCL; i++)
    {
        if (!(matPvtData->clinfo[i].attrib & CL_ATTRIB_REQUIRED))
        {
            if (matPvtData->clinfo[i].attrib & CL_ATTRIB_PLACEHOLDER)
                numClusters++;
        }
        else
        {
            if (!(matPvtData->clinfo[i].attrib & CL_ATTRIB_OPAQUE))
                totallyOpaque = FALSE;
            numClusters++;
        }
    }
    matPvtData->totallyOpaque = totallyOpaque;

    if (numClusters != matPvtData->sizeOnVU)
        return FALSE;

    format = &matPvtData->list;
    for (pass = 1; pass < 3; pass++)
    {
        RwInt32 skip;
        RwInt32 dataoffset;
        RwInt32 size;
        RwUInt8 vuoffset;

        if (totallyOpaque)
        {
            RwInt32 batchSize;

            format->batchSize = format->maxInputSize / numClusters / format->batchRound * format->batchRound;
            if (format->batchSize < format->batchRound)
                return FALSE;
            batchSize = format->batchSize;
            format->batchesPerTag = 0xFFFF / ((batchSize * 4 >> 1) + 5 + ((batchSize + 3) >> 2) +
                                              ((batchSize * 3 + 15) >> 4));

            format->morphBatchSize =
                format->maxInputSize / (numClusters + 2) / format->batchRound * format->batchRound;
            batchSize = format->morphBatchSize;
            format->morphBatchesPerTag =
                0xFFFF / ((batchSize * 4 >> 1) + 7 + ((batchSize + 3) >> 2) + ((batchSize * 3 + 15) >> 4) +
                          ((batchSize * 3 + 3) >> 2) + ((batchSize * 3 + 15) >> 4));
        }
        else
        {
            format->batchSize = format->maxInputSize / numClusters - format->stripReverse;
            format->batchSize = format->stripReverse + format->batchRound * (format->batchSize / format->batchRound);
            if (format->batchSize < format->batchRound + format->stripReverse)
                return FALSE;
            format->batchesPerTag = 1;

            format->morphBatchSize = format->maxInputSize / (numClusters + 2) - format->stripReverse;
            format->morphBatchesPerTag = 1;
            format->morphBatchSize =
                format->stripReverse + format->batchRound * (format->morphBatchSize / format->batchRound);
        }

        /* a batch's size on VU1 */
        skip = totallyOpaque ? 1 : 2;
        for (i = 0; i < CL_MAXCL; i++)
        {
            if (matPvtData->clinfo[i].attrib & CL_ATTRIB_REQUIRED)
            {
                if (matPvtData->clinfo[i].attrib & CL_ATTRIB_OPAQUE)
                {
                    switch (i)
                    {
                    case CL_XYZ:
                        skip += (format->batchSize * 3 + 3) >> 2;
                        break;
                    case CL_XYZUV:
                        skip += format->batchSize;
                        break;
                    case CL_UV:
                        skip += (format->batchSize * 2 + 3) >> 2;
                        break;
                    case CL_UV2:
                        skip += format->batchSize;
                        break;
                    case CL_RGBA:
                        skip += (format->batchSize + 3) >> 2;
                        break;
                    case CL_NORMAL:
                        skip += (format->batchSize * 3 + 15) >> 4;
                        break;
                    }
                    skip += 1;
                }
                else
                {
                    skip += 2;
                }
            }
        }

        size = 0;
        dataoffset = matPvtData->numBreakOuts * 2 + 1;
        vuoffset = 0;
        for (i = 0; i < CL_MAXCL; i++)
        {
            if (matPvtData->clinfo[i].attrib & CL_ATTRIB_REQUIRED)
            {
                format->fieldRec[i].vuoffset = vuoffset;
                if (matPvtData->clinfo[i].attrib & CL_ATTRIB_OPAQUE)
                {
                    format->fieldRec[i].numVerts = format->batchSize;
                    dataoffset += 1 + size;
                    format->fieldRec[i].dataoffset = dataoffset;
                    format->fieldRec[i].reverse = 0;
                    vuoffset++;
                    format->fieldRec[i].skip = skip;
                    switch (i)
                    {
                    case CL_XYZ:
                        size = (format->batchSize * 3 + 3) >> 2;
                        break;
                    case CL_XYZUV:
                        size = format->batchSize;
                        break;
                    case CL_UV:
                        size = (format->batchSize * 2 + 3) >> 2;
                        break;
                    case CL_UV2:
                        size = format->batchSize;
                        break;
                    case CL_RGBA:
                        size = (format->batchSize + 3) >> 2;
                        break;
                    case CL_NORMAL:
                        size = (format->batchSize * 3 + 15) >> 4;
                        break;
                    }
                }
                else
                {
                    format->fieldRec[i].numVerts = 0;
                    format->fieldRec[i].dataoffset = 0;
                    vuoffset++;
                    format->fieldRec[i].reverse = 0;
                    format->fieldRec[i].skip = 0;
                }
            }
            else if (matPvtData->clinfo[i].attrib & CL_ATTRIB_PLACEHOLDER)
            {
                format->fieldRec[i].vuoffset = vuoffset;
                vuoffset++;
                format->fieldRec[i].numVerts = 0;
                format->fieldRec[i].dataoffset = 0;
                format->fieldRec[i].reverse = 0;
                format->fieldRec[i].skip = 0;
            }
        }

        /* the same with fast morphing's clusters */
        skip = totallyOpaque ? 1 : 2;
        for (i = 0; i < CL_MAXCL + 2; i++)
        {
            if (matPvtData->clinfo[i].attrib & CL_ATTRIB_REQUIRED)
            {
                if (matPvtData->clinfo[i].attrib & CL_ATTRIB_OPAQUE)
                {
                    switch (i)
                    {
                    case CL_XYZ:
                        skip += (format->morphBatchSize * 3 + 3) >> 2;
                        break;
                    case CL_XYZUV:
                        skip += format->morphBatchSize;
                        break;
                    case CL_UV:
                        skip += (format->morphBatchSize * 2 + 3) >> 2;
                        break;
                    case CL_UV2:
                        skip += format->morphBatchSize;
                        break;
                    case CL_RGBA:
                        skip += (format->morphBatchSize + 3) >> 2;
                        break;
                    case CL_NORMAL:
                        skip += (format->morphBatchSize * 3 + 15) >> 4;
                        break;
                    case CL_MAXCL:
                        skip += (format->morphBatchSize * 3 + 3) >> 2;
                        break;
                    case CL_MAXCL + 1:
                        skip += (format->morphBatchSize * 3 + 15) >> 4;
                        break;
                    }
                    skip += 1;
                }
                else
                {
                    skip += 2;
                }
            }
        }

        size = 0;
        dataoffset = matPvtData->numBreakOuts * 2 + 1;
        vuoffset = 0;
        for (i = 0; i < CL_MAXCL + 2; i++)
        {
            if (matPvtData->clinfo[i].attrib & CL_ATTRIB_REQUIRED)
            {
                format->fieldRec[i].vuoffset = vuoffset;
                if (matPvtData->clinfo[i].attrib & CL_ATTRIB_OPAQUE)
                {
                    format->fieldRec[i].morphNumVerts = format->morphBatchSize;
                    dataoffset += 1 + size;
                    format->fieldRec[i].morphDataoffset = dataoffset;
                    format->fieldRec[i].reverse = 0;
                    vuoffset++;
                    format->fieldRec[i].morphSkip = skip;
                    switch (i)
                    {
                    case CL_XYZ:
                        size = (format->morphBatchSize * 3 + 3) >> 2;
                        break;
                    case CL_XYZUV:
                        size = format->morphBatchSize;
                        break;
                    case CL_UV:
                        size = (format->morphBatchSize * 2 + 3) >> 2;
                        break;
                    case CL_UV2:
                        size = format->morphBatchSize;
                        break;
                    case CL_RGBA:
                        size = (format->morphBatchSize + 3) >> 2;
                        break;
                    case CL_NORMAL:
                        size = (format->morphBatchSize * 3 + 15) >> 4;
                        break;
                    case CL_MAXCL:
                        size = (format->morphBatchSize * 3 + 3) >> 2;
                        break;
                    case CL_MAXCL + 1:
                        size = (format->morphBatchSize * 3 + 15) >> 4;
                        break;
                    }
                }
                else
                {
                    format->fieldRec[i].morphNumVerts = 0;
                    format->fieldRec[i].morphDataoffset = 0;
                    vuoffset++;
                    format->fieldRec[i].reverse = 0;
                    format->fieldRec[i].morphSkip = 0;
                }
            }
            else if (matPvtData->clinfo[i].attrib & CL_ATTRIB_PLACEHOLDER)
            {
                format->fieldRec[i].vuoffset = vuoffset;
                vuoffset++;
                format->fieldRec[i].morphNumVerts = 0;
                format->fieldRec[i].morphDataoffset = 0;
                format->fieldRec[i].reverse = 0;
                format->fieldRec[i].morphSkip = 0;
            }
        }

        format = &matPvtData->strip;
    }

    return TRUE;
}

/* The instance layout of a mesh (name invented; ps2allatomic.c's reinstance calls it): the batches its vertices
 * take, each cluster's place in the instance data, and the size of the resource entry that holds them.
 * TODO(#1121): near-miss, the same flow (opcodes 384 of 400 in sequence; 403 instructions). Left: register
 * allocation: the game keeps ps2AllPipeData in $t9 and batchesPerTag in $t1 and has a copy of numBatches in $s2
 * (0x0038EF70) for the totally opaque layout, where this needs one callee-saved register more. */
RwUInt32 func_0038EED8(RxPS2AllPipeData *ps2AllPipeData, RwUInt32 numVerts, SkyFieldRec *fieldRec,
                       RwInt32 *batchSizeOut, RwInt32 *batchesPerTagOut, RwInt32 *numBatchesOut)
{
    SkyMaterialNodeData *matPvtData = (SkyMaterialNodeData *)ps2AllPipeData->matPvtData;
    const SkyResEntryFormat *format;
    RwUInt32 batchSize, batchesPerTag, numBatches;
    RwUInt32 totalVerts;
    RwUInt32 size;
    RwUInt32 i;

    if (ps2AllPipeData->meshHeader->flags & (rpMESHHEADERTRISTRIP | rpMESHHEADERPOLYLINE))
        format = &matPvtData->strip;
    else
        format = &matPvtData->list;

    batchSize = format->batchSize;
    batchesPerTag = format->batchesPerTag;
    if (ps2AllPipeData->fastMorphing)
    {
        batchSize = format->morphBatchSize;
        batchesPerTag = format->morphBatchesPerTag;
    }

    numBatches = (numVerts - format->stripReverse - 1 + (batchSize - format->stripReverse)) /
                 (batchSize - format->stripReverse);
    totalVerts = numVerts + format->stripReverse * (numBatches - 1);

    for (i = 0; i < ps2AllPipeData->fastMorphing + CL_MAXCL; i++)
        fieldRec[i] = format->fieldRec[i];

    if (matPvtData->totallyOpaque)
    {
        RwInt32 padding = batchSize * numBatches - totalVerts;
        RwInt32 reverse = 0;
        RwUInt32 numTags = 1;

        size = 0;

        if (fieldRec[CL_XYZ].skip)
        {
            numTags++;
            size += (totalVerts * 3 + 3) >> 2;
        }
        fieldRec[CL_XYZ].reverse = reverse;
        if (fieldRec[CL_XYZ].skip)
            reverse += (padding * 3) >> 2;

        if (fieldRec[CL_XYZUV].skip)
        {
            numTags++;
            size += totalVerts;
        }
        fieldRec[CL_XYZUV].reverse = reverse;
        if (fieldRec[CL_XYZUV].skip)
            reverse += padding;

        if (fieldRec[CL_UV].skip)
        {
            numTags++;
            size += (totalVerts * 2 + 3) >> 2;
        }
        fieldRec[CL_UV].reverse = reverse;
        if (fieldRec[CL_UV].skip)
            reverse += padding >> 1;

        if (fieldRec[CL_UV2].skip)
        {
            numTags++;
            size += totalVerts;
        }
        fieldRec[CL_UV2].reverse = reverse;
        if (fieldRec[CL_UV2].skip)
            reverse += padding;

        if (fieldRec[CL_RGBA].skip)
        {
            numTags++;
            size += (totalVerts + 3) >> 2;
        }
        fieldRec[CL_RGBA].reverse = reverse;
        if (fieldRec[CL_RGBA].skip)
            reverse += padding >> 2;

        if (fieldRec[CL_NORMAL].skip)
        {
            numTags++;
            size += ((batchSize * 3 + 15) >> 4) * (numBatches - 1) +
                    (((totalVerts - batchSize * (numBatches - 1)) * 3 + 15) >> 4);
        }
        fieldRec[CL_NORMAL].reverse = reverse;

        if (ps2AllPipeData->fastMorphing)
        {
            if (fieldRec[CL_NORMAL].skip)
                reverse += ((batchSize * 3 + 15) >> 4) - (((totalVerts - batchSize * (numBatches - 1)) * 3 + 15) >> 4);

            fieldRec[CL_MAXCL].reverse = reverse;
            reverse += (padding * 3) >> 2;
            fieldRec[CL_MAXCL + 1].reverse = reverse;

            size += (totalVerts * 3 + 3) >> 2;
            size += ((batchSize * 3 + 15) >> 4) * (numBatches - 1) +
                    (((totalVerts - batchSize * (numBatches - 1)) * 3 + 15) >> 4);
            numTags += 2;
        }

        size = size + numTags * numBatches + ((numBatches + batchesPerTag - 1) / batchesPerTag) * 9;
    }
    else
    {
        RwInt32 lastBatchVerts = totalVerts - batchSize * (numBatches - 1);
        RwInt32 reverse = 0;
        RwUInt32 offset = (matPvtData->numBreakOuts + 1) * (numBatches * 2);
        RwInt32 batchQW, lastQW;
        RwInt32 skip, dataoffset;

        size = 0;
        for (i = 0; i < CL_MAXCL; i++)
        {
            RwUInt32 attrib = matPvtData->clinfo[i].attrib;

            if (attrib & CL_ATTRIB_REQUIRED)
            {
                if (attrib & CL_ATTRIB_OPAQUE)
                {
                    switch (i)
                    {
                    case CL_XYZ:
                        batchQW = (batchSize * 3 + 3) >> 2;
                        skip = fieldRec[CL_XYZ].skip;
                        dataoffset = fieldRec[CL_XYZ].dataoffset;
                        if (ps2AllPipeData->fastMorphing)
                        {
                            skip = fieldRec[CL_XYZ].morphSkip;
                            dataoffset = fieldRec[CL_XYZ].morphDataoffset;
                        }
                        fieldRec[CL_XYZ].reverse = reverse;
                        offset = dataoffset + skip * (numBatches - 1) + batchQW + 1;
                        reverse += batchQW - ((lastBatchVerts * 3 + 3) >> 2);
                        break;
                    case CL_XYZUV:
                        batchQW = batchSize;
                        skip = fieldRec[CL_XYZUV].skip;
                        dataoffset = fieldRec[CL_XYZUV].dataoffset;
                        if (ps2AllPipeData->fastMorphing)
                        {
                            skip = fieldRec[CL_XYZUV].morphSkip;
                            dataoffset = fieldRec[CL_XYZUV].morphDataoffset;
                        }
                        fieldRec[CL_XYZUV].reverse = reverse;
                        offset = dataoffset + skip * (numBatches - 1) + batchQW + 1;
                        reverse += batchQW - (lastBatchVerts);
                        break;
                    case CL_UV:
                        batchQW = (batchSize + 1) >> 1;
                        skip = fieldRec[CL_UV].skip;
                        dataoffset = fieldRec[CL_UV].dataoffset;
                        if (ps2AllPipeData->fastMorphing)
                        {
                            skip = fieldRec[CL_UV].morphSkip;
                            dataoffset = fieldRec[CL_UV].morphDataoffset;
                        }
                        fieldRec[CL_UV].reverse = reverse;
                        offset = dataoffset + skip * (numBatches - 1) + batchQW + 1;
                        reverse += batchQW - ((lastBatchVerts + 1) >> 1);
                        break;
                    case CL_UV2:
                        batchQW = batchSize;
                        skip = fieldRec[CL_UV2].skip;
                        dataoffset = fieldRec[CL_UV2].dataoffset;
                        if (ps2AllPipeData->fastMorphing)
                        {
                            skip = fieldRec[CL_UV2].morphSkip;
                            dataoffset = fieldRec[CL_UV2].morphDataoffset;
                        }
                        fieldRec[CL_UV2].reverse = reverse;
                        offset = dataoffset + skip * (numBatches - 1) + batchQW + 1;
                        reverse += batchQW - (lastBatchVerts);
                        break;
                    case CL_RGBA:
                        batchQW = (batchSize + 3) >> 2;
                        skip = fieldRec[CL_RGBA].skip;
                        dataoffset = fieldRec[CL_RGBA].dataoffset;
                        if (ps2AllPipeData->fastMorphing)
                        {
                            skip = fieldRec[CL_RGBA].morphSkip;
                            dataoffset = fieldRec[CL_RGBA].morphDataoffset;
                        }
                        fieldRec[CL_RGBA].reverse = reverse;
                        offset = dataoffset + skip * (numBatches - 1) + batchQW + 1;
                        reverse += batchQW - ((lastBatchVerts + 3) >> 2);
                        break;
                    case CL_NORMAL:
                        batchQW = (batchSize * 3 + 15) >> 4;
                        skip = fieldRec[CL_NORMAL].skip;
                        dataoffset = fieldRec[CL_NORMAL].dataoffset;
                        if (ps2AllPipeData->fastMorphing)
                        {
                            skip = fieldRec[CL_NORMAL].morphSkip;
                            dataoffset = fieldRec[CL_NORMAL].morphDataoffset;
                        }
                        fieldRec[CL_NORMAL].reverse = reverse;
                        offset = dataoffset + skip * (numBatches - 1) + batchQW + 1;
                        reverse += batchQW - ((lastBatchVerts * 3 + 15) >> 4);
                        break;
                    }
                }
                else
                {
                    size += (numVerts * matPvtData->clinfo[i].stride + 3) >> 2;
                    fieldRec[i].reverse = 0;
                    fieldRec[i].numVerts = numVerts;
                    fieldRec[i].morphNumVerts = numVerts;
                }
            }
        }

        if (ps2AllPipeData->fastMorphing)
        {
            batchQW = (batchSize * 3 + 3) >> 2;
            fieldRec[CL_MAXCL].reverse = reverse;
            offset = fieldRec[CL_MAXCL].morphDataoffset + fieldRec[CL_MAXCL].morphSkip * (numBatches - 1) + batchQW + 1;
            reverse += batchQW - ((lastBatchVerts * 3 + 3) >> 2);

            batchQW = (batchSize * 3 + 15) >> 4;
            fieldRec[CL_MAXCL + 1].reverse = reverse;
            offset = fieldRec[CL_MAXCL + 1].morphDataoffset + fieldRec[CL_MAXCL + 1].morphSkip * (numBatches - 1) +
                     batchQW + 1;
            reverse += batchQW - ((lastBatchVerts * 3 + 15) >> 4);
        }

        size += offset - reverse;

        for (i = 0; i < ps2AllPipeData->fastMorphing + CL_MAXCL; i++)
        {
            RwUInt32 attrib = matPvtData->clinfo[i].attrib;

            if (attrib & CL_ATTRIB_REQUIRED)
            {
                if (!(attrib & CL_ATTRIB_OPAQUE))
                {
                    if (ps2AllPipeData->fastMorphing)
                        fieldRec[i].morphDataoffset = offset;
                    else
                        fieldRec[i].dataoffset = offset;
                    offset += (numVerts * matPvtData->clinfo[i].stride + 3) >> 2;
                }
            }
        }
    }

    *batchSizeOut = batchSize;
    *batchesPerTagOut = batchesPerTag;
    *numBatchesOut = numBatches;
    return (size << 4) + sizeof(SkyResEntryHeader) + 127;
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
