#include "PS2GSState.h"
#include "../Renderer/PostEffects.h"

#include <sys/types.h>
#include <eestruct.h>

#include <libgraph.h>

// RenderWare's PS2 driver keeps its double buffer (an sceGsDBuffDc, 0x008299A0) and, after it, the display registers it
// puts to the GS on each flip; the game reaches into both. Type and member names invented.
struct GsDisplayBuffer
{
    tGS_DISPFB2 dispfb;
    tGS_DISPLAY2 display;
};

struct GsDisplayState
{
    GsDisplayBuffer field[2];      // each field's DISPFB and DISPLAY
    sceGsDispEnv savedDisp[2];     // copies of the double buffer's display environments
    GsDisplayBuffer savedField[2]; // and of field
    void *chain[4];                // the DMA chains each flip sends
};

extern "C" sceGsDBuffDc D_008299A0;
extern "C" GsDisplayState D_00829CD0;

struct GallerySpritePacket;
void BuildGalleryDisplayPacket(GallerySpritePacket *packet, RwInt32);
extern "C" GallerySpritePacket D_0086A240;
extern "C" void SyncDCache(void *start, void *end);

struct Ps2VideoMode
{
    RwVideoMode raster;
    RwInt32 displayWidth;
};
extern "C" Ps2VideoMode *func_0035AB98();

