#ifndef RW_SKY2_PS2ALLBRIDGE_H
#define RW_SKY2_PS2ALLBRIDGE_H

/* The PS2All material bridge's statements, nodePS2All.h's RpMeshPS2All*Macro: matinstance.c has each as a function
 * (the game's bridges call those), ps2allatomic.c's default bridge uses them in place. A unit including this defines
 * RxPS2AllPipeData, SkyMaterialNodeData (vuDataSize, vifPrograms) and SkyResEntryHeader (refCnt, clrCnt, data) first. */

#include <rpworld.h>
#include <eetypes.h>
#include <eekernel.h>

#ifndef MAKE128
#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))
#endif

extern RwUInt128 *_rwDMAPktPtr;
extern RwBool skyAlphaTex;
extern RwBool skyVertexAlpha;
extern RwRaster *skyTextureRaster;
extern u_long skyPrim_State;
extern u_long skyTest_1;
extern u_long skyTex1_1; /* TEX1_1 */
extern u_long skyClamp_1;
extern RwUInt128 gifTag128; /* the GIF tag's shadow, PRIM in bits 47-57 */
extern RwBool skyTSClipperMode;
extern RwBool skyTLClipperMode;
extern RwUInt128 skyClipVect1;
extern RwUInt128 skyClipVect2;
extern RwUInt128 skyCClipVect1;
extern RwUInt128 skyCClipVect2;
extern RwInt32 skyCullMode;
extern RwUInt32 skyUserSwitch1;
extern RwUInt32 skyUserSwitch2;
extern const void *skyUploadedCode;

extern RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwUInt32 count);
extern void _rwDMAAddPURef(void *ref);
extern void skyTexCachePrefetchRaster(RwRaster *raster);
extern RwBool skyTexCacheAccessRaster(RwRaster *raster, RwBool wait);

/* eekernel.h maps DI and EI onto the kernel's DIntr and EIntr calls; the driver inlines DI's loop and EI */
#undef DI
#undef EI
#define EI() __asm__ volatile("ei")
/* DI() is the SDK sample _DIntr's loop (rtlibs/ee/sample/.../misc_inl.c) without its Status pre-test, using one
 * variable for the mask and then for Status. The mask and the asm's unused output are then a single pseudo with two
 * sets and two deaths, so global-alloc allocates it, and it takes the dying input's $v0 for the output as well. The
 * earlyclobber clash makes reload put Status in a spill register, $v1 (0x00392D90, 0x0038E5A0). That also makes $v1 one of the
 * function's spill registers, and the default bridge's second zero quadword takes it (0x00392C60). ee-as adds the
 * short loop's nop and the delay slot's. TODO(#1488): the form is inferred from the registers; the SDK's own text
 * keeps the mask in a const of its own and tests `bne $0, %0`. */
#define DI()                                                                                                           \
    do                                                                                                                 \
    {                                                                                                                  \
        u_int _stat = 0x00010000;                                                                                      \
                                                                                                                       \
        __asm__ volatile(".p2align 3\n0:\n\tdi\n\tsync.p\n\tmfc0 %0, $12\n\tand %0, %0, %1\n\tbnez %0, 0b"               \
                         : "=&r"(_stat)                                                                                \
                         : "r"(_stat));                                                                                \
    } while (0)

#define ADD_TO_PKT(_q) MACRO_START { *_rwDMAPktPtr++ = (_q); } MACRO_STOP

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

/* The texture filter mode's TEX1_1 bits (matinstance.c's _rpMeshPS2AllTex1FilterSetup, the game's bridges call it), static here so
 * the units that use RpMeshPS2AllSyncTextureUploadMacro inline it */
