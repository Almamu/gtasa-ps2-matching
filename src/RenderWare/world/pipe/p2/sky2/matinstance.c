#include <rpworld.h>
#include <eetypes.h>
#include <eekernel.h>
#include <string.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/sky2/matinstance.c#1 $";

/* world/pipe/p2/sky2/matinstance.c by its RCS id (0x0054F870), the code from 0x0038DEB8 to 0x0038FD68: the PS2All
 * material pipelines' bridge functions, the function versions of the RpMeshPS2All*Macro statements (ps2allmaterial.c's
 * SkyIm3DPS2AllBridgeCallBack and the game's bridges, DefaultPipelinePS2.cpp, use the macros: each a MACRO_START/MACRO_STOP block,
 * which is why every body is one), the instance layout code (0x0038E710-0x0038FCD4) and the mesh tests. The
 * function names are RenderWare's macros' without the Macro; the game's names for them aren't known. */

/* RenderWare's PS2All pipeline data (nodePS2All.h), as ps2allmaterial.c has it */
typedef struct RxPS2AllPipeData
{
    void *objPvtData;
    void *matPvtData;
    void *sourceObject;
    RpMeshHeader *meshHeader;
    RwMeshCache *meshCache;
    RxInstanceFlags objInstance;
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
    RxInstanceFlags meshInstance;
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

void _rpMeshPS2AllTex1FilterSetup(RwTextureFilterMode filtering);
void _rpMeshPS2AllMatColourUpload(const RwRGBA *colour, RwReal scale);
void _rpMeshPS2AllSurfacePropertiesUpload(const RwSurfaceProperties *surfProps, RwReal extra);

/* RpMeshPS2AllSyncTextureUpload. Name from the macro the game's bridges use. */
void RpMeshPS2AllSyncTextureUpload(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllSyncTextureUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllGIFTagUpload */
void RpMeshPS2AllGIFTagUpload(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllGIFTagUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllClipInfoUpload */
void RpMeshPS2AllClipInfoUpload(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllClipInfoUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllTextureStateUpload */
void RpMeshPS2AllTextureStateUpload(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllTextureStateUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllAsyncTextureUpload */
void RpMeshPS2AllAsyncTextureUpload(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllAsyncTextureUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllStartVIFUploads */
void RpMeshPS2AllStartVIFUploads(RwUInt32 numInitialQW, RwUInt32 numExtraQW)
{
    RpMeshPS2AllStartVIFUploadsMacro(numInitialQW, numExtraQW);
}

/* RpMeshPS2AllMatColUpload */
void RpMeshPS2AllMatColUpload(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllMatColUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllSurfPropsUpload */
void RpMeshPS2AllSurfPropsUpload(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllSurfPropsUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllVU1CodeIndexSetup */
void RpMeshPS2AllVU1CodeIndexSetup(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllVU1CodeIndexSetupMacro(ps2AllPipeData);
}

/* RpMeshPS2AllVU1CodeUpload */
void RpMeshPS2AllVU1CodeUpload(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllVU1CodeUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllEndVIFUploads */
void RpMeshPS2AllEndVIFUploads(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllEndVIFUploadsMacro(ps2AllPipeData);
}

/* The texture filter mode's TEX1_1 bits, the bridges' function (name invented) */
void _rpMeshPS2AllTex1FilterSetup(RwTextureFilterMode filtering)
{
    SkyTex1FilterSetup(filtering);
}

/* The material colour upload (RenderWare's own function for the bridges, the game's call it; name invented) */
void _rpMeshPS2AllMatColourUpload(const RwRGBA *colour, RwReal scale)
{
    SkyUploadMatColour(colour, scale);
}

/* The surface properties upload (name invented) */
void _rpMeshPS2AllSurfacePropertiesUpload(const RwSurfaceProperties *surfProps, RwReal extra)
{
    SkyUploadSurfaceProperties(surfProps, extra);
}

/* The VU layout of the node's clusters (name invented), from the clusters and buffer sizes the node was set up with
 * (PS2AllMatProcessInitData's last step): how many vertices a batch holds and how many batches a DMA tag takes for
 * strips and lists, and where each cluster goes in a batch on VU1 and in the instance data.
 * The game unrolls the cluster count's loop five times and ends it on a pointer compare (0x0038E7B8-0x0038E8B8): the
 * unit is built with -funroll-loops -freduce-all-givs. The line setup's stripReverse of 1 is totallyOpaque's TRUE
 * (0x0038E72C: the flag is set before the primitive tests) and the game sets it again with the count before the loop
 * (0x0038E7A4). The count loop skips an unused cluster with a continue and counts the others in one place (the
 * required arm's movz before its increment, 0x0038E7DC, and matPvtData in $t6). The opaque batch sizes' tag sums are
 * built up a term at a time (the game adds the constant to the first term, 0x0038E934), and the layout loops keep a
 * cluster's vertex count for its size (0x0038EB80).
 * The sums' fixed part (the first term and the tags' constant) is a variable of its own, added to the RGBA term into
 * the sum (baseQw, morphBaseQw): that add then frees two registers, so sched1 issues it ahead of the normals' shift
 * (which feeds both normal adds, the CL_MAXCL + 1 term being cse'd into it), the RGBA term's quantity is one insn
 * shorter (8 refs over 4, 30000) and it is coloured ahead of batchSize * 3's (27692): batchSize + 3 in $v1 and
 * batchSize * 3 in $a0 (0x0038E974). Building the sum in one variable (`morphQw += (batchSize + 3) >> 2`) swapped the
 * two; 3 * batchSize, batchSize + batchSize * 2, 3 + batchSize, unsigned terms, format->morphBatchSize for batchSize,
 * one statement or the terms swapped or grouped don't give it, and one variable for both fixed parts makes it global.
 * TODO(#1592): the fixed parts' variables are inferred from the morph sum's registers, not from RenderWare's source. */
RwBool _rxPS2AllMatSetupVULayout(SkyMaterialNodeData *matPvtData)
{
    SkyResEntryFormat *format;
    RwUInt8 numClusters;
    RwBool totallyOpaque = TRUE;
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
        matPvtData->list.batchRound = 4;
        matPvtData->strip.batchRound = 4;
        matPvtData->list.stripReverse = 0;
    }
    else
    {
        matPvtData->list.stripReverse = 0;
        matPvtData->list.batchRound = 4;
        matPvtData->strip.batchRound = 4;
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
            if (!(matPvtData->clinfo[i].attrib & CL_ATTRIB_PLACEHOLDER))
                continue;
        }
        else
        {
            if (!(matPvtData->clinfo[i].attrib & CL_ATTRIB_OPAQUE))
                totallyOpaque = FALSE;
        }
        numClusters++;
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
            RwInt32 qw;
            RwInt32 morphQw;
            RwInt32 baseQw, morphBaseQw;

            format->batchSize = format->batchRound * (format->maxInputSize / numClusters / format->batchRound);
            if (format->batchSize < format->batchRound)
                return FALSE;
            batchSize = format->batchSize;
            baseQw = (batchSize * 4 >> 1) + 5;
            qw = baseQw + ((batchSize + 3) >> 2);
            qw += (batchSize * 3 + 15) >> 4;
            format->batchesPerTag = 0xFFFF / qw;

            format->morphBatchSize =
                format->batchRound * (format->maxInputSize / (numClusters + 2) / format->batchRound);
            batchSize = format->morphBatchSize;
            morphBaseQw = (batchSize * 4 >> 1) + 7;
            morphQw = morphBaseQw + ((batchSize + 3) >> 2);
            morphQw += (batchSize * 3 + 15) >> 4;
            morphQw += (batchSize * 3 + 3) >> 2;
            morphQw += (batchSize * 3 + 15) >> 4;
            format->morphBatchesPerTag = 0xFFFF / morphQw;
        }
        else
        {
            format->batchSize = format->maxInputSize / numClusters - format->stripReverse;
            format->batchSize = format->stripReverse + format->batchRound * (format->batchSize / format->batchRound);
            if (format->batchSize < format->batchRound + format->stripReverse)
                return FALSE;
            format->batchesPerTag = 1;

            format->morphBatchSize = format->maxInputSize / (numClusters + 2) - format->stripReverse;
            format->morphBatchSize =
                format->stripReverse + format->batchRound * (format->morphBatchSize / format->batchRound);
            format->morphBatchesPerTag = 1;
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
                    RwInt32 numVerts = format->batchSize;

                    format->fieldRec[i].numVerts = numVerts;
                    dataoffset += 1 + size;
                    format->fieldRec[i].dataoffset = dataoffset;
                    format->fieldRec[i].skip = skip;
                    format->fieldRec[i].reverse = 0;
                    vuoffset++;
                    switch (i)
                    {
                    case CL_XYZ:
                        size = (numVerts * 3 + 3) >> 2;
                        break;
                    case CL_XYZUV:
                        size = numVerts;
                        break;
                    case CL_UV:
                        size = (numVerts * 2 + 3) >> 2;
                        break;
                    case CL_UV2:
                        size = numVerts;
                        break;
                    case CL_RGBA:
                        size = (numVerts + 3) >> 2;
                        break;
                    case CL_NORMAL:
                        size = (numVerts * 3 + 15) >> 4;
                        break;
                    }
                }
                else
                {
                    format->fieldRec[i].numVerts = 0;
                    format->fieldRec[i].dataoffset = 0;
                    format->fieldRec[i].skip = 0;
                    format->fieldRec[i].reverse = 0;
                    vuoffset++;
                }
            }
            else if (matPvtData->clinfo[i].attrib & CL_ATTRIB_PLACEHOLDER)
            {
                format->fieldRec[i].vuoffset = vuoffset;
                vuoffset++;
                format->fieldRec[i].numVerts = 0;
                format->fieldRec[i].dataoffset = 0;
                format->fieldRec[i].skip = 0;
                format->fieldRec[i].reverse = 0;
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
                    RwInt32 numVerts = format->morphBatchSize;

                    format->fieldRec[i].morphNumVerts = numVerts;
                    dataoffset += 1 + size;
                    format->fieldRec[i].morphDataoffset = dataoffset;
                    format->fieldRec[i].morphSkip = skip;
                    format->fieldRec[i].reverse = 0;
                    vuoffset++;
                    switch (i)
                    {
                    case CL_XYZ:
                        size = (numVerts * 3 + 3) >> 2;
                        break;
                    case CL_XYZUV:
                        size = numVerts;
                        break;
                    case CL_UV:
                        size = (numVerts * 2 + 3) >> 2;
                        break;
                    case CL_UV2:
                        size = numVerts;
                        break;
                    case CL_RGBA:
                        size = (numVerts + 3) >> 2;
                        break;
                    case CL_NORMAL:
                        size = (numVerts * 3 + 15) >> 4;
                        break;
                    case CL_MAXCL:
                        size = (numVerts * 3 + 3) >> 2;
                        break;
                    case CL_MAXCL + 1:
                        size = (numVerts * 3 + 15) >> 4;
                        break;
                    }
                }
                else
                {
                    format->fieldRec[i].morphNumVerts = 0;
                    format->fieldRec[i].morphDataoffset = 0;
                    format->fieldRec[i].morphSkip = 0;
                    format->fieldRec[i].reverse = 0;
                    vuoffset++;
                }
            }
            else if (matPvtData->clinfo[i].attrib & CL_ATTRIB_PLACEHOLDER)
            {
                format->fieldRec[i].vuoffset = vuoffset;
                vuoffset++;
                format->fieldRec[i].morphNumVerts = 0;
                format->fieldRec[i].morphDataoffset = 0;
                format->fieldRec[i].morphSkip = 0;
                format->fieldRec[i].reverse = 0;
            }
        }

        format = &matPvtData->strip;
    }

    return TRUE;
}

/* The instance layout of a mesh (name invented; ps2allatomic.c's reinstance calls it): the batches its vertices
 * take, each cluster's place in the instance data, and the size of the resource entry that holds them.
 * The batch count rounds up with the divisor less one as a term of its own: fold moves a literal off the second term
 * of a sum onto the first, so the vertices less one are added to it (0x0038EF4C), where a literal on the first term
 * goes onto the second. The offset's two words per batch are a shift (0x0038F1D0): fold would move a `* 2` onto the
 * breakouts. A cluster the instance callback fills sets its reverse last, so the store whose address dies goes first
 * in sched1 and the three stores keep the game's order (0x0038F3D0).
 * The opaque branch's fast-morph clusters follow the pattern of the clusters before them (a tag, the size, the
 * reverse store, then the next reverse), which gives the game's temporaries (0x0038F138), and the size of a DMA tag
 * group, a quadword and eight more, is two additions: the game adds the tag count to the size before its * 8
 * (0x0038F1B8). TODO(#1588): the split of the * 9 is from the game's add order, not from RenderWare's source.
 * The opaque cases read a cluster's skip before its dataoffset (the dataoffset load goes last, into the test's delay
 * slot, 0x0038F248). The fast-morph tail reads skip into the cases' variable (0x0038F400: its load and product are
 * untied, $a0 and $a2, as skip is a global pseudo there) and keeps the clusters' quadwords in a variable of its own
 * ($t3, 0x0038F41C), with the batchSize * 3 terms recomputed and the last batch's inline: batchQW in the tail gave it
 * the tail's $a0 temporary as a preference, which reached the cases' batchSize * 3 + 3 temporaries (they die into
 * batchQW and conflict with skip) and moved skip off $a0. The size's shift is a statement of its own (0x0038F4E8, in
 * size's $a3). */
RwUInt32 _rpMeshPS2AllInstanceLayout(RxPS2AllPipeData *ps2AllPipeData, RwUInt32 numVerts, SkyFieldRec *fieldRec,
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

    numBatches = (numVerts - format->stripReverse + (batchSize - format->stripReverse - 1)) /
                 (batchSize - format->stripReverse);
    totalVerts = numVerts + format->stripReverse * (numBatches - 1);

    for (i = 0; i < ps2AllPipeData->fastMorphing + CL_MAXCL; i++)
        fieldRec[i] = format->fieldRec[i];

    if (matPvtData->totallyOpaque)
    {
        RwInt32 padding = batchSize * numBatches - totalVerts;
        RwUInt32 numTags = 1;
        RwInt32 reverse = 0;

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

            numTags++;
            size += (totalVerts * 3 + 3) >> 2;
            fieldRec[CL_MAXCL].reverse = reverse;
            reverse += (padding * 3) >> 2;

            numTags++;
            size += ((batchSize * 3 + 15) >> 4) * (numBatches - 1) +
                    (((totalVerts - batchSize * (numBatches - 1)) * 3 + 15) >> 4);
            fieldRec[CL_MAXCL + 1].reverse = reverse;
        }

        size += numTags * numBatches;
        size += (numBatches + batchesPerTag - 1) / batchesPerTag;
        size += ((numBatches + batchesPerTag - 1) / batchesPerTag) * 8;
    }
    else
    {
        RwInt32 lastBatchVerts = totalVerts - batchSize * (numBatches - 1);
        RwInt32 reverse = 0;
        RwUInt32 offset = (matPvtData->numBreakOuts + 1) * (numBatches << 1);
        RwInt32 batchQW;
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
                    fieldRec[i].numVerts = numVerts;
                    fieldRec[i].morphNumVerts = numVerts;
                    fieldRec[i].reverse = 0;
                }
            }
        }

        if (ps2AllPipeData->fastMorphing)
        {
            RwInt32 morphQW;

            morphQW = (batchSize * 3 + 3) >> 2;
            fieldRec[CL_MAXCL].reverse = reverse;
            skip = fieldRec[CL_MAXCL].morphSkip;
            offset = fieldRec[CL_MAXCL].morphDataoffset + skip * (numBatches - 1) + morphQW + 1;
            reverse += morphQW - ((lastBatchVerts * 3 + 3) >> 2);

            morphQW = (batchSize * 3 + 15) >> 4;
            fieldRec[CL_MAXCL + 1].reverse = reverse;
            skip = fieldRec[CL_MAXCL + 1].morphSkip;
            offset = fieldRec[CL_MAXCL + 1].morphDataoffset + skip * (numBatches - 1) + morphQW + 1;
            reverse += morphQW - ((lastBatchVerts * 3 + 15) >> 4);
        }

        offset -= reverse;
        size += offset;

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
    size <<= 4;
    return size + sizeof(SkyResEntryHeader) + 127;
}