// Called by RsRwInitialize once the engine has started (0x0039B770): turns both read circuits on with half alpha,
// offsets the second field's buffer by a line, widens the display for the 640 and 832 wide modes and keeps copies of
// it all. Not matched yet: the code is the original's but the first block's scheduling differs (109 differ,
// 2026-12-22; the chain pointers set in a loop, 137 as one chained assignment). The game keeps the ALP stores after
// the first field's loads and the second field's loads after them, as if the stores' alias object covered the whole
// double buffer; a byte pointer, a tGS_PMODE cast, an inline taking the environment or a loop over the two ALP stores
// don't change that (MWSIM_SCHED: every access an exact range). The game loads the first field's DISPLAY and DISPFB
// before the ALP stores to the same buffer (0x00511C84), so those copies come first here (155 differ the other way
// round). The game's chain stores go last to first from one reload of m_pDmaPkt (0x00511D08), as this loop's unrolled
// stores and a chained assignment both give. Every way of reaching the ALP bytes gives them an exact one-byte alias
// range (CONTRIBUTING.md); only a structure copy through a cast pointer is wider, and it copies through the FPU. The
// optimiser forced off (a scratch compiler) gives 93, but that leaves the loop a loop (450 instructions) and the
// chained assignment at 137, and the game shows no asm to turn it off (2026-12-22). The second field's loads do stay
// after the chain stores when those go through a local pointer (`void **chain = D_00829CD0.chain;` then a loop or a
// chained assignment: 54-55, everything after the first block the game's), but that pointer then stays in a register
// where the game's stores are absolute; through an inline accessor, a cast or one struct holding both buffers (as
// skygraphics.cpp's SkyFlipData) the stores are absolute and exact again (109) (2026-12-22). The scheduler's alias test
// (tools/mwsim/sched.py may_alias) has only the pointer's set as a wide object for these: a chain of its own
// (`extern void *D_00829D60[4]`), the chain written as an out-of-range index of the double buffer (an exact range at
// +0x3C0) and the copies through u_int or u_long casts stay exact; a store through `(GsDisplayState *)(&D_008299A0 +
// 1)` is a set and keeps a base register, like the local pointer; with the pointer and m_pDmaPkt read once into a
// local first it's 45, the reloads gone. The order of the first block's statements doesn't give it either (all 192
// orders of its four groups, 109 at best), nor memcpy, which stays a call (2026-12-22). A pointer stepped over the
// chain (`for (void **p = chain; p != chain + 4; p++)`, `*p++` in the loop) or a byte offset from the structure is a
// set too and keeps its base register (54-55); a do-while isn't unrolled (93); with both buffers in one structure
// every access is still an exact range of it (2026-12-22). The scheduler's alias objects (build/mwk/aliasdump.py in
// the mw-b worktree prints them from the MWSIM_SCHED dump) show the game's chain as stores with a set alias (every
// object) and absolute addresses, from one read of m_pDmaPkt: `((void **)0x00829D60)[3] = ... [0] = m_pDmaPkt;` (a
// literal address is a set and stays `lui $at`) gives everything from the chain on the game's code, 415 of 446 words
// in place, 31 left in the first block's ALP stores and one register. Every symbolic form that is a set (a pointer, an
// inline's pointer parameter, an integer cast, a strength-reduced `[i + 36]`) works out its `la` once into a base
// register, and every direct or copy-propagated form is an exact range (2026-12-22). The alias test (0x4bab70) knows
// three kinds only: one object, a range of a location, and a set, and a set always holds every object (a pointer, a
// variable index, a strength-reduced copy, a structure copy, a literal address), so no symbolic access is both
// untracked and absolute; the replay's graph is the compiler's for this block (--sched-replay). The other ordering
// source is volatile: an access to an object declared volatile gets flag 0x80 (kept in order with the other 0x80
// ones), loads and stores alike, while a volatile cast only flags loads. With the double buffer declared volatile
// (its copies through const_cast) the first block takes the game's ALP-after-loads order, but every later
// read-modify-write is reloaded and kept in order too (333 differ), where the game's aren't (2026-12-22). Only an
// object declared volatile flags its stores: volatile members (`volatile tGS_PMODE pmode`, `void *volatile
// chain[4]`), volatile casts of the object or a member, const_cast or an inline's volatile pointer parameter leave
// stores unflagged (109), and a cast flags only plain reads, not a bitfield's read-modify-write. The SDK's sceGsDispEnv
// has no volatile in it. The game's DH updates read the DISPLAY word once for both the value and the merge
// (0x00511D54), where a volatile object reads it twice, so the double buffer wasn't volatile there (2026-12-22). Nor is
// it a flag: -O3,p, -strict on, -relax_pointers, -ansi strict, -opt nointrinsics and the cpp_extensions pragma give the
// same code, -O4 without p loses SetDisplayOffset, and each opt_* pragma the compiler knows (opt_pointer_analysis, its
// modes, opt_decomposeaggregates, opt_scalarize*, opt_serializeassignments, ...) on or off leaves it at 109 or worse;
// 3.0b22 to 3.0b52 compile it the same, the 3.0.1 and 3.0.3 builds lose the matched ones (2026-12-22). Name unknown
extern "C" void func_00511C40()
{
    BuildGalleryDisplayPacket(&D_0086A240, 21);

    D_00829CD0.field[0].display = D_008299A0.disp[0].display;
    D_00829CD0.field[0].dispfb = D_008299A0.disp[0].dispfb;
    D_008299A0.disp[0].pmode.ALP = 0x80;
    D_008299A0.disp[1].pmode.ALP = 0x80;
    CPostEffects::m_pDmaPkt = reinterpret_cast<RwUInt128 *>(&D_0086A240);
    for (RwInt32 i = 0; i < 4; i++)
        D_00829CD0.chain[i] = CPostEffects::m_pDmaPkt;
    D_00829CD0.field[1].display = D_008299A0.disp[1].display;
    D_00829CD0.field[1].dispfb = D_008299A0.disp[1].dispfb;

    D_008299A0.disp[0].dispfb.DBY = 1;
    D_008299A0.disp[0].display.DH = D_008299A0.disp[0].display.DH - 1;
    D_008299A0.disp[0].pmode.EN1 = 1;
    D_008299A0.disp[0].pmode.EN2 = 1;
    D_008299A0.disp[1].dispfb.DBY = 1;
    D_008299A0.disp[1].display.DH = D_008299A0.disp[1].display.DH - 1;
    D_008299A0.disp[1].pmode.EN1 = 1;
    D_008299A0.disp[1].pmode.EN2 = 1;

    Ps2VideoMode *mode = func_0035AB98();
    if (mode->displayWidth == 832)
    {
        RwInt32 width = mode->displayWidth * 3 - 1;
        RwInt32 x = 3196 - (width + 1);
        D_008299A0.disp[0].display.MAGH = 2;
        D_008299A0.disp[0].display.DW = width;
        D_008299A0.disp[0].display.DX = x;
        D_008299A0.disp[1].display.MAGH = 2;
        D_008299A0.disp[1].display.DW = width;
        D_008299A0.disp[1].display.DX = x;
        D_00829CD0.field[0].display.MAGH = 2;
        D_00829CD0.field[0].display.DW = width;
        D_00829CD0.field[0].display.DX = x;
        D_00829CD0.field[1].display.MAGH = 2;
        D_00829CD0.field[1].display.DW = width;
        D_00829CD0.field[1].display.DX = x;
    }
    if (mode->displayWidth == 640)
    {
        RwInt32 width = mode->displayWidth * 4 - 1;
        RwInt32 x = 3196 - (width + 1);
        D_008299A0.disp[0].display.MAGH = 3;
        D_008299A0.disp[0].display.DW = width;
        D_008299A0.disp[0].display.DX = x;
        D_008299A0.disp[1].display.MAGH = 3;
        D_008299A0.disp[1].display.DW = width;
        D_008299A0.disp[1].display.DX = x;
        D_00829CD0.field[0].display.MAGH = 3;
        D_00829CD0.field[0].display.DW = width;
        D_00829CD0.field[0].display.DX = x;
        D_00829CD0.field[1].display.MAGH = 3;
        D_00829CD0.field[1].display.DW = width;
        D_00829CD0.field[1].display.DX = x;
    }

    D_00829CD0.savedDisp[0] = D_008299A0.disp[0];
    D_00829CD0.savedDisp[1] = D_008299A0.disp[1];
    D_00829CD0.savedField[0] = D_00829CD0.field[0];
    D_00829CD0.savedField[1] = D_00829CD0.field[1];
    // flushed through the next 128-byte cache line, as BuildGalleryDisplayPacket does
    const RwUInt32 endAddress = reinterpret_cast<RwUInt32>(&D_00829CD0 + 1);
    SyncDCache(&D_008299A0, reinterpret_cast<void *>(endAddress + 127));

    CPostEffects::m_defScreenXPosn = D_008299A0.disp[0].display.DX;
    CPostEffects::m_defScreenYPosn = D_008299A0.disp[0].display.DY;
}

