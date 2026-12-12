typedef unsigned int GifQuadword __attribute__((mode(TI)));

typedef struct GifPacket
{
    unsigned int *current;
    GifQuadword *base;
    GifQuadword *dmaTag;
    unsigned long *gifTag;
} GifPacket;

void sceGifPkInit(GifPacket *packet, GifQuadword *base)
{
    packet->base = base;
    packet->current = (unsigned int *)packet->base;
    packet->dmaTag = 0;
}

void sceGifPkReset(GifPacket *packet)
{
    packet->current = (unsigned int *)packet->base;
    packet->dmaTag = 0;
}

unsigned int *sceGifPkReserve(GifPacket *packet, unsigned int count)
{
    unsigned int *start = packet->current;
    packet->current = start + count;
    return start;
}

void sceGifPkOpenGifTag(GifPacket *packet, GifQuadword tag)
{
    GifQuadword *start = (GifQuadword *)packet->current;
    *start = tag;
    packet->gifTag = (unsigned long *)start;
    packet->current = (unsigned int *)(start + 1);
}


void sceGifPkAddGsAD(GifPacket *packet, unsigned int address, unsigned long data)
{
    unsigned long *cursor = (unsigned long *)packet->current;
    *cursor++ = data;
    *cursor++ = address;
    packet->current = (unsigned int *)cursor;
}