static inline void SkyTex1FilterSetup(RwTextureFilterMode filtering)
{
    u_long tex1 = skyTex1_1 & ~0x1E0L;

    SkyTex1FilterBits(tex1, filtering);
    skyTex1_1 = tex1;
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
            tmp = skyTex1_1;                                                                                            \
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

/* RpMeshPS2AllSyncTextureUpload: the texture's raster in the cache and the GS texture state that goes with it; the
 * filter bits' function is inlined where it's visible (matinstance.c's 0x0038DF4C-0x0038DFA0, the default bridge's
 * 0x00392800-0x00392854) */
#define RpMeshPS2AllSyncTextureUploadMacro(_p2apd)                                                                     \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        RwTexture *texture = (_p2apd)->texture;                                                                        \
        RwRaster *raster = NULL;                                                                                       \
                                                                                                                       \
        if (texture)                                                                                                   \
            raster = texture->raster;                                                                                  \
                                                                                                                       \
        skyAlphaTex = FALSE;                                                                                           \
        if (raster)                                                                                                    \
        {                                                                                                              \
            RwUInt32 format = raster->cFormat & (rwRASTERFORMATPIXELFORMATMASK >> 8);                                  \
                                                                                                                       \
            skyAlphaTex = (format == (rwRASTERFORMAT1555 >> 8)) | (format == (rwRASTERFORMAT8888 >> 8));               \
        }                                                                                                              \
                                                                                                                       \
        if (raster != skyTextureRaster)                                                                                \
        {                                                                                                              \
            if (raster)                                                                                                \
            {                                                                                                          \
                skyPrim_State |= 0x10;                                                                                 \
                skyTexCacheAccessRaster(raster, FALSE);                                                                \
            }                                                                                                          \
            else                                                                                                       \
            {                                                                                                          \
                skyPrim_State &= ~0x10;                                                                                \
            }                                                                                                          \
            skyTextureRaster = raster;                                                                                 \
                                                                                                                       \
            if (texture)                                                                                               \
            {                                                                                                          \
                SkyTex1FilterSetup(RwTextureGetFilterMode(texture));                                                   \
                skyClamp_1 = 0;                                                                                        \
                if (RwTextureGetAddressingU(texture) == rwTEXTUREADDRESSCLAMP)                                         \
                    skyClamp_1 = 1;                                                                                    \
                if (RwTextureGetAddressingV(texture) == rwTEXTUREADDRESSCLAMP)                                         \
                    skyClamp_1 |= 4;                                                                                   \
            }                                                                                                          \
        }                                                                                                              \
                                                                                                                       \
        if (skyAlphaTex)                                                                                               \
            skyTest_1 |= 1;                                                                                            \
        else                                                                                                           \
            skyTest_1 &= ~1;                                                                                           \
    }                                                                                                                  \
    MACRO_STOP

/* RpMeshPS2AllGIFTagUpload */
#define RpMeshPS2AllGIFTagUploadMacro(_p2apd)                                                                          \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        u_long tmp;                                                                                                    \
        RwUInt128 ltmp;                                                                                                \
        RwUInt32 prim;                                                                                                 \
                                                                                                                       \
        tmp = ((u_long)0x6C0103FA << 32) | 0x01000404;                                                                 \
        MAKE128(ltmp, tmp, 0L);                                                                                        \
        ADD_TO_PKT(ltmp);                                                                                              \
                                                                                                                       \
        skyVertexAlpha = (_p2apd)->matCol.alpha != 255;                                                                \
        if (skyVertexAlpha | skyAlphaTex)                                                                              \
            skyPrim_State |= 0x40;                                                                                     \
        else                                                                                                           \
            skyPrim_State &= ~0x40;                                                                                    \
                                                                                                                       \
        prim = (RwUInt32)skyPrim_State | (_p2apd)->primType;                                                           \
        tmp = ((u_long *)&gifTag128)[0] & ~((u_long)0x7FF << 47);                                                      \
        tmp |= (u_long)(prim & 0x7FF) << 47;                                                                           \
        MAKE128(ltmp, ((u_long *)&gifTag128)[1], tmp);                                                                 \
        gifTag128 = ltmp;                                                                                              \
        ADD_TO_PKT(ltmp);                                                                                              \
    }                                                                                                                  \
    MACRO_STOP