void SetDisplayOffset(RwInt32 x, RwInt32 y)
{
    const RwInt32 adjustedX = x + CPostEffects::m_defScreenXPosn;
    RwInt32 adjustedY;
    if (adjustedX < 0 || (adjustedY = y + CPostEffects::m_defScreenYPosn) < 0)
        return;

    D_008299A0.disp[1].display.DX = adjustedX;
    D_008299A0.disp[0].display.DX = adjustedX;
    D_00829CD0.savedDisp[1].display.DX = adjustedX;
    D_00829CD0.savedDisp[0].display.DX = adjustedX;
    D_00829CD0.field[0].display.DX = adjustedX;
    D_00829CD0.field[1].display.DX = adjustedX;
    D_00829CD0.savedField[0].display.DX = adjustedX;
    D_00829CD0.savedField[1].display.DX = adjustedX;

    D_008299A0.disp[1].display.DY = adjustedY;
    D_008299A0.disp[0].display.DY = adjustedY;
    D_00829CD0.savedDisp[1].display.DY = adjustedY;
    D_00829CD0.savedDisp[0].display.DY = adjustedY;
    D_00829CD0.field[0].display.DY = adjustedY;
    D_00829CD0.field[1].display.DY = adjustedY;
    D_00829CD0.savedField[0].display.DY = adjustedY;
    D_00829CD0.savedField[1].display.DY = adjustedY;
}

extern "C" RwRaster *RpSkyGetDisplayBufferRaster();
extern "C" RwInt32 func_0051C3C0(RwRaster *pRaster, RwInt32 *pBufferWidth, RwInt32 *pPixelFormat);
extern "C" void SyncDCache(void *start, void *end);
extern "C" RwInt64 D_00667A20; // GS ZBUF_1 shadow.
extern long D_00667A38;         // GS XYOFFSET_1 shadow.
RwRaster *GetGalleryRaster();

struct GallerySpritePacket
{
    RwUInt128 dmaTag;
    RwUInt128 gifTag;
    RwUInt128 frame;
    RwUInt128 xyOffset;
    RwUInt128 scissor;
    RwUInt128 test;
    RwUInt128 zWriteDisable;
    RwUInt128 ditherEnable;
    RwUInt128 clamp;
    RwUInt128 tex0;
    RwUInt128 tex1;
    RwUInt128 prim;
    RwUInt128 rgbaq;
    RwUInt128 uv0;
    RwUInt128 xyz0;
    RwUInt128 uv1;
    RwUInt128 xyz1;
    RwUInt128 restoreXYOffset;
    RwUInt128 restoreFrame;
    RwUInt128 zWriteEnable;
    RwUInt128 ditherDisable;
};