/* The DMA chain of a mesh's instance data (name invented; ps2allatomic.c's reinstance calls it after the layout):
 * for each batch, a CNT tag every batchesPerTag batches, then a REF tag for each cluster the instance callback
 * fills (its stride from the unpack format) and the opaque clusters' unpacks in place, then the batch's ITOP and
 * MSCALF (the first) or MSCNT; a RET tag ends the chain.
 * The zero quadword after each opaque cluster is made once at the function's start (0x0038F524) and stored by each
 * case: with the eight stores (25 refs) it outranks tagOpen and takes $t9 (0x0038FC0C), where one store after the
 * switch left it in memory.
 * The unpack formats' switch has V4_32 as a case of its own (0x0038F6D8: the game's compare tree splits at V3_32, which
 * takes seven case values; V4_32 jumps to the default, so its test goes).
 * The vertex count is read before the primitive test and the strips' total is its own assignment (numVerts in $a0,
 * totalVerts stored in each arm, 0x0038F5A8 and 0x0038F5B4), and the batch count the strips' sum takes is read once
 * there too (0x0038F578); the loops read the header's. The batches per tag are assigned after the declarations: the
 * variable is declared ahead of the vertex counts, which orders the spilled ones' stack slots (0x0038F57C), and is
 * read after them (0x0038F56C). batchVerts and j are function-scope variables declared ahead of i: i's pseudo number
 * orders gcse's two PRE copies, i + 1 at 0x10 and fastMorphing at 0x14 (0x0038F67C). TODO(#1589): the declaration
 * order and the late assignment are inferred from the stack slots and the PRE copies' order, not from RenderWare's
 * source.
 * The CNT tag's FLUSH word is a conditional in $v1 (movn, 0x0038F630) and the REF tag's DMA word one expression ending
 * in tmp's $a3 (0x0038F7F0), its address a pointer of its own computed after the format bits and the VU offset
 * (0x0038F7B4: that orders the block's temporaries so the format bits keep tmp1's $a0). The REF tag's VIF word ORs
 * the VU offset into the format bits before the count (0x0038F7EC, then 0x0038F804), and its round-up division adds
 * stride - 1 (fold computes it as the game's - 1 then + stride, 0x0038F7A0; - 1 + stride gave a stride - 1 temporary
 * that held $t2). Every opaque case builds its UNPACK word in a block variable and the quadword's upper half in the
 * shared tmp1 (0x0038F8FC); the fast-morph cases OR the VU1 offset of the second target, the first operand, into the
 * format word (0x0038FB80), so their sizes take $v1 and ltmp the game's $a1.
 * The unit is built with -fmove-all-movables, as the sky2 driver units are: loop.c's first pass then hoists the 24 and
 * the header + 152 and + 156 addends of the REF loop (insns 325, 329, 345; without the flag move_movables' threshold,
 * 128 less 3 a move, is 113 against the loop's 115 insns there), so the j * 24 giv is reduced in that pass and the
 * dataoffset pointer, re-reduced in the second, is initialised after it (0x0038F6B0): $t8 for the pointer, $t9 for
 * the zero quadword (0x0038FC0C).
 * The REF loop's bound is the sum in the for's test: loop.c hoists it and cse2 makes it a copy of the pre-test's sum
 * ($v1 to $s6, 0x0038F6A4). The REF tag's STCYCL word ORs the constant into the shifted upper half before sizeOnVU
 * (0x0038F80C: the 64-bit OR keeps 0x01000100 a DImode constant, one insn in sched1, split into its lui/ori only
 * afterwards), so the hoisted sizeOnVU | 0x01000100 is ready at t=2 and issues ahead of the bound's copy (both free
 * as many registers as they set; the OR is the earlier insn). The bound then lives as long as it (96 insns) and takes
 * $s6 on the lower pseudo number, the OR's value going to memory (0x0038F6A0). With sizeOnVU | 0x01000100 grouped the
 * constant is an SImode lui/ori, the OR waits for the ori until t=3, the copy (its source dying there) issues first
 * and the two swap; a bound variable set before the loop gives one pseudo for the pre-test and the bound.
 * TODO(#1593): the STCYCL word's operand order is inferred from the preheader's registers, not from RenderWare's
 * source. The
 * opaque loop reads its attrib through clinfo + j, which adds the index first (0x0038F864: clinfo[j] gave the base
 * first). */
