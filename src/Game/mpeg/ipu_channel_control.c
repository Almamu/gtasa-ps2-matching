#include <libipu.h>
#include <eeregs.h>

int func_005459B0(void);

void setD3_CHCR(unsigned int control)
{
    const unsigned int dmaSuspend = 1U << 16;
    int interruptsWereEnabled = DIntr();
    *D_ENABLEW = *D_ENABLER | dmaSuspend;
    *D3_CHCR = control;
    *D_ENABLEW = *D_ENABLER & ~dmaSuspend;
    if (interruptsWereEnabled)
        func_005459B0();
}

void setD4_CHCR(unsigned int control)
{
    const unsigned int dmaSuspend = 1U << 16;
    int interruptsWereEnabled = DIntr();
    *D_ENABLEW = *D_ENABLER | dmaSuspend;
    *D4_CHCR = control;
    *D_ENABLEW = *D_ENABLER & ~dmaSuspend;
    if (interruptsWereEnabled)
        func_005459B0();
}

int sceIpuSync(int mode, unsigned short timeout)
{
    int busy = 0;
    switch (mode)
    {
    case 0:
        while ((int)*IPU_CTRL < 0)
        {
        }
        busy = 0;
        break;
    case 1:
        busy = *IPU_CTRL >> 31;
        break;
    }
    return busy;
}

void sceIpuStopDMA(sceIpuDmaEnv *env)
{
    setD4_CHCR(1);
    env->d4madr = *D4_MADR;
    env->d4tadr = *D4_TADR;
    env->d4qwc = *D4_QWC;
    env->d4chcr = *D4_CHCR;

    while (*IPU_CTRL & IPU_CTRL_OFC_M)
    {
    }

    setD3_CHCR(0);
    env->d3madr = *D3_MADR;
    env->d3qwc = *D3_QWC;
    env->d3chcr = *D3_CHCR;
    env->ipubp = *IPU_BP;
    env->ipuctrl = *IPU_CTRL;
}

void sceIpuRestartDMA(sceIpuDmaEnv *env)
{
    const unsigned int dmaStart = 0x100;
    unsigned int savedPosition = env->ipubp;
    unsigned int bitPosition = savedPosition & IPU_BP_BP_M;
    unsigned int bufferedQwords = ((savedPosition >> IPU_BP_FP_O) & 3) + ((savedPosition >> IPU_BP_IFC_O) & 15);
    unsigned int inputAddress = env->d4madr - bufferedQwords * 16;
    unsigned int inputQwords = env->d4qwc + bufferedQwords;

    if (env->d3madr && env->d3qwc)
    {
        *D3_MADR = env->d3madr;
        *D3_QWC = env->d3qwc;
        setD3_CHCR(env->d3chcr | dmaStart);
    }

    while ((int)*IPU_CTRL < 0)
    {
    }
    *IPU_CMD = bitPosition;
    while ((int)*IPU_CTRL < 0)
    {
    }

    if (inputAddress && inputQwords)
    {
        *D4_MADR = inputAddress;
        *D4_TADR = env->d4tadr;
        *D4_QWC = inputQwords;
        setD4_CHCR(env->d4chcr | dmaStart);
    }
}
