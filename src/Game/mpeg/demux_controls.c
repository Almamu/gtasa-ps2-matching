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
    bits->start = data;
    bits->next = data;
    bits->consumed = 0;
    bits->ring = ring;
    bits->end = ring + ringSize;
    bits->ringSize = ringSize;
    bits->window = 0;
    bits->buffered = 0;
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

static inline void ringAddress(const MpegDemuxBits *bits, int bitOffset, unsigned char **out)
{
    unsigned char *address = bits->start + (bitOffset >> 3);

    if (address >= bits->end)
        address -= bits->ringSize;
    *out = address;
}

/* Private helper names and boundaries are reconstructed. Statement macros retain the compiler's
 * loop-weighted lifetimes for callback lookup, payload preparation, and fallback delivery. */
#define findAnyStreamMacro(_state, _entries, _index, _function, _data, _gp) \
    do \
    { \
        for (; (_function) == 0 && (_index) < (_state)->count; (_index)++) \
        { \
            if ((_entries)[_index].id == MPEG_ANY_PRIVATE_STREAM) \
            { \
                (_function) = (_entries)[_index].function; \
                (_data) = (_entries)[_index].data; \
                (_gp) = (_entries)[_index].moduleGp; \
            } \
        } \
    } while (0)

#define prepareStreamDataMacro(_data, _bits, _packet) \
    do \
    { \
        (_data).type = sceMpegCbStr; \
        ringAddress((_bits), (_packet)->pes.headerOffset, &(_data).header); \
        ringAddress((_bits), (_packet)->pes.dataOffset, &(_data).data); \
        (_data).len = (_packet)->pes.dataLength; \
        (_data).pts = (_packet)->pes.pts; \
        (_data).dts = (_packet)->pes.dts; \
    } while (0)

#define deliverFallbackStreamMacro(_mp, _data, _bits, _packet, _function, _argument, _gp, _keepGoing) \
    do \
    { \
        void *callerGp; \
 \
        (_data).type = sceMpegCbStr; \
        ringAddress((_bits), (_packet)->pes.headerOffset, &(_data).header); \
        ringAddress((_bits), (_packet)->pes.dataOffset, &(_data).data); \
        (_data).len = (_packet)->pes.dataLength; \
        (_data).pts = (_packet)->pes.pts; \
        (_data).dts = (_packet)->pes.dts; \
        callerGp = SetGp(_gp); /* TODO(#945): Replace the SDK inline-assembly GP swap. */ \
        (_keepGoing) = (_function)((_mp), (sceMpegCbData *)&(_data), (_argument)); \
        SetGp(callerGp); /* TODO(#945): Restore the caller GP with the same mechanism. */ \
    } while (0)

/* TODO(#1557): Recover the original packet-parser helper boundary. This one-use statement macro
 * preserves the observed loop-weighted lifetimes, but its original name and interface are unknown.
 * Keep this as an explicit matching workaround until the original helper structure is established. */
#define parseProgramStreamMacro(_mp, _bits, _packet, _state, _entries, _data, _anyFunction, _anyData, _anyGp, _keepGoing, _index, _limit, _result) \
    do \
    { \
        for (;;) \
        { \
            if (peekBits((_bits), 32) == MPEG_PACK_START_CODE) \
                _pack_header((_bits), &(_packet)->pack); \
 \
            while (peekBits((_bits), 24) == 1 && peekBits((_bits), 32) != MPEG_PACK_START_CODE && \
                   peekBits((_bits), 32) != MPEG_END_CODE && (int)(_bits)->consumed < (_limit)) \
            { \
                if (!(_keepGoing)) \
                    break; \
                _PES_packet((_state), (_bits), &(_packet)->pes); \
                if ((int)(_bits)->consumed > (_limit)) \
                    continue; \
 \
                for ((_index) = 0; (_index) < (_state)->count; (_index)++) \
                { \
                    if ((_entries)[_index].id == ((_packet)->pes.id & (_entries)[_index].mask)) \
                    { \
                        void *callerGp; \
 \
                        prepareStreamDataMacro((_data), (_bits), (_packet)); \
                        callerGp = SetGp((_entries)[_index].moduleGp); /* TODO(#945): Replace the SDK GP swap. */ \
                        (_keepGoing) = (_entries)[_index].function((_mp), (sceMpegCbData *)&(_data), \
                                                                 (_entries)[_index].data); \
                        SetGp(callerGp); /* TODO(#945): Restore the caller GP with the same mechanism. */ \
                        break; \
                    } \
                } \
 \
                if ((_index) == (_state)->count && (_anyFunction)) \
                    deliverFallbackStreamMacro((_mp), (_data), (_bits), (_packet), (_anyFunction), (_anyData), \
                                               (_anyGp), (_keepGoing)); \
 \
                if (_keepGoing) \
                    (_result) = (_bits)->consumed >> 3; \
            } \
            if ((int)(_bits)->consumed > (_limit) || peekBits((_bits), 32) != MPEG_PACK_START_CODE) \
                break; \
        } \
    } while (0)

int sceMpegDemuxPssRing(sceMpeg *mp, unsigned char *pss, int pss_size, unsigned char *buf_top, int buf_size)
{
    MpegDemuxBits bits;
    MpegDemuxPacket packet;
    sceMpegCbDataStr cbData;
    MpegDemuxBits *bp;
    MpegDemuxPacket *pp;
    MpegStreamCallbackState *state;
    sceMpegCallback anyFunction;
    void *anyData;
    MpegStreamCallbackEntry *entries;
    int result;
    void *anyGp;
    int keepGoing;
    int sizeInBits;
    int i;

    pp = &packet;
    state = mp->sys;
    entries = state->entries;
    anyData = 0;
    keepGoing = 1;
    sizeInBits = pss_size * 8;
    result = 0;
    anyFunction = 0;
    anyGp = 0;

    initBits(&bits, pss, buf_top, buf_size);
    bp = &bits;

    i = 0;
    findAnyStreamMacro(state, entries, i, anyFunction, anyData, anyGp);
    parseProgramStreamMacro(mp, bp, pp, state, entries, cbData, anyFunction, anyData, anyGp, keepGoing, i,
                           sizeInBits, result);

    return result;
}

int sceMpegDemuxPss(sceMpeg *mpeg, unsigned char *data, int size)
{
    return sceMpegDemuxPssRing(mpeg, data, size, 0, -1);
}
