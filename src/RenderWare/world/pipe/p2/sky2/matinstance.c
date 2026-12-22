#include <rpworld.h>
#include <eetypes.h>
#include <eekernel.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/sky2/matinstance.c#1 $";

/* world/pipe/p2/sky2/matinstance.c by its RCS id (0x0054F870), the code from 0x0038DEB8 to 0x0038FD68: the PS2All
 * material pipelines' bridge functions, the function versions of the RpMeshPS2All*Macro statements (ps2allmaterial.c's
 * func_00394530 and the game's bridges, DefaultPipelinePS2.cpp, use the macros: each a MACRO_START/MACRO_STOP block,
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
 * Not matched yet (#1494): near-miss, 489 of 498 instructions in place (498 instructions). The game unrolls the cluster
 * count's loop five times and ends it on a pointer compare (0x0038E7B8-0x0038E8B8): the unit is built with
 * -funroll-loops -freduce-all-givs. The line setup's stripReverse of 1 is totallyOpaque's TRUE (0x0038E72C: the flag is
 * set before the primitive tests) and the game sets it again with the count before the loop (0x0038E7A4). The count
 * loop skips an unused cluster with a continue and counts the others in one place (the required arm's movz before its
 * increment, 0x0038E7DC, and matPvtData in $t6). The opaque batch sizes' tag sums are built up a term at a time (the
 * game adds the constant to the first term, 0x0038E934), and the layout loops keep a cluster's vertex count for its
 * size (0x0038EB80). Left: two scratch registers swapped in the morph tag sum (0x0038E974: the game has batchSize * 3
 * in $a0 and batchSize + 3 in $v1). The instruction order is the game's; in the .lreg batchSize << 1, batchSize * 3
 * and batchSize * 3 + 3 are one quantity (18 refs over 13 insns, priority 27692) and it is coloured, taking $v1, ahead
 * of batchSize + 3 and its shift (8 refs over 5 insns, 24000). The RGBA term's quantity needs one insn less of life
 * (8 refs over 4, 30000) to go first: sched1 issues the shift of the normals' term (insn 377) and then the RGBA add
 * (366) in the same cycle, a tie broken by dependents (377 feeds both normal adds, the CL_MAXCL + 1 term being cse'd
 * into it: 3 to 2); with the add first, or the + 3 issued after the + 7 (insn 359), it would. Writing 3 * batchSize,
 * batchSize + batchSize * 2, 3 + batchSize, unsigned terms, format->morphBatchSize for batchSize, a block variable for
 * the morph size or for batchSize * 3 changes nothing; one statement, the terms swapped or grouped, or batchSize * 2
 * for the halved product change more. */