RwBool _rpMeshPS2AllBuildInstanceDMA(RxPS2AllPipeData *ps2AllPipeData)
{
    SkyMaterialNodeData *matPvtData = (SkyMaterialNodeData *)ps2AllPipeData->matPvtData;
    SkyResEntryHeader *header = (SkyResEntryHeader *)(*ps2AllPipeData->cacheEntryRef + 1);
    RwUInt32 sizeOnVU = matPvtData->sizeOnVU;
    RwUInt32 batchesPerTag;
    RwInt32 numVerts = header->numVerts, totalVerts, stripReverse;
    RwInt32 numBatches = header->numBatches;
    RwUInt128 *data = header->data, *lastTag;
    RwBool tagOpen;
    u_long tmp, tmp1;
    u_long128 ltmp;
    u_long128 nullQW;
    RwInt32 batchVerts;
    RwInt32 j;
    RwInt32 i;

    batchesPerTag = header->batchesPerTag;
    MAKE128(nullQW, 0, 0);
    if (ps2AllPipeData->meshHeader->flags & (rpMESHHEADERTRISTRIP | rpMESHHEADERPOLYLINE))
    {
        stripReverse = matPvtData->strip.stripReverse;
        totalVerts = numVerts + stripReverse * (numBatches - 1);
    }
    else
    {
        stripReverse = matPvtData->list.stripReverse;
        totalVerts = numVerts;
    }

    lastTag = data;
    tagOpen = FALSE;
    for (i = 0; i < header->numBatches; i++)
    {
        if (i < header->numBatches - 1)
            batchVerts = header->batchSize;
        else
            batchVerts = totalVerts - (header->numBatches - 1) * header->batchSize;

        if (!(i % batchesPerTag))
        {
            /* CNT, the batches' data since the last one */
            tmp = ((data - lastTag) - 1) | 0x10000000l;
            MAKE128(ltmp, i ? 0 : 0x1100000011000000l, tmp); /* FLUSH, FLUSH */
            if (matPvtData->totallyOpaque && i)
            {
                *(u_long *)lastTag = tmp;
                tagOpen = TRUE;
                lastTag = data;
            }
            else
            {
                *lastTag = ltmp;
                lastTag = data++;
            }
        }

        for (j = 0; j < (RwInt32)ps2AllPipeData->fastMorphing + CL_MAXCL; j++)
        {
            RwUInt32 attrib = matPvtData->clinfo[j].attrib;

            if (attrib & CL_ATTRIB_REQUIRED)
            {
                if (!(attrib & CL_ATTRIB_OPAQUE))
                {
                    RwInt32 stride;
                    RwInt32 offset;
                    RwInt32 numWords;
                    RwUInt128 *src;

                    switch (attrib & 0xFF000000)
                    {
                    case 0x60000000: /* S_32 */
                    case 0x65000000: /* V2_16 */
                    case 0x6E000000: /* V4_8 */
                        stride = 1;
                        break;
                    case 0x64000000: /* V2_32 */
                    case 0x6D000000: /* V4_16 */
                        stride = 2;
                        break;
                    case 0x68000000: /* V3_32 */
                        stride = 3;
                        break;
                    case 0x6C000000: /* V4_32 */
                    default:
                        stride = 4;
                        break;
                    }

                    offset = header->fieldRec[j].dataoffset;
                    if (ps2AllPipeData->fastMorphing)
                        offset = header->fieldRec[j].morphDataoffset;

                    numWords = batchVerts * stride;

                    /* REF, the cluster's part of the batch */
                    tmp1 = (u_long)((matPvtData->clinfo[j].attrib & 0xFF004000) | 0x8000);
                    tmp1 |= header->fieldRec[j].vuoffset;
                    src = header->data + offset;
                    tmp = (((numWords + 3) >> 2) | 0x30000000l) |
                          (((u_long)(RwUInt32)(i * (stride << 2) * (header->batchSize - stripReverse)) + (u_long)src)
                           << 32);
                    tmp1 = (u_long)((batchVerts + (((numWords + 3) & ~3) - numWords + (stride - 1)) / stride) << 16) |
                           tmp1;
                    tmp1 = (tmp1 << 32) | 0x01000100l | sizeOnVU;
                    MAKE128(ltmp, tmp1, tmp);
                    *lastTag = ltmp;
                    tmp = 0x10000000l; /* CNT, no quadwords */
                    MAKE128(ltmp, 0, tmp);
                    *data++ = ltmp;
                    lastTag = data++;
                }
            }
        }

        for (j = 0; j < (RwInt32)ps2AllPipeData->fastMorphing + CL_MAXCL; j++)
        {
            RwUInt32 attrib = (matPvtData->clinfo + j)->attrib;

            if (attrib & CL_ATTRIB_REQUIRED)
            {
                if (attrib & CL_ATTRIB_OPAQUE)
                {
                    switch (j)
                    {
                    case CL_XYZ:
                        if (tagOpen)
                        {
                            tmp = *(u_long *)data;
                            tagOpen = FALSE;
                        }
                        else
                            tmp = 0x0500000000000000l; /* NOP, STMOD */
                        {
                            u_long vif = (batchVerts << 16) | 0x68008000;

                            vif |= header->fieldRec[j].vuoffset;
                            tmp1 = (sizeOnVU | 0x01000100l) | (vif << 32);
                            MAKE128(ltmp, tmp1, tmp);
                        }
                        *data = ltmp;
                        data += (batchVerts * 3 + 3) >> 2;
                        *data++ = nullQW;
                        break;
                    case CL_XYZUV:
                        if (tagOpen)
                        {
                            tmp = *(u_long *)data;
                            tagOpen = FALSE;
                        }
                        else
                            tmp = 0x0500000000000000l;
                        {
                            u_long vif = (batchVerts << 16) | 0x6C008000;

                            vif |= header->fieldRec[j].vuoffset;
                            tmp1 = (sizeOnVU | 0x01000100l) | (vif << 32);
                            MAKE128(ltmp, tmp1, tmp);
                        }
                        *data = ltmp;
                        data += batchVerts;
                        *data++ = nullQW;
                        break;
                    case CL_UV:
                        if (tagOpen)
                        {
                            tmp = *(u_long *)data;
                            tagOpen = FALSE;
                        }
                        else
                            tmp = 0x0500000000000000l;
                        {
                            u_long vif = (batchVerts << 16) | 0x64008000;

                            vif |= header->fieldRec[j].vuoffset;
                            tmp1 = (sizeOnVU | 0x01000100l) | (vif << 32);
                            MAKE128(ltmp, tmp1, tmp);
                        }
                        *data = ltmp;
                        data += (batchVerts * 2 + 3) >> 2;
                        *data++ = nullQW;
                        break;
                    case CL_UV2:
                        if (tagOpen)
                        {
                            tmp = *(u_long *)data;
                            tagOpen = FALSE;
                        }
                        else
                            tmp = 0x0500000000000000l;
                        {
                            u_long vif = (batchVerts << 16) | 0x6C008000;

                            vif |= header->fieldRec[j].vuoffset;
                            tmp1 = (sizeOnVU | 0x01000100l) | (vif << 32);
                            MAKE128(ltmp, tmp1, tmp);
                        }
                        *data = ltmp;
                        data += batchVerts;
                        *data++ = nullQW;
                        break;
                    case CL_RGBA:
                        if (tagOpen)
                        {
                            tmp = *(u_long *)data;
                            tagOpen = FALSE;
                        }
                        else
                            tmp = 0x0500000000000000l;
                        {
                            u_long vif = (batchVerts << 16) | 0x6E00C000;

                            vif |= header->fieldRec[j].vuoffset;
                            tmp1 = (sizeOnVU | 0x01000100l) | (vif << 32);
                            MAKE128(ltmp, tmp1, tmp);
                        }
                        *data = ltmp;
                        data += (batchVerts + 3) >> 2;
                        *data++ = nullQW;
                        break;
                    case CL_NORMAL:
                        if (tagOpen)
                        {
                            tmp = *(u_long *)data;
                            tagOpen = FALSE;
                        }
                        else
                            tmp = 0x0500000000000000l;
                        {
                            u_long vif = (batchVerts << 16) | 0x6A008000;

                            vif |= header->fieldRec[j].vuoffset;
                            tmp1 = (sizeOnVU | 0x01000100l) | (vif << 32);
                            MAKE128(ltmp, tmp1, tmp);
                        }
                        *data = ltmp;
                        data += (batchVerts * 3 + 15) >> 4;
                        *data++ = nullQW;
                        break;
                    case CL_MAXCL:
                        if (tagOpen)
                        {
                            tmp = *(u_long *)data;
                            tagOpen = FALSE;
                        }
                        else
                            tmp = 0x0500000000000000l;
                        {
                            u_long vif = (batchVerts << 16) | 0x68008000;

                            tmp1 = (((batchVerts * sizeOnVU) | vif) << 32) | 0x01000404l;
                        }
                        MAKE128(ltmp, tmp1, tmp);
                        *data = ltmp;
                        data += (batchVerts * 3 + 3) >> 2;
                        *data++ = nullQW;
                        break;
                    case CL_MAXCL + 1:
                        if (tagOpen)
                        {
                            tmp = *(u_long *)data;
                            tagOpen = FALSE;
                        }
                        else
                            tmp = 0x0500000000000000l;
                        {
                            u_long vif = (batchVerts << 16) | 0x6A008000;

                            tmp1 = (((sizeOnVU * batchVerts + batchVerts) | vif) << 32) | 0x01000404l;
                        }
                        MAKE128(ltmp, tmp1, tmp);
                        *data = ltmp;
                        data += (batchVerts * 3 + 15) >> 4;
                        *data++ = nullQW;
                        break;
                    }
                }
            }
        }

        /* ITOP and MSCALF the first batch, MSCNT the others */
        tmp = 0x1700000000000000l;
        if (!i)
            tmp = 0x1500000000000000l;
        tmp |= batchVerts | 0x04000000;
        MAKE128(ltmp, 0, tmp);
        *data++ = ltmp;
    }

    /* RET, the last batches' data */
    ((u_long *)data)[-1] = 0x1100000011000000l;
    tmp = ((data - lastTag) - 1) | 0x60000000l;
    *(u_long *)lastTag = tmp;
    if (!matPvtData->totallyOpaque)
        ((u_long *)lastTag)[1] = 0;

    return TRUE;
}

