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

extern RwUInt128 *D_0066C270;
extern RwBool skyAlphaTex;
extern RwBool D_0066C318;
extern RwRaster *D_0066C310;
extern u_long skyPrim_State;
extern u_long skyTest_1;
extern u_long D_00667A50; /* TEX1_1 */
extern u_long skyClamp_1;
extern RwUInt128 D_00600F90; /* the GIF tag's shadow, PRIM in bits 47-57 */
extern RwBool D_00667AD0;
extern RwBool D_00667AD4;
extern RwUInt128 D_00601010;
extern RwUInt128 D_00601020;
extern RwUInt128 D_00601030;
extern RwUInt128 D_00601040;
extern RwInt32 D_0066C31C;
extern RwUInt32 D_00667AC8;
extern RwUInt32 D_00667ACC;
extern const void *D_00667AC4;

extern RwBool func_0034E968(RwUInt32 flags, RwUInt32 count);
extern void func_0034FA68(void *ref);
extern void func_003695B0(RwRaster *raster);
extern RwBool func_003689C8(RwRaster *raster, RwBool wait);

/* eekernel.h maps DI and EI onto the kernel's DIntr and EIntr calls; the driver inlines DI's loop and EI */
#undef DI
#undef EI
#define EI() __asm__ volatile("ei")
/* TODO(#1424, #1488) DI() as one asm loop that reads Status into $v1 without telling the compiler (badma.c's): the
 * end of the VIF uploads has it as badma.c's func_0034F9F0 does (0x0038E598-0x0038E5B0) */
#define DI()                                                                                                           \
    do                                                                                                                 \
    {                                                                                                                  \
        __asm__ volatile(".set push\n\t.set noreorder\n"                                                               \
                         "1:\n\tdi\n\tsync.p\n\tmfc0 $3, $12\n\tand $3, $3, %0\n\tnop\n\tbnez $3, 1b\n\tnop\n"          \
                         ".set pop"                                                                                    \
                         :                                                                                             \
                         : "r"(0x00010000));                                                                           \
    } while (0)

#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))
#define ADD_TO_PKT(_q) MACRO_START { *D_0066C270++ = (_q); } MACRO_STOP

/* The material colour and surface properties uploads (the bridges' own functions at 0x0038E648 and 0x0038E6C0): each
 * scales four floats and packs them into a quadword, red or ambient in its lowest word, through the EE's mfc1, pexew
 * and ppacw. Those are MMI instructions ee-gcc never emits from C, so RenderWare wrote the uploads in asm, the scaling
 * with them: the products go to registers of their own, never an input's (0x003946A0-0x003946C8 and
 * 0x00394718-0x0039473C here, 0x0038E67C-0x0038E6A4 and 0x0038E6D0-0x0038E6F4 there). */
#define SkyUploadMatColour(_col, _scale)                                                                               \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        RwReal _red = (RwReal)(_col)->red;                                                                             \
        RwReal _green = (RwReal)(_col)->green;                                                                         \
        RwReal _blue = (RwReal)(_col)->blue;                                                                           \
        RwReal _alpha = (RwReal)(_col)->alpha;                                                                         \
        RwUInt128 _colour, _rg;                                                                                        \
        RwReal _t0, _t1;                                                                                               \
                                                                                                                       \
        __asm__ volatile("mul.s %2, %4, %5\n\tmul.s %3, %6, %7\n\tmfc1 %0, %2\n\tmfc1 %1, %3\n\t"                     \
                         "pexew %0, %0\n\tpexew %1, %1\n\t"                                                            \
                         "mul.s %2, %8, %7\n\tmul.s %3, %9, %7\n\tmfc1 %0, %2\n\tmfc1 %1, %3\n\tppacw %0, %0, %1"       \
                         : "=&r"(_colour), "=&r"(_rg), "=&f"(_t0), "=&f"(_t1)                                          \
                         : "f"(_alpha), "f"(128.1f / (255.0f * 255.0f)), "f"(_green), "f"(_scale), "f"(_blue),        \
                           "f"(_red));                                                                                 \
        ADD_TO_PKT(_colour);                                                                                           \
    }                                                                                                                  \
    MACRO_STOP

