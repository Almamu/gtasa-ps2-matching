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

static inline unsigned int *padGifPacket(unsigned int *cursor)
{
    while ((unsigned int)cursor & 12)
        *cursor++ = 0;
    return cursor;
}

GifQuadword *sceGifPkTerminate(GifPacket *packet)
{
    unsigned int *cursor = padGifPacket(packet->current);
    if (packet->dmaTag)
    {
        unsigned int *tag = (unsigned int *)packet->dmaTag;
        int count = (GifQuadword *)cursor - packet->dmaTag - 1;
        *tag += count;
    }
    packet->current = cursor;
    packet->dmaTag = 0;
    return (GifQuadword *)cursor;
}

void sceGifPkCnt(GifPacket *packet, unsigned int option1, unsigned int option2, unsigned int flags)
{
    unsigned int *cursor;
    packet->dmaTag = sceGifPkTerminate(packet);
    cursor = packet->current;
    *cursor++ = flags | 0x10000000;
    cursor[1] = option1;
    cursor[2] = option2;
    cursor[0] = 0;
    packet->current = cursor + 3;
}

void sceGifPkEnd(GifPacket *packet, unsigned int option1, unsigned int option2, unsigned int flags)
{
    unsigned int *cursor;
    packet->dmaTag = sceGifPkTerminate(packet);
    cursor = packet->current;
    *cursor++ = flags | 0x70000000;
    cursor[1] = option1;
    cursor[2] = option2;
    cursor[0] = 0;
    packet->current = cursor + 3;
}