static inline RwUInt128 PackGalleryRegister(RwUInt64 address, RwUInt64 value)
{
    RwUInt128 packed;
    // TODO(#964) Uses the shared MAKE128 quadword packing primitive.
    MAKE128(packed, address, value);
    return packed;
}

// Inferred name. The display setup at 0x00511C74 passes the fixed packet capacity, 21 quadwords.
void BuildGalleryDisplayPacket(GallerySpritePacket *packet, RwInt32)
{
    RwRaster *galleryRaster = GetGalleryRaster();
    RwRaster *displayRaster = RpSkyGetDisplayBufferRaster();
    RwInt32 galleryWidth, galleryFormat, displayWidth, displayFormat;
    const RwUInt32 galleryBasePointer = func_0051C3C0(galleryRaster, &galleryWidth, &galleryFormat);
    const RwUInt32 displayBasePointer = func_0051C3C0(displayRaster, &displayWidth, &displayFormat);

    const RwInt32 numRegisters = 19;
    const RwInt64 zWriteMask = RwInt64(1) << 32;
    const RwUInt32 dmaEnd = 7u << 28;
    packet->dmaTag = PackGalleryRegister(0, dmaEnd | (numRegisters + 1));
    packet->gifTag = PackGalleryRegister(SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(numRegisters, 1, 0, 0, SCE_GIF_PACKED, 1));
    packet->frame = PackGalleryRegister(SCE_GS_FRAME_1, SCE_GS_SET_FRAME(displayBasePointer, displayWidth >> 6, displayFormat, 0));
    packet->xyOffset = PackGalleryRegister(SCE_GS_XYOFFSET_1, SCE_GS_SET_XYOFFSET(0, 0));
    packet->scissor = PackGalleryRegister(SCE_GS_SCISSOR_1, SCE_GS_SET_SCISSOR(0, 0x7FFF, 0, 0x7FFF));
    packet->test = PackGalleryRegister(SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    packet->zWriteDisable = PackGalleryRegister(SCE_GS_ZBUF_1, D_00667A20 | zWriteMask);
    packet->ditherEnable = PackGalleryRegister(SCE_GS_DTHE, SCE_GS_SET_DTHE(1));
    packet->clamp = PackGalleryRegister(SCE_GS_CLAMP_1, SCE_GS_SET_CLAMP(2, 2, 0, 639, 0, 447));
    packet->tex0 = PackGalleryRegister(
        SCE_GS_TEX0_1, SCE_GS_SET_TEX0(galleryBasePointer, galleryWidth >> 6, galleryFormat, 10, 10, 0, 1, 0, 0, 0, 0, 0));
    packet->tex1 = PackGalleryRegister(SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0));
    packet->prim = PackGalleryRegister(SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));
    packet->rgbaq = PackGalleryRegister(SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(128, 128, 128, 128, 0));
    packet->uv0 = PackGalleryRegister(SCE_GS_UV, SCE_GS_SET_UV(0, 0));
    packet->xyz0 = PackGalleryRegister(SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
    packet->uv1 = PackGalleryRegister(SCE_GS_UV, SCE_GS_SET_UV(640 * 16, 447 * 16));
    packet->xyz1 = PackGalleryRegister(SCE_GS_XYZ2, SCE_GS_SET_XYZ(640 * 16, 512 * 16, 0));
    packet->restoreXYOffset = PackGalleryRegister(SCE_GS_XYOFFSET_1, D_00667A38);
    const RwUInt32 galleryFrame = galleryBasePointer | ((galleryFormat << 24) | ((galleryWidth >> 6) << 16));
    packet->restoreFrame = PackGalleryRegister(SCE_GS_FRAME_1, galleryFrame);
    packet->zWriteEnable = PackGalleryRegister(SCE_GS_ZBUF_1, D_00667A20 & ~zWriteMask);
    packet->ditherDisable = PackGalleryRegister(SCE_GS_DTHE, SCE_GS_SET_DTHE(0));

    // The retail flush extends through the next 128-byte cache line (0x00512748).
    const RwUInt32 endAddress = reinterpret_cast<RwUInt32>(packet + 1);
    SyncDCache(packet, reinterpret_cast<void *>(endAddress + 127));
}