#define SkyUploadSurfaceProperties(_surfProps, _extra)                                                                 \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        RwReal _ambient = (_surfProps)->ambient;                                                                       \
        RwReal _specular = (_surfProps)->specular;                                                                     \
        RwReal _diffuse = (_surfProps)->diffuse;                                                                       \
        RwReal _spExtra = (_extra);                                                                                     \
        RwUInt128 _props, _as;                                                                                         \
        RwReal _t0, _t1;                                                                                               \
                                                                                                                       \
        __asm__ volatile("mul.s %3, %4, %5\n\tmfc1 %0, %6\n\tmfc1 %1, %3\n\tpexew %0, %0\n\tpexew %1, %1\n\t"        \
                         "mul.s %2, %7, %5\n\tmul.s %3, %8, %5\n\tmfc1 %0, %2\n\tmfc1 %1, %3\n\tppacw %0, %0, %1"       \
                         : "=&r"(_props), "=&r"(_as), "=&f"(_t0), "=&f"(_t1)                                           \
                         : "f"(_specular), "f"(255.00001f), "f"(_spExtra), "f"(_diffuse), "f"(_ambient));              \
        ADD_TO_PKT(_props);                                                                                            \
    }                                                                                                                  \
    MACRO_STOP

void func_0038E5F0(RwTextureFilterMode filtering);
void func_0038E648(const RwRGBA *colour, RwReal scale);
void func_0038E6C0(const RwSurfaceProperties *surfProps, RwReal extra);

/* The GS TEX1_1 filter bits (MMAG, MMIN) for a texture's filter mode, in asm: the game tests the modes from 6 down to
 * 2 with `ori $at, $zero, n; beql $at, $a0`, the assembler's expansion of a branch on an immediate, which ee-gcc never
 * emits (it loads a constant into a register of its own; GNU as expands `beql %1, 6` to `addiu $at` and the operands the
 * other way round), each OR in the branch-likely's slot, then ORs 0 for the default and lands on a nop
 * (0x0038E5FC-0x0038E63C, inlined at 0x0038DF5C-0x0038DF9C), so the expansion is written out */
#define SkyTex1FilterBits(_tex1, _filtering)                                                                            \
    MACRO_START                                                                                                         \
    {                                                                                                                   \
        __asm__ volatile(".set push\n\t.set noreorder\n\t.set noat\n\t"                                                 \
                         "ori $1, $0, 6\n\tbeql $1, %1, 1f\n\tori %0, %0, 0x160\n\t" /* LINEARMIPLINEAR */              \
                         "ori $1, $0, 5\n\tbeql $1, %1, 1f\n\tori %0, %0, 0xC0\n\t"  /* LINEARMIPNEAREST */             \
                         "ori $1, $0, 4\n\tbeql $1, %1, 1f\n\tori %0, %0, 0x120\n\t" /* MIPLINEAR */                    \
                         "ori $1, $0, 3\n\tbeql $1, %1, 1f\n\tori %0, %0, 0x80\n\t"  /* MIPNEAREST */                   \
                         "ori $1, $0, 2\n\tbeql $1, %1, 1f\n\tori %0, %0, 0x60\n\t"  /* LINEAR */                       \
                         "ori %0, %0, 0x0\n"                                                                            \
                         "1:\n\tnop\n\t.set pop"                                                                        \
                         : "+r"(_tex1)                                                                                  \
                         : "r"(_filtering));                                                                            \
    }                                                                                                                   \
    MACRO_STOP

/* The texture filter mode's TEX1_1 bits */
void func_0038E5F0(RwTextureFilterMode filtering)
{
    u_long tex1 = D_00667A50 & ~0x1E0L;

    SkyTex1FilterBits(tex1, filtering);
    D_00667A50 = tex1;
}

/* RpMeshPS2AllSyncTextureUpload: the texture's raster in the cache and the GS texture state that goes with it. Name
 * from the macro the game's bridges use; func_0038E5F0 inlined (0x0038DF4C-0x0038DFA0). */
void func_0038DEB8(RxPS2AllPipeData *ps2AllPipeData)
{
    RwTexture *texture = ps2AllPipeData->texture;
    RwRaster *raster = NULL;

    if (texture)
        raster = texture->raster;

    skyAlphaTex = FALSE;
    if (raster)
    {
        RwUInt32 format = raster->cFormat & (rwRASTERFORMATPIXELFORMATMASK >> 8);

        skyAlphaTex = (format == (rwRASTERFORMAT1555 >> 8)) | (format == (rwRASTERFORMAT8888 >> 8));
    }

    if (raster != D_0066C310)
    {
        if (raster)
        {
            skyPrim_State |= 0x10;
            func_003689C8(raster, FALSE);
        }
        else
        {
            skyPrim_State &= ~0x10;
        }
        D_0066C310 = raster;

        if (texture)
        {
            func_0038E5F0(RwTextureGetFilterMode(texture));
            skyClamp_1 = 0;
            if (RwTextureGetAddressingU(texture) == rwTEXTUREADDRESSCLAMP)
                skyClamp_1 = 1;
            if (RwTextureGetAddressingV(texture) == rwTEXTUREADDRESSCLAMP)
                skyClamp_1 |= 4;
        }
    }

    if (skyAlphaTex)
        skyTest_1 |= 1;
    else
        skyTest_1 &= ~1;
}

