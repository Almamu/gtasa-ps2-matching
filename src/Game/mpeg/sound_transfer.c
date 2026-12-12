typedef struct SoundSifDma
{
    void *data;
    unsigned int address;
    unsigned int size;
    unsigned int mode;
} SoundSifDma;

extern SoundSifDma D_0089D900;

unsigned int sceSifSetDma(SoundSifDma *transfer, int count);
int sceSifDmaStat(unsigned int transfer);

int sceSdTransToIOP(void *source, unsigned int address, unsigned int size, unsigned int blocking)
{
    unsigned int transfer;

    if (blocking == 0)
        return -1;

    D_0089D900.data = source;
    D_0089D900.address = address;
    D_0089D900.size = size;
    D_0089D900.mode = 0;
    transfer = sceSifSetDma(&D_0089D900, 1);
    if (transfer == 0)
        return -1;

    if (blocking == 1)
    {
        while (sceSifDmaStat(transfer) >= 0)
        {
        }
    }

    return 0;
}