/* A mesh's vertex count as instanced: a fan's indices expanded to a list's, three for each triangle after the first
 * two. A statement of its own: the game works the instance header out first (0x0038FCDC-0x0038FCE4, and in
 * ps2allatomic.c's RpMeshPS2AllMeshInstanceTestCallBack) */
#define SkyMeshGetNumVertsMacro(_numVerts, _p2apd)                                                                      \
    MACRO_START                                                                                                         \
    {                                                                                                                   \
        (_numVerts) = (_p2apd)->mesh->numIndices;                                                                       \
        if ((_p2apd)->meshHeader->flags & rpMESHHEADERTRIFAN)                                                           \
            (_numVerts) = ((_numVerts) - 2) * 3;                                                                        \
    }                                                                                                                   \
    MACRO_STOP

/* RpMeshPS2AllTestNumVerts: a mesh whose vertex count isn't its instance data's is reinstanced */
void RpMeshPS2AllTestNumVerts(RxPS2AllPipeData *ps2AllPipeData)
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
void RpMeshPS2AllTestMeshID(RxPS2AllPipeData *ps2AllPipeData)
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

extern void _rwDMAForceBufferSwap(void);

/* The mesh cache entries' destroy notification, which the native mesh reader installs (0x003904B4): an entry still in
   use by a DMA packet waits out both buffers. Name inferred; GTA III's copy, reDestroyCallback, ends this file too */
