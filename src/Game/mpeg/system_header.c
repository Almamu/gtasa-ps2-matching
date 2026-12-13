typedef struct MpegDemuxBits
{
    unsigned long window;
    long consumed;
    unsigned char *start;
    unsigned char *next;
    int buffered;
    unsigned char *ring;
    unsigned char *end;
    int ringSize;
} MpegDemuxBits;

typedef struct MpegPackHeader
{
    unsigned int clockExtension;
    unsigned int clockBaseLow;
    unsigned int clockBaseHigh;
    int hasSystemHeader;
} MpegPackHeader;

static inline void flushBits(MpegDemuxBits *bits, int count)
{
    bits->window <<= count;
    bits->buffered -= count;
    while (bits->buffered < 57)
    {
        bits->window |= (unsigned long)*bits->next++ << (56 - bits->buffered);
        if (bits->next >= bits->end)
            bits->next = bits->ring;
        bits->buffered += 8;
    }
    bits->consumed += count;
}

static inline unsigned int peekBits(const MpegDemuxBits *bits, int count)
{
    return bits->window >> (64 - count);
}

int _system_header(MpegDemuxBits *bits, MpegPackHeader *pack)
{
    unsigned long streamIdPresent;
    /* Start code, header length, and the first seven rate-bound bits. */
    flushBits(bits, 56);
    /* Remaining fixed system-header fields. */
    flushBits(bits, 40);
    if (peekBits(bits, 1) == 1)
    {
        do
        {
            flushBits(bits, 24);
            streamIdPresent = bits->window >> 63;
        } while (streamIdPresent == 1);
    }
    return 1;
}

static inline unsigned int readBits(MpegDemuxBits *bits, int count)
{
    unsigned int value = peekBits(bits, count);
    flushBits(bits, count);
    return value;
}

int _pack_header(MpegDemuxBits *bits, MpegPackHeader *pack)
{
    unsigned int clockHigh;
    unsigned int clockMiddle;
    unsigned int clockLow;
    unsigned int stuffing;
    unsigned int i;

    flushBits(bits, 34);
    clockHigh = readBits(bits, 3);
    flushBits(bits, 1);
    clockMiddle = readBits(bits, 15);
    flushBits(bits, 1);
    clockLow = readBits(bits, 15);
    flushBits(bits, 1);
    pack->clockExtension = readBits(bits, 9);
    flushBits(bits, 30);
    stuffing = readBits(bits, 3);
    pack->clockBaseLow = (clockHigh << 30) | (clockMiddle << 15) | clockLow;
    pack->clockBaseHigh = clockHigh >> 2;
    for (i = 0; i < stuffing; ++i)
        flushBits(bits, 8);

    if (peekBits(bits, 32) == 0x1BB)
    {
        pack->hasSystemHeader = 1;
        _system_header(bits, pack);
    }
    else
    {
        pack->hasSystemHeader = 0;
    }
    return 1;
}
