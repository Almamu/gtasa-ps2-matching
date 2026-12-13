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

void sceGifPkRef(GifPacket *packet, GifQuadword *reference, unsigned int count,
                 unsigned int option1, unsigned int option2, unsigned int flags)
{
    unsigned int *cursor;
    sceGifPkTerminate(packet);
    cursor = packet->current;
    count |= 0x30000000;
    *cursor++ = flags | count;
    cursor[0] = (unsigned int)reference & 0x9FFFFFFF;
    cursor[1] = option1;
    cursor[2] = option2;
    packet->current = cursor + 3;
}

void sceGifPkCloseGifTag(GifPacket *packet)
{
    unsigned long *tag = packet->gifTag;
    unsigned long tagWord = *tag;
    unsigned int words = (unsigned long *)packet->current - tag - 2;
    unsigned int format = (unsigned int)(tagWord >> 58) & 3;
    unsigned int loops;
    unsigned int registers;

    loops = format == 1 ? words : words >> 1;
    if (format != 2)
    {
        registers = tagWord >> 60;
        if (!registers)
            registers = 16;
        loops = (loops + registers - 1) / registers;
    }
    packet->gifTag = 0;
    *tag = tagWord + loops;
    packet->current = padGifPacket(packet->current);
}
