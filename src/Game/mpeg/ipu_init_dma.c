#include <libipu.h>
#include <eeregs.h>

int func_005459B0(void);

/* ipuinit.o has a private copy of setD4_CHCR. */
void setD4ControlForIpuInit(unsigned int control)
{
    const unsigned int dmaSuspend = 1U << 16;
    int interruptsWereEnabled = DIntr();
    *D_ENABLEW = *D_ENABLER | dmaSuspend;
    *D4_CHCR = control;
    *D_ENABLEW = *D_ENABLER & ~dmaSuspend;
    if (interruptsWereEnabled)
        func_005459B0();
}
