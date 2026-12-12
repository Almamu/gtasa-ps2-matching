#include <libmpeg.h>

extern int DIntr(void);
extern int func_005459B0(void);

void receiveDataFromIPU(void *destination, int bytes)
{
    const unsigned int addressMask = 0x0FFFFFFF;
    const unsigned int scratchpad = 0x70000000;
    const unsigned int scratchpadDmaFlag = 0x80000000;
    unsigned int address = (unsigned int)destination;
    int interruptsEnabled = DIntr();
    if ((address >> 28) == (scratchpad >> 28))
    {
        address &= addressMask;
        address |= scratchpadDmaFlag;
    }
    else
    {
        address &= addressMask;
    }
    *D3_MADR = address;
    *D3_QWC = bytes >> 4;
    *D3_CHCR = 0x100;
    if (interruptsEnabled)
        func_005459B0();
}
