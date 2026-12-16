/* The Sky driver's device (basky.c: its RCS id is in .rodata at 0x0064E510). */
#include <rwcore.h>
#include <eetypes.h>
#include <eeregs.h>
#include <libgraph.h>
#include <libdma.h>

#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))
#define ADD_TO_PKT(_q) MACRO_START { *D_0066C270++ = (_q); } MACRO_STOP

extern RwUInt128 *D_0066C270;
extern RwBool func_0034E968(RwUInt32 flags, RwUInt32 count);

/* The render states only the Sky driver has (GetSkyRenderState at 0x0035AF68 reads them back); names inferred. */
enum SkyRenderState
{
    skyRENDERSTATEDITHER = 1,
    skyRENDERSTATEALPHABLEND,
    skyRENDERSTATEALPHATEST,
    skyRENDERSTATEFOGDISTANCE,
    skyRENDERSTATEMIPMAPLEVELS
};

extern RwBool D_0066C330;
extern RwUInt32 D_0066C334;
extern RwBool D_0066C360;
extern RwReal D_0066C364;
/* TODO(#1481) initialised .sdata: the GS ALPHA_1 and TEST_1 shadows and the mipmap level count */
extern u_long D_00667A58;
extern u_long skyTest_1;
extern RwInt32 D_00667A78;

/* Resets the VIFs, the GIF and VU0 and VU1, then the GS path and the DMA controller. Name invented. The VU resets are
 * written to VU0's FBRST control register with ctc2, which ee-gcc never emits (0x0034FE1C-0x0034FE34). */
void func_0034FDF0(void)
{
    u_int vu1;
    u_int vu0;

    *VIF1_FBRST = 1;
    *VIF0_FBRST = 1;
    *GIF_CTRL = 1;
    /* reset VU1, then VU0 */
    __asm__("cfc2.ni %0, $vi28" : "=r"(vu1));
    __asm__ volatile("ctc2.ni %0, $vi28" : : "r"(vu1 | 0x200));
    __asm__("cfc2.ni %0, $vi28" : "=r"(vu0));
    __asm__ volatile("ctc2.ni %0, $vi28" : : "r"(vu0 | 0x2));
    sceGsResetPath();
    sceDmaReset(1);
}

RwBool SetSkyRenderState(RwInt32 state, void *value)
{
    switch (state)
    {
    case skyRENDERSTATEDITHER:
        if (!D_0066C330)
            return FALSE;
        if (!func_0034E968(0x80000000, 2))
            return FALSE;
        MACRO_START
        {
            RwUInt128 ltmp;
            u_long dimx;

            MAKE128(ltmp, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1));
            ADD_TO_PKT(ltmp);
            if (!value)
            {
                D_0066C334 = 0;
                dimx = 0;
            }
            else if ((RwUInt32)value == 0x55555555)
            {
                D_0066C334 = 0x55555555;
                dimx = 0x1212303012123030L;
            }
            else
            {
                D_0066C334 = 1;
                dimx = 0x6071243571603524L;
            }
            MAKE128(ltmp, SCE_GS_DIMX, dimx);
            ADD_TO_PKT(ltmp);
        }
        MACRO_STOP;
        break;
    case skyRENDERSTATEALPHABLEND:
        if (!func_0034E968(0x80000000, 2))
            return FALSE;
        {
            RwUInt128 ltmp;

            MAKE128(ltmp, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1));
            ADD_TO_PKT(ltmp);
            D_00667A58 = ((RwUInt32)value & 0xFF) | ((u_long)((RwUInt32)value & 0xFF000000) << 8);
            MAKE128(ltmp, SCE_GS_ALPHA_1, D_00667A58);
            ADD_TO_PKT(ltmp);
        }
        break;
    case skyRENDERSTATEALPHATEST:
        if (!func_0034E968(0x80000000, 2))
            return FALSE;
        {
            RwUInt128 ltmp;

            MAKE128(ltmp, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1));
            ADD_TO_PKT(ltmp);
            skyTest_1 = (skyTest_1 & ~0xFFFFL) | ((RwUInt32)value & 0xFFFF);
            MAKE128(ltmp, SCE_GS_TEST_1, skyTest_1);
            ADD_TO_PKT(ltmp);
        }
        break;
    case skyRENDERSTATEFOGDISTANCE:
        D_0066C360 = FALSE;
        D_0066C364 = *(RwReal *)value;
        break;
    case skyRENDERSTATEMIPMAPLEVELS:
    {
        RwInt32 levels = *(RwInt32 *)value;

        if (levels < 1 || levels > 7)
            return FALSE;
        D_00667A78 = levels;
        break;
    }
    default:
        return FALSE;
    }

    return TRUE;
}