/* RpMeshPS2AllClipInfoUpload */
#define RpMeshPS2AllClipInfoUploadMacro(_p2apd)                                                                        \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        u_long tmp, tmp1;                                                                                              \
        RwUInt128 ltmp;                                                                                                \
        RwUInt32 transType = (_p2apd)->transType & 7;                                                                  \
                                                                                                                       \
        tmp = ((u_long)0x6C0303FD << 32) | 0x01000404;                                                                 \
        MAKE128(ltmp, tmp, 0L);                                                                                        \
        ADD_TO_PKT(ltmp);                                                                                              \
        if ((skyTSClipperMode && !(transType & 4)) || (skyTLClipperMode && (transType & 4)))                           \
        {                                                                                                              \
            transType |= 8;                                                                                            \
            ADD_TO_PKT(skyCClipVect1);                                                                                 \
            ADD_TO_PKT(skyCClipVect2);                                                                                 \
        }                                                                                                              \
        else                                                                                                           \
        {                                                                                                              \
            ADD_TO_PKT(skyClipVect1);                                                                                  \
            ADD_TO_PKT(skyClipVect2);                                                                                  \
        }                                                                                                              \
        skyUserSwitch1 = 0;                                                                                            \
        if (skyCullMode == 3)                                                                                          \
            skyUserSwitch1 = 0x20;                                                                                     \
        tmp = ((u_long)skyUserSwitch2 << 32) | skyUserSwitch1;                                                         \
        tmp1 = transType;                                                                                              \
        MAKE128(ltmp, tmp, tmp1);                                                                                      \
        ADD_TO_PKT(ltmp);                                                                                              \
    }                                                                                                                  \
    MACRO_STOP

/* RpMeshPS2AllAsyncTextureUpload */
#define RpMeshPS2AllAsyncTextureUploadMacro(_p2apd)                                                                    \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        if ((_p2apd)->texture)                                                                                         \
            skyTexCachePrefetchRaster((_p2apd)->texture->raster);                                                      \
    }                                                                                                                  \
    MACRO_STOP

/* RpMeshPS2AllMatColUpload */
#define RpMeshPS2AllMatColUploadMacro(_p2apd)                                                                          \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        RwUInt128 ltmp;                                                                                                \
        u_long tmp = ((u_long)0x6C0103FB << 32) | 0x01000404;                                                          \
        RwReal colScale;                                                                                               \
                                                                                                                       \
        MAKE128(ltmp, tmp, 0L);                                                                                        \
        ADD_TO_PKT(ltmp);                                                                                              \
                                                                                                                       \
        if (skyPrim_State & 0x10)                                                                                      \
            colScale = 128.1f / (255.0f * 255.0f);                                                                     \
        else                                                                                                           \
            colScale = 1.0f / 255.0f;                                                                                  \
        SkyUploadMatColour(&(_p2apd)->matCol, colScale);                                                               \
    }                                                                                                                  \
    MACRO_STOP

/* RpMeshPS2AllSurfPropsUpload: the tag, then the upload as a statement of its own */
#define RpMeshPS2AllSurfPropsUploadMacro(_p2apd)                                                                       \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        MACRO_START                                                                                                    \
        {                                                                                                              \
            RwUInt128 ltmp;                                                                                            \
            u_long tmp = ((u_long)0x6C0103FC << 32) | 0x01000404;                                                      \
                                                                                                                       \
            MAKE128(ltmp, tmp, 0L);                                                                                    \
            ADD_TO_PKT(ltmp);                                                                                          \
        }                                                                                                              \
        MACRO_STOP;                                                                                                    \
        SkyUploadSurfaceProperties((_p2apd)->surfProps, (_p2apd)->spExtra);                                            \
    }                                                                                                                  \
    MACRO_STOP