void SkyMeshEntryDestroyNotify(RwResEntry *entry)
{
    const rwPS2AllResEntryHeader *header = (const rwPS2AllResEntryHeader *)(entry + 1);
    if (header->refCnt)
    {
        _rwDMAForceBufferSwap();
        _rwDMAForceBufferSwap();
    }
}

enum { rwMEMHINTDUR_EVENT = 0x30000, rwID_WORLDPIPEMODULE = 0x50D };

/* in baresour.c */
extern RwBool RwResourcesFreeResEntry(RwResEntry *entry);

/* Frees a mesh cache and the entries it holds, last to first: an entry still in the resource arena only loses its owner
   (the arena frees it later), any other is freed here (0x38feb8; name invented). The unit's
   -funroll-loops -freduce-all-givs give the count its own register, copied into the loop's (0x38fee4). Inline:
   _rwMeshCacheReset expands it, and at -O2 gcc holds back only inline functions, so it comes out after the reset, as
   in the original */
inline void _rwMeshCacheDestroy(RwMeshCache *meshCache)
{
    RwInt32 n = meshCache->lengthOfMeshesArray;

    while (n--)
    {
        RwResEntry *entry = meshCache->meshes[n];

        if (entry != NULL)
        {
            if (entry->link.next == NULL && entry->link.prev == NULL)
            {
                SkyMeshEntryDestroyNotify(entry);
                RwResourcesFreeResEntry(entry);
            }
            else
            {
                entry->ownerRef = NULL;
            }
        }
    }

    RwFree(meshCache);
}

/* Gives an object a new, empty mesh cache for this many meshes, freeing the one it had (0x38fd98; name invented) */
RwMeshCache **_rwMeshCacheReset(RwMeshCache **meshCacheRef, RwUInt32 numMeshes)
{
    if (*meshCacheRef != NULL)
    {
        _rwMeshCacheDestroy(*meshCacheRef);
        *meshCacheRef = NULL;
    }

    *meshCacheRef = (RwMeshCache *)RwMalloc(sizeof(RwMeshCache) + (numMeshes - 1) * sizeof(RwResEntry *),
                                            rwMEMHINTDUR_EVENT | rwID_WORLDPIPEMODULE);
    if (*meshCacheRef != NULL)
    {
        (*meshCacheRef)->lengthOfMeshesArray = numMeshes;
        memset((*meshCacheRef)->meshes, 0, numMeshes * sizeof(RwResEntry *));
    }

    return meshCacheRef;
}
