#include <libipu.h>

void setD4ControlForIpuInit(int enabled);
/* TODO(#1065): Verify the SDK table declarations. Volatile reads preserve each FIFO load/store pair. */
extern const volatile u_long128 D_0089CCD0[];
extern const volatile u_long128 D_0089CD20[];

static inline void waitForIpu(void)
{
    while (sceIpuIsBusy())
    {
    }
}

void func_0088E5E8(void)
{
    setD4ControlForIpuInit(1);
    sceIpuReset();
    waitForIpu();
    sceIpuBCLR(0);
    waitForIpu();
    *IPU_in_FIFO = D_0089CCD0[0];
    *IPU_in_FIFO = D_0089CCD0[1];
    *IPU_in_FIFO = D_0089CCD0[2];
    *IPU_in_FIFO = D_0089CCD0[3];
    *IPU_in_FIFO = D_0089CCD0[4];
    *IPU_in_FIFO = D_0089CCD0[4];
    *IPU_in_FIFO = D_0089CCD0[4];
    *IPU_in_FIFO = D_0089CCD0[4];
    sceIpuSETIQ(SCE_IPU_SETIQ_INTRA, 0);
    waitForIpu();
    sceIpuSETIQ(SCE_IPU_SETIQ_NONINTRA, 0);
    waitForIpu();
    *IPU_in_FIFO = D_0089CD20[0];
    *IPU_in_FIFO = D_0089CD20[1];
    sceIpuSETVQ();
    waitForIpu();
    sceIpuSETTH(0, 0);
    waitForIpu();
    sceIpuReset();
    waitForIpu();
    sceIpuBCLR(0);
    waitForIpu();
}
