#include <libmpeg.h>
#include <eekernel.h>

/* The demultiplexer's bit reader over a ring buffer (system_header.c has the same one). */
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

/* What _PES_packet (system_header.c) reads of a PES packet: offsets in bits from the start of the data. */
typedef struct MpegPesPacket
{
    unsigned long id;
    int flags;
    int headerLength;
    long pts;
    long dts;
    int dataOffset;
    int dataLength;
    int headerOffset;
} MpegPesPacket;

/* The pack and the packet being read are one local: the PES packet sits 0x18 into it, past 8 bytes not read here. */
typedef struct MpegDemuxPacket
{
    MpegPackHeader pack;
    long reserved;
    MpegPesPacket pes;
} MpegDemuxPacket;

typedef struct MpegStreamCallbackEntry
{
    unsigned long id;
    unsigned long mask;
    sceMpegCallback function;
    void *data;
    void *moduleGp;
} MpegStreamCallbackEntry;

typedef struct MpegStreamCallbackState
{
    char decoder[0x60];
    MpegStreamCallbackEntry *entries;
    int count;
} MpegStreamCallbackState;

enum
{
    MPEG_PACK_START_CODE = 0x1BA,
    MPEG_END_CODE = 0x1B9,
    MPEG_ANY_PRIVATE_STREAM = 0xBDFF000000UL
};

int _pack_header(MpegDemuxBits *bits, MpegPackHeader *pack);
int _PES_packet(MpegStreamCallbackState *state, MpegDemuxBits *bits, MpegPesPacket *pes);

static inline void initBits(MpegDemuxBits *bits, unsigned char *data, unsigned char *ring, int ringSize)
{
    bits->window = 0;
    bits->consumed = 0;
    bits->start = data;
    bits->next = data;
    bits->buffered = 0;
    bits->ring = ring;
    bits->end = ring + ringSize;
    bits->ringSize = ringSize;
    while (bits->buffered < 57)
    {
        bits->window |= (unsigned long)*bits->next++ << (56 - bits->buffered);
        if (bits->next >= bits->end)
            bits->next = bits->ring;
        bits->buffered += 8;
    }
    bits->consumed = 0;
}

static inline unsigned int peekBits(const MpegDemuxBits *bits, int count)
{
    return bits->window >> (64 - count);
}

static inline unsigned char *ringAddress(const MpegDemuxBits *bits, int bitOffset)
{
    unsigned char *address = bits->start + (bitOffset >> 3);

    if (address >= bits->end)
        address -= bits->ringSize;
    return address;
}

/* Not matched yet (0x00898550): the original keeps anyFunction in $fp and rebuilds sceMpegCbStr's 6 for each callback,
 * where this keeps 6 in $s8 and spills anyFunction (a 16-byte bigger frame). Here loop.c hoists the 6 out of the
 * packet loop and global-alloc ranks it above anyFunction; the game's 6 looks like the same hoisted value left without
 * a register (rebuilt at each store), anyFunction having taken $fp first.
 * The game also rereads bits->start and bits->end after cbData.header's store, which -fno-strict-aliasing gives, but
 * that also cross-jumps the two callback blocks into one (and costs system_header.c two of its matches). */
int sceMpegDemuxPssRing(sceMpeg *mp, unsigned char *pss, int pss_size, unsigned char *buf_top, int buf_size)
{
    MpegDemuxBits bits;
    MpegDemuxPacket packet;
    sceMpegCbDataStr cbData;
    MpegDemuxBits *bp = &bits;
    MpegDemuxPacket *pp = &packet;
    MpegStreamCallbackState *state = mp->sys;
    sceMpegCallback anyFunction = 0;
    void *anyData = 0;
    MpegStreamCallbackEntry *entries = state->entries;
    int result = 0;
    void *anyGp = 0;
    int keepGoing = 1;
    int sizeInBits = pss_size * 8;
    int i;

    initBits(&bits, pss, buf_top, buf_size);

    for (i = 0; anyFunction == 0 && i < state->count; i++)
    {
        if (entries[i].id == MPEG_ANY_PRIVATE_STREAM)
        {
            anyGp = entries[i].moduleGp;
            anyFunction = entries[i].function;
            anyData = entries[i].data;
        }
    }

    do
    {
        if (peekBits(bp, 32) == MPEG_PACK_START_CODE)
            _pack_header(bp, &pp->pack);

        while (peekBits(bp, 24) == 1 && peekBits(bp, 32) != MPEG_PACK_START_CODE &&
               peekBits(bp, 32) != MPEG_END_CODE && (int)bp->consumed < sizeInBits && keepGoing)
        {
            _PES_packet(state, bp, &pp->pes);
            if ((int)bp->consumed > sizeInBits)
                continue;

            for (i = 0; i < state->count; i++)
            {
                MpegStreamCallbackEntry *entry = &entries[i];

                if (entry->id == (pp->pes.id & entry->mask))
                {
                    void *callerGp;

                    cbData.type = sceMpegCbStr;
                    cbData.header = ringAddress(bp, pp->pes.headerOffset);
                    cbData.data = ringAddress(bp, pp->pes.dataOffset);
                    cbData.len = pp->pes.dataLength;
                    cbData.pts = pp->pes.pts;
                    cbData.dts = pp->pes.dts;
                    callerGp = SetGp(entry->moduleGp); /* TODO(#945): Replace the SDK inline-assembly GP swap. */
                    keepGoing = entry->function(mp, (sceMpegCbData *)&cbData, entry->data);
                    SetGp(callerGp); /* TODO(#945): Restore the caller GP with the same mechanism. */
                    break;
                }
            }

            if (i == state->count && anyFunction)
            {
                void *callerGp;

                cbData.type = sceMpegCbStr;
                cbData.header = ringAddress(bp, pp->pes.headerOffset);
                cbData.data = ringAddress(bp, pp->pes.dataOffset);
                cbData.len = pp->pes.dataLength;
                cbData.pts = pp->pes.pts;
                cbData.dts = pp->pes.dts;
                callerGp = SetGp(anyGp); /* TODO(#945): Replace the SDK inline-assembly GP swap. */
                keepGoing = anyFunction(mp, (sceMpegCbData *)&cbData, anyData);
                SetGp(callerGp); /* TODO(#945): Restore the caller GP with the same mechanism. */
            }

            if (keepGoing)
                result = bp->consumed >> 3;
        }
    } while ((int)bp->consumed <= sizeInBits && peekBits(bp, 32) == MPEG_PACK_START_CODE);

    return result;
}

int sceMpegDemuxPss(sceMpeg *mpeg, unsigned char *data, int size)
{
    return sceMpegDemuxPssRing(mpeg, data, size, 0, -1);
}