/* RpMeshPS2AllGIFTagUpload */
void func_0038E018(RxPS2AllPipeData *ps2AllPipeData)
{
    MACRO_START
    {
        u_long tmp;
        RwUInt128 ltmp;
        RwUInt32 prim;

        tmp = ((u_long)0x6C0103FA << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);

        D_0066C318 = ps2AllPipeData->matCol.alpha != 255;
        if (D_0066C318 | skyAlphaTex)
            skyPrim_State |= 0x40;
        else
            skyPrim_State &= ~0x40;

        prim = (RwUInt32)skyPrim_State | ps2AllPipeData->primType;
        tmp = ((u_long *)&D_00600F90)[0] & ~((u_long)0x7FF << 47);
        tmp |= (u_long)(prim & 0x7FF) << 47;
        MAKE128(ltmp, ((u_long *)&D_00600F90)[1], tmp);
        D_00600F90 = ltmp;
        ADD_TO_PKT(ltmp);
    }
    MACRO_STOP;
}

/* RpMeshPS2AllClipInfoUpload */
void func_0038E0E8(RxPS2AllPipeData *ps2AllPipeData)
{
    u_long tmp, tmp1;
    RwUInt128 ltmp;
    RwUInt32 transType = ps2AllPipeData->transType & 7;

    tmp = ((u_long)0x6C0303FD << 32) | 0x01000404;
    MAKE128(ltmp, tmp, 0L);
    ADD_TO_PKT(ltmp);
    if ((D_00667AD0 && !(transType & 4)) || (D_00667AD4 && (transType & 4)))
    {
        transType |= 8;
        ADD_TO_PKT(D_00601030);
        ADD_TO_PKT(D_00601040);
    }
    else
    {
        ADD_TO_PKT(D_00601010);
        ADD_TO_PKT(D_00601020);
    }
    D_00667AC8 = 0;
    if (D_0066C31C == 3)
        D_00667AC8 = 0x20;
    tmp = ((u_long)D_00667ACC << 32) | D_00667AC8;
    tmp1 = transType;
    MAKE128(ltmp, tmp, tmp1);
    ADD_TO_PKT(ltmp);
}

/* RpMeshPS2AllTextureStateUpload, as a macro: the game shares the last upload's pcpyld and sq between the two arms
 * (0x0038E2E8), which gcc's cross-jumping does only for asm statements from one source line */
#define RpMeshPS2AllTextureStateUploadMacro(_p2apd)                                                                     \
    MACRO_START                                                                                                         \
    {                                                                                                                   \
        u_long tmp, tmp1;                                                                                               \
        RwUInt128 ltmp = 0;                                                                                             \
                                                                                                                        \
        if ((_p2apd)->texture)                                                                                          \
        {                                                                                                               \
            tmp1 = (u_long)0x50000004 << 32;                                                                            \
            MAKE128(ltmp, tmp1, 0L);                                                                                    \
            ADD_TO_PKT(ltmp);                                                                                           \
            tmp = ((u_long)0x10000000 << 32) | 0x8003;                                                                  \
            tmp1 = 0xE;                                                                                                 \
            MAKE128(ltmp, tmp1, tmp);                                                                                   \
            ADD_TO_PKT(ltmp);                                                                                           \
            tmp = skyTest_1;                                                                                            \
            tmp1 = 0x47;                                                                                                \
            MAKE128(ltmp, tmp1, tmp);                                                                                   \
            ADD_TO_PKT(ltmp);                                                                                           \
            tmp = D_00667A50;                                                                                           \
            tmp1 = 0x14;                                                                                                \
            MAKE128(ltmp, tmp1, tmp);                                                                                   \
            ADD_TO_PKT(ltmp);                                                                                           \
            tmp = skyClamp_1;                                                                                           \
            tmp1 = 0x8;                                                                                                 \
            MAKE128(ltmp, tmp1, tmp);                                                                                   \
            ADD_TO_PKT(ltmp);                                                                                           \
        }                                                                                                               \
        else                                                                                                            \
        {                                                                                                               \
            ADD_TO_PKT(ltmp);                                                                                           \
            ADD_TO_PKT(ltmp);                                                                                           \
            tmp1 = (u_long)0x50000002 << 32;                                                                            \
            MAKE128(ltmp, tmp1, 0L);                                                                                    \
            ADD_TO_PKT(ltmp);                                                                                           \
            tmp = ((u_long)0x10000000 << 32) | 0x8001;                                                                  \
            tmp1 = 0xE;                                                                                                 \
            MAKE128(ltmp, tmp1, tmp);                                                                                   \
            ADD_TO_PKT(ltmp);                                                                                           \
            tmp = skyTest_1;                                                                                            \
            tmp1 = 0x47;                                                                                                \
            MAKE128(ltmp, tmp1, tmp);                                                                                   \
            ADD_TO_PKT(ltmp);                                                                                           \
        }                                                                                                               \
    }                                                                                                                   \
    MACRO_STOP

