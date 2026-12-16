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

/* What PES_packet() reads of a PES packet (demux_controls.c's MpegPesPacket): offsets in bits from the start of the
   data */
typedef struct MpegPesPacket
{
    unsigned long id; /* the stream_id above the private streams' sub-stream ID */
    int packetLength;
    int scramblingControl;
    long pts;
    long dts;
    int dataOffset;
    int dataLength;
    int headerOffset;
} MpegPesPacket;

typedef struct MpegDemuxState MpegDemuxState;

void _sceMpegError(MpegDemuxState *state, const char *message);

static const char packHeaderFieldError[] = "pack_header_field_flag needs to be '0' in PS\n";

enum
{
    MPEG_PROGRAM_STREAM_MAP = 0xBC00000000UL,
    MPEG_PRIVATE_STREAM_1 = 0xBD00000000UL,
    MPEG_PADDING_STREAM = 0xBE00000000UL,
    MPEG_PRIVATE_STREAM_2 = 0xBF00000000UL,
    MPEG_ECM_STREAM = 0xF000000000UL,
    MPEG_EMM_STREAM = 0xF100000000UL,
    MPEG_DSMCC_STREAM = 0xF200000000UL,
    MPEG_H222_1_TYPE_E_STREAM = 0xF800000000UL,
    MPEG_PROGRAM_STREAM_DIRECTORY = 0xFF00000000UL
};

/* the reader moved on by whole bytes, its window refilled from there */
static inline void skipBytes(MpegDemuxBits *bits, int bytes)
{
    bits->window = 0;
    bits->buffered = 0;
    bits->consumed += bytes * 8;
    bits->next = bits->start + (bits->consumed >> 3);
    if (bits->next >= bits->end)
        bits->next -= bits->ringSize;
    flushBits(bits, 0);
}

/* a 33-bit time stamp's three parts, with their marker bits */
static inline long readTimeStamp(MpegDemuxBits *bits)
{
    unsigned int high;
    unsigned int middle;
    unsigned int low;
    unsigned int baseLow;
    unsigned int baseHigh;

    flushBits(bits, 4);
    high = readBits(bits, 3);
    flushBits(bits, 1);
    middle = readBits(bits, 15);
    flushBits(bits, 1);
    low = readBits(bits, 15);
    flushBits(bits, 1);
    baseLow = (high << 30) | (middle << 15) | low;
    baseHigh = high >> 2;
    return ((unsigned long)baseHigh << 32) | baseLow;
}

/* PES_packet(): the packet's stream and time stamps, its data's offset and length; the reader left past it */
int _PES_packet(MpegDemuxState *state, MpegDemuxBits *bits, MpegPesPacket *pes)
{
    /* the bits that ES_rate, DSM_trick_mode, additional_copy_info and previous_PES_packet_CRC take, by their flags */
    unsigned char optionalBits[16] = {0, 16, 8, 24, 8, 24, 16, 32, 24, 40, 32, 48, 32, 48, 40, 56};
    unsigned int ptsDtsFlags;
    unsigned int escrFlag;
    unsigned int optionalFlags;
    unsigned int extensionFlag;
    unsigned int headerDataLength;
    int headerStart;
    int remaining;
    int dataBytes;
    int stuffing;

    pes->headerOffset = bits->consumed;
    flushBits(bits, 24); /* packet_start_code_prefix */
    pes->id = (unsigned long)readBits(bits, 8) << 32;
    pes->packetLength = readBits(bits, 16);
    pes->pts = pes->dts = -1;
    if (pes->id != MPEG_PROGRAM_STREAM_MAP && pes->id != MPEG_PADDING_STREAM && pes->id != MPEG_PRIVATE_STREAM_2
        && pes->id != MPEG_ECM_STREAM && pes->id != MPEG_EMM_STREAM && pes->id != MPEG_PROGRAM_STREAM_DIRECTORY
        && pes->id != MPEG_DSMCC_STREAM && pes->id != MPEG_H222_1_TYPE_E_STREAM)
    {
        flushBits(bits, 2);
        pes->scramblingControl = readBits(bits, 2);
        flushBits(bits, 4);
        ptsDtsFlags = readBits(bits, 2);
        escrFlag = readBits(bits, 1);
        optionalFlags = readBits(bits, 4);
        extensionFlag = readBits(bits, 1);
        headerDataLength = readBits(bits, 8);
        headerStart = bits->consumed;
        if (ptsDtsFlags & 2)
            pes->pts = readTimeStamp(bits);
        if (ptsDtsFlags == 3)
            pes->dts = readTimeStamp(bits);
        if (escrFlag == 1)
            flushBits(bits, 48);
        if (optionalFlags)
            flushBits(bits, optionalBits[optionalFlags]);
        if (extensionFlag == 1)
        {
            unsigned int privateDataFlag = readBits(bits, 1);
            unsigned int packHeaderFieldFlag = readBits(bits, 1);
            unsigned int sequenceCounterFlag = readBits(bits, 1);
            unsigned int pstdBufferFlag = readBits(bits, 1);
            unsigned int extensionFlag2;

            flushBits(bits, 3);
            extensionFlag2 = readBits(bits, 1);
            if (privateDataFlag == 1)
            {
                flushBits(bits, 48);
                flushBits(bits, 48);
                flushBits(bits, 32);
            }
            if (packHeaderFieldFlag == 1)
            {
                _sceMpegError(state, packHeaderFieldError);
                return 0;
            }
            if (sequenceCounterFlag == 1)
                flushBits(bits, 16);
            if (pstdBufferFlag == 1)
                flushBits(bits, 16);
            if (extensionFlag2 == 1)
            {
                unsigned int fieldLength;
                unsigned int i;

                flushBits(bits, 1);
                fieldLength = readBits(bits, 7);
                for (i = 0; i < fieldLength; i++)
                    flushBits(bits, 8);
            }
        }
        /* the stuffing bytes */
        stuffing = headerDataLength - (int)((bits->consumed - headerStart) >> 3);
        if (stuffing)
            skipBytes(bits, stuffing);

        dataBytes = pes->packetLength - headerDataLength - 3;
        pes->dataLength = dataBytes;
        pes->dataOffset = bits->consumed;
        if (pes->id == MPEG_PRIVATE_STREAM_1)
        {
            pes->id |= readBits(bits, 32);
            dataBytes -= 4;
        }
        if (dataBytes)
            skipBytes(bits, dataBytes);
    }
    else if (pes->id == MPEG_PROGRAM_STREAM_MAP || pes->id == MPEG_PRIVATE_STREAM_2 || pes->id == MPEG_ECM_STREAM
             || pes->id == MPEG_EMM_STREAM || pes->id == MPEG_PROGRAM_STREAM_DIRECTORY
             || pes->id == MPEG_DSMCC_STREAM || pes->id == MPEG_H222_1_TYPE_E_STREAM)
    {
        remaining = pes->packetLength;
        if (pes->id == MPEG_PRIVATE_STREAM_2)
        {
            pes->id |= readBits(bits, 32);
            remaining -= 4;
        }
        if (remaining)
            skipBytes(bits, remaining);
    }
    else if (pes->id == MPEG_PADDING_STREAM)
    {
        if (pes->packetLength)
            skipBytes(bits, pes->packetLength);
    }
    return 1;
}