/* RpMeshPS2AllVU1CodeIndexSetup: fogging, and the culling or clipping of the transform type */
#define RpMeshPS2AllVU1CodeIndexSetupMacro(_p2apd)                                                                     \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        (_p2apd)->vu1CodeIndex = (((_p2apd)->transType & 0x10) >> 2) |                                                 \
                                       (((_p2apd)->transType & 0x08) >> 2) |                                           \
                                       (((_p2apd)->transType & 0x20) >> 5);                                            \
    }                                                                                                                  \
    MACRO_STOP

/* RpMeshPS2AllVU1CodeUpload */
#define RpMeshPS2AllVU1CodeUploadMacro(_p2apd)                                                                         \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        const void *code = ((SkyMaterialNodeData *)(_p2apd)->matPvtData)->vifPrograms[(_p2apd)->vu1CodeIndex];         \
                                                                                                                       \
        if (skyUploadedCode != code)                                                                                   \
        {                                                                                                              \
            RwUInt128 ltmp;                                                                                            \
            u_long tmp = ((u_long)(RwUInt32)code << 32) | 0x50000000;                                                  \
                                                                                                                       \
            MAKE128(ltmp, 0L, tmp);                                                                                    \
            ADD_TO_PKT(ltmp);                                                                                          \
            skyUploadedCode = code;                                                                                    \
        }                                                                                                              \
    }                                                                                                                  \
    MACRO_STOP

/* RpMeshPS2AllEndVIFUploads: the instance data's DMA reference, then the reference counts */
#define RpMeshPS2AllEndVIFUploadsMacro(_p2apd)                                                                         \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        RwResEntry *resEntry = *(_p2apd)->cacheEntryRef;                                                               \
        SkyResEntryHeader *header = (SkyResEntryHeader *)(resEntry + 1);                                               \
        RwUInt128 ltmp;                                                                                                \
        u_long tmp, tmp1;                                                                                              \
                                                                                                                       \
        tmp = ((u_long)(RwUInt32)header->data << 32) | 0x50000000;                                                     \
        tmp1 = (((u_long)((SkyMaterialNodeData *)(_p2apd)->matPvtData)->vuDataSize | 0x02000000) << 32) |              \
               0x03000000;                                                                                             \
        MAKE128(ltmp, tmp1, tmp);                                                                                      \
        ADD_TO_PKT(ltmp);                                                                                              \
                                                                                                                       \
        DI();                                                                                                          \
        ((SkyResEntryHeader *)(resEntry + 1))->refCnt++;                                                               \
        EI();                                                                                                          \
                                                                                                                       \
        header->clrCnt++;                                                                                              \
        if (header->clrCnt == 1)                                                                                       \
            _rwDMAAddPURef(header);                                                                                     \
    }                                                                                                                  \
    MACRO_STOP

/* RpMeshPS2AllStartVIFUploads */
#define RpMeshPS2AllStartVIFUploadsMacro(_numInitialQW, _numExtraQW)                                                   \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        /* opening the packet is a statement of its own: the game sets the count up before the call (0x0038E338) */    \
        MACRO_START                                                                                                    \
        {                                                                                                              \
            _rwDMAOpenVIFPkt(0, (_numExtraQW) + (_numInitialQW) + 2);                                                     \
        }                                                                                                              \
        MACRO_STOP;                                                                                                    \
        if ((_numInitialQW))                                                                                           \
        {                                                                                                              \
            RwUInt128 ltmp;                                                                                            \
            u_long tmp = (1 << 28) | (u_long)(_numInitialQW);                                                          \
                                                                                                                       \
            MAKE128(ltmp, 0L, tmp);                                                                                    \
            ADD_TO_PKT(ltmp);                                                                                          \
        }                                                                                                              \
    }                                                                                                                  \
    MACRO_STOP

#endif