void func_0038E1F8(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllTextureStateUploadMacro(ps2AllPipeData);
}

/* RpMeshPS2AllAsyncTextureUpload */
void func_0038E300(RxPS2AllPipeData *ps2AllPipeData)
{
    if (ps2AllPipeData->texture)
        func_003695B0(ps2AllPipeData->texture->raster);
}

/* RpMeshPS2AllStartVIFUploads */
void func_0038E328(RwUInt32 numInitialQW, RwUInt32 numExtraQW)
{
    /* opening the packet is a statement of its own: the game sets the count up before the call (0x0038E338) */
    MACRO_START
    {
        func_0034E968(0, numExtraQW + numInitialQW + 2);
    }
    MACRO_STOP;
    if (numInitialQW)
    {
        RwUInt128 ltmp;
        u_long tmp = (1 << 28) | (u_long)numInitialQW;

        MAKE128(ltmp, 0L, tmp);
        ADD_TO_PKT(ltmp);
    }
}

/* RpMeshPS2AllMatColUpload */
void func_0038E388(RxPS2AllPipeData *ps2AllPipeData)
{
    MACRO_START
    {
        RwUInt128 ltmp;
        u_long tmp = ((u_long)0x6C0103FB << 32) | 0x01000404;
        RwReal colScale;

        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);

        if (skyPrim_State & 0x10)
            colScale = 128.1f / (255.0f * 255.0f);
        else
            colScale = 1.0f / 255.0f;
        SkyUploadMatColour(&ps2AllPipeData->matCol, colScale);
    }
    MACRO_STOP;
}

/* RpMeshPS2AllSurfPropsUpload: the tag, then the upload as a statement of its own */
void func_0038E448(RxPS2AllPipeData *ps2AllPipeData)
{
    MACRO_START
    {
        RwUInt128 ltmp;
        u_long tmp = ((u_long)0x6C0103FC << 32) | 0x01000404;

        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
    }
    MACRO_STOP;
    SkyUploadSurfaceProperties(ps2AllPipeData->surfProps, ps2AllPipeData->spExtra);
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

/* RpMeshPS2AllVU1CodeIndexSetup: fogging, and the culling or clipping of the transform type */
void func_0038E4C8(RxPS2AllPipeData *ps2AllPipeData)
{
    ps2AllPipeData->vu1CodeIndex = ((ps2AllPipeData->transType & 0x10) >> 2) |
                                   ((ps2AllPipeData->transType & 0x08) >> 2) |
                                   ((ps2AllPipeData->transType & 0x20) >> 5);
}

/* RpMeshPS2AllVU1CodeUpload */
void func_0038E4F0(RxPS2AllPipeData *ps2AllPipeData)
{
    MACRO_START
    {
        const void *code = ((SkyMaterialNodeData *)ps2AllPipeData->matPvtData)->vifPrograms[ps2AllPipeData->vu1CodeIndex];

        if (D_00667AC4 != code)
        {
            RwUInt128 ltmp;
            u_long tmp = ((u_long)(RwUInt32)code << 32) | 0x50000000;

            MAKE128(ltmp, 0L, tmp);
            ADD_TO_PKT(ltmp);
            D_00667AC4 = code;
        }
    }
    MACRO_STOP;
}

/* RpMeshPS2AllEndVIFUploads: the instance data's DMA reference, then the reference counts */
void func_0038E540(RxPS2AllPipeData *ps2AllPipeData)
{
    MACRO_START
    {
        RwResEntry *resEntry = *ps2AllPipeData->cacheEntryRef;
        SkyResEntryHeader *header = (SkyResEntryHeader *)(resEntry + 1);
        RwUInt128 ltmp;
        u_long tmp, tmp1;

        tmp = ((u_long)(RwUInt32)header->data << 32) | 0x50000000;
        tmp1 = (((u_long)((SkyMaterialNodeData *)ps2AllPipeData->matPvtData)->vuDataSize | 0x02000000) << 32) |
               0x03000000;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);

        DI();
        ((SkyResEntryHeader *)(resEntry + 1))->refCnt++;
        EI();

        header->clrCnt++;
        if (header->clrCnt == 1)
            func_0034FA68(header);
    }
    MACRO_STOP;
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