RwBool func_0038E710(SkyMaterialNodeData *matPvtData)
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

            format->batchSize = format->batchRound * (format->maxInputSize / numClusters / format->batchRound);
            if (format->batchSize < format->batchRound)
                return FALSE;
            batchSize = format->batchSize;
            qw = (batchSize * 4 >> 1) + 5;
            qw += (batchSize + 3) >> 2;
            qw += (batchSize * 3 + 15) >> 4;
            format->batchesPerTag = 0xFFFF / qw;

            format->morphBatchSize =
                format->batchRound * (format->maxInputSize / (numClusters + 2) / format->batchRound);
            batchSize = format->morphBatchSize;
            morphQw = (batchSize * 4 >> 1) + 7;
            morphQw += (batchSize + 3) >> 2;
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
 * The fast-morph tail keeps batchSize * 3 in batchQW (0x0038F408, $a1 for both its sums, 0x0038F42C) and the two
 * clusters' quadwords in a variable of its own (morphQW, $t3, 0x0038F41C and 0x0038F440): with the quadwords in
 * batchQW, its tail stretch overlapped local-alloc's $a1 temporaries and took $t2 from fieldRec (which then swapped
 * $t2/$t3 with format), and the final loop's pointer and offset lost the game's $t2/$a2. batchQW is unsigned (the
 * tail's shifts are srl, 0x0038F41C).
 * The last batch's sizes go into lastQW (declared for it): with the terms inline the batchSize * 3 + 3 temporaries of
 * the CL_XYZ case prefer $a0 (through batchQW) and skip goes off $a0 to $t2, which spreads to most of the function
 * (248 lines). TODO(#1568): lastQW is steering, not from RenderWare's source; the game's last-batch terms are in two
 * registers ($v1 then $v0, 0x0038F420 and 0x0038F444), so they were temporaries.
 * The opaque cases read a cluster's dataoffset before its skip: skip (sign-extended) then lives the shorter and outranks
 * dataoffset in global allocation, so skip takes $a0 and dataoffset $a2 as in the game (0x0038F240).
 * The non-opaque clusters' data follows the opaque clusters' less the last batches' reverse: the offset itself is
 * reduced (0x0038F460, the final loop stores the reduced value, 0x0038F4A4), not only the size.
 * Not matched yet (#1494): near-miss, the same flow and the game's frame (398 instructions to 400, 108 lines differ;
 * gcc-regalloc --game: 43 of 46 global pseudos). Left: dataoffset and batchQW swap $a1/$a2 in the opaque cases
 * (0x0038F248, 0x0038F250): dataoffset comes first in the global order and takes $a1, which in the game a lower-priority
 * pseudo must prefer: batchQW does if the tail's batchQW + 15 temporary is $a1 as in the game (0x0038F42C), ours $a2
 * (local-alloc, block of the tail: the game's skip and its product are untied, $a0/$a2, ours both $a1). The RGBA case
 * keeps its own copy of the shared case tail in the game (0x0038F34C, two more instructions), and the opaque
 * branch's fast-morph sizes take other temporaries (0x0038F138).
 * Leads: the game's tail uses the cases' skip (a global pseudo, $a0 as in the cases: its load and product are untied,
 * $a0 and $a2, 0x0038F400-0x0038F40C) with the last-batch terms inline. Written so (skip = morphSkip in the tail, no
 * lastQW), the tail's locals are the game's but for batchSize << 1 ($v1 for $a1), and global-alloc gets 43 of 45; only
 * skip and dataoffset swap $a2/$a0. That needs the cases' skip loads out of the batchSize * 3 + 3 and + 15
 * temporaries' lives: in the .lreg (sched1's order) each case loads skip between the temporary's birth and its shift
 * into batchQW, so it conflicts with them, they inherit batchQW's $a0 (the tail's batchQW + 3), and skip leaves $a0
 * for $t2 (182 lines). Reading skip after the fastMorphing test (`skip = fastMorphing ? morphSkip : skip`, the
 * dataoffset if kept) removes those conflicts and gives 82 lines, but each case gets a second branch (406
 * instructions), so the game's cases read both fields ahead of one test and its sched1 put skip's load after the
 * shift. Ordering the three statements of a case differently changes nothing (sched1 reorders them); two ifs, or an
 * if/else with both fields, are 88 and 222. Either the game's case block has some other insn that holds skip's load
 * back in sched1, or the tail's batchSize * 3 isn't batchQW there (but then dataoffset has nothing lower-priority
 * preferring $a1 to keep it off $a1). */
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

    numBatches = (numVerts - format->stripReverse + (batchSize - format->stripReverse - 1)) /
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
        RwUInt32 offset = (matPvtData->numBreakOuts + 1) * (numBatches << 1);
        RwUInt32 batchQW;
        RwInt32 lastQW;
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
                        dataoffset = fieldRec[CL_XYZ].dataoffset;
                        skip = fieldRec[CL_XYZ].skip;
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
                        dataoffset = fieldRec[CL_XYZUV].dataoffset;
                        skip = fieldRec[CL_XYZUV].skip;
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
                        dataoffset = fieldRec[CL_UV].dataoffset;
                        skip = fieldRec[CL_UV].skip;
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
                        dataoffset = fieldRec[CL_UV2].dataoffset;
                        skip = fieldRec[CL_UV2].skip;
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
                        dataoffset = fieldRec[CL_RGBA].dataoffset;
                        skip = fieldRec[CL_RGBA].skip;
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
                        dataoffset = fieldRec[CL_NORMAL].dataoffset;
                        skip = fieldRec[CL_NORMAL].skip;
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

            batchQW = batchSize * 3;
            morphQW = (batchQW + 3) >> 2;
            fieldRec[CL_MAXCL].reverse = reverse;
            offset = fieldRec[CL_MAXCL].morphDataoffset + fieldRec[CL_MAXCL].morphSkip * (numBatches - 1) + morphQW + 1;
            lastQW = (lastBatchVerts * 3 + 3) >> 2;
            reverse += morphQW - lastQW;

            morphQW = (batchQW + 15) >> 4;
            fieldRec[CL_MAXCL + 1].reverse = reverse;
            offset = fieldRec[CL_MAXCL + 1].morphDataoffset + fieldRec[CL_MAXCL + 1].morphSkip * (numBatches - 1) +
                     morphQW + 1;
            lastQW = (lastBatchVerts * 3 + 15) >> 4;
            reverse += morphQW - lastQW;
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
    return (size << 4) + sizeof(SkyResEntryHeader) + 127;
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
 * The VIF words are built in temporaries, not in a variable the cases share: the CNT tag's FLUSH word is a conditional
 * in $v1 (movn, 0x0038F630), the REF tag's DMA word one expression ending in tmp's $a3 (0x0038F7F0), and each opaque
 * case's UNPACK word a block variable of its own whose final OR, the sizeOnVU term first, is tied to that term's $a0
 * (0x0038F8FC). The REF tag's VIF word ORs the VU offset into the format bits before the count (0x0038F7EC, then
 * 0x0038F804), and its round-up division adds stride - 1 (fold computes it as the game's - 1 then + stride,
 * 0x0038F7A0; - 1 + stride gave a stride - 1 temporary that held $t2).
 * Not matched yet (#1494): draft, the same flow (495 instructions, 193 lines differ). Left: ltmp takes $v1 (the FLUSH
 * conditional's register, its first preference) where the game has $a1, which puts tmp1 in $a1 and the REF block's
 * temporaries a0/a1 swapped (block 33: the offset * 16 coloured before the format bits); the REF loop's bound and
 * the hoisted sizeOnVU | 0x01000100 tie in the global order (5 refs, 97 insns to 96): sched1 issues the bound's copy
 * a cycle before the OR (its input dies there), so the constant gets $s6 and the bound memory, the game the other
 * way round (0x0038F6A0); and the RGBA case's sizeOnVU term is scheduled after the address (0x0038FA88). */
RwBool func_0038F518(RxPS2AllPipeData *ps2AllPipeData)
{
    SkyMaterialNodeData *matPvtData = (SkyMaterialNodeData *)ps2AllPipeData->matPvtData;
    SkyResEntryHeader *header = (SkyResEntryHeader *)(*ps2AllPipeData->cacheEntryRef + 1);
    RwUInt32 sizeOnVU = matPvtData->sizeOnVU;
    RwUInt32 batchesPerTag = header->batchesPerTag;
    RwInt32 totalVerts = header->numVerts, stripReverse;
    RwUInt128 *data = header->data, *lastTag;
    RwBool tagOpen;
    RwInt32 i;
    u_long tmp, tmp1;
    u_long128 ltmp;
    u_long128 nullQW;

    MAKE128(nullQW, 0, 0);
    if (ps2AllPipeData->meshHeader->flags & (rpMESHHEADERTRISTRIP | rpMESHHEADERPOLYLINE))
    {
        stripReverse = matPvtData->strip.stripReverse;
        totalVerts += stripReverse * (header->numBatches - 1);
    }
    else
    {
        stripReverse = matPvtData->list.stripReverse;
    }

    lastTag = data;
    tagOpen = FALSE;
    for (i = 0; i < header->numBatches; i++)
    {
        RwInt32 batchVerts;
        RwInt32 j;

        if (i < header->numBatches - 1)
            batchVerts = header->batchSize;
        else
            batchVerts = totalVerts - header->batchSize * (header->numBatches - 1);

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
                    tmp = (((numWords + 3) >> 2) | 0x30000000l) |
                          (((u_long)(RwUInt32)(i * (stride << 2) * (header->batchSize - stripReverse)) +
                            (u_long)(header->data + offset))
                           << 32);
                    tmp1 = (u_long)((matPvtData->clinfo[j].attrib & 0xFF004000) | 0x8000);
                    tmp1 |= header->fieldRec[j].vuoffset;
                    tmp1 = (u_long)((batchVerts + (((numWords + 3) & ~3) - numWords + (stride - 1)) / stride) << 16) |
                           tmp1;
                    tmp1 = (tmp1 << 32) | (sizeOnVU | 0x01000100l);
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
            RwUInt32 attrib = matPvtData->clinfo[j].attrib;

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
                            MAKE128(ltmp, (sizeOnVU | 0x01000100l) | (vif << 32), tmp);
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
                            MAKE128(ltmp, (sizeOnVU | 0x01000100l) | (vif << 32), tmp);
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
                            MAKE128(ltmp, (sizeOnVU | 0x01000100l) | (vif << 32), tmp);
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
                            MAKE128(ltmp, (sizeOnVU | 0x01000100l) | (vif << 32), tmp);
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
                            MAKE128(ltmp, (sizeOnVU | 0x01000100l) | (vif << 32), tmp);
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
                            MAKE128(ltmp, (sizeOnVU | 0x01000100l) | (vif << 32), tmp);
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
                        tmp1 = (u_long)((batchVerts * sizeOnVU) | (batchVerts << 16) | 0x68008000) << 32 | 0x01000404l;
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
                        tmp1 = (u_long)((batchVerts * sizeOnVU + batchVerts) | (batchVerts << 16) | 0x6A008000) << 32 |
                               0x01000404l;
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
