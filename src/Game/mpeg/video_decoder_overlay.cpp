struct MpegDecoder
{
    int width;
    int height;
    int frameCount;
    long long pts;
    long long dts;
    unsigned long long flags;
    long long pts2nd;
    long long dts2nd;
    unsigned long long flags2nd;
    void *sys;
};

struct VideoTimestamp;

struct VideoInputBuffer
{
    unsigned char *data;
    void *dmaTags;
    int tagCount;
    int dmaStart;
    int dmaCount;
    int readBytes;
    int bufferSize;
    unsigned int dmaEnvironment[9];
    int semaphore;
    int active;
    long long bytesSent;
    VideoTimestamp *timestamps;
    int timestampCapacity;
    int timestampCount;
    int timestampWrite;
};

enum VideoDecoderState
{
    VIDEO_DECODER_NORMAL = 0,
    VIDEO_DECODER_FLUSH = 2
};

struct VideoDecoder
{
    MpegDecoder mpeg;
    VideoInputBuffer input;
    unsigned int state;
};

typedef int (*MpegCallback)(MpegDecoder *, void *, void *);

extern "C" MpegCallback func_00898950(MpegDecoder *, int, int, MpegCallback, void *);
extern "C" void func_0089B220(VideoInputBuffer *, unsigned char **, int *, unsigned char **, int *);
extern "C" void func_0089B320(VideoInputBuffer *, int);
extern "C" int func_0089BBA0(VideoInputBuffer *);
extern "C" int func_00894310(MpegDecoder *);

extern "C" int videoDecSetStream(VideoDecoder *decoder, int type, int channel, MpegCallback callback, void *data)
{
    func_00898950(&decoder->mpeg, type, channel, callback, data);
    return 1;
}

extern "C" void videoDecBeginPut(VideoDecoder *decoder, unsigned char **first, int *firstLength,
                                 unsigned char **second, int *secondLength)
{
    func_0089B220(&decoder->input, first, firstLength, second, secondLength);
}

extern "C" void videoDecEndPut(VideoDecoder *decoder, int size)
{
    func_0089B320(&decoder->input, size);
}

extern "C" void videoDecReset(VideoDecoder *decoder)
{
    decoder->state = VIDEO_DECODER_NORMAL;
}

extern "C" int videoDecDelete(VideoDecoder *decoder)
{
    func_0089BBA0(&decoder->input);
    func_00894310(&decoder->mpeg);
    return 1;
}

extern "C" unsigned int videoDecGetState(VideoDecoder *decoder)
{
    return decoder->state;
}

extern "C" unsigned int videoDecSetState(VideoDecoder *decoder, unsigned int state)
{
    unsigned int previous = decoder->state;
    decoder->state = state;
    return previous;
}

struct VideoTimestamp
{
    long long pts;
    long long dts;
    int position;
    int length;
};

/* The player queues timestamps in its work area (0x0089C310 in MPEG.PM). */
struct MoviePlaybackWork
{
    unsigned char bufferMemory[0x672F80];
    VideoDecoder decoder;
};

extern MoviePlaybackWork *D_0066CC54;
extern "C" int func_0089BE20(VideoInputBuffer *, VideoTimestamp *);
extern "C" void func_0089BC80(VideoInputBuffer *);
extern "C" int func_0089C820(unsigned char *, int, unsigned char *, int,
                            const unsigned char *, int, const unsigned char *, int);

extern "C" int videoDecPutTs(VideoDecoder *decoder, long long pts, long long dts,
                            unsigned char *start, int length)
{
    VideoTimestamp timestamp;
    timestamp.pts = pts;
    timestamp.dts = dts;
    timestamp.position = start - decoder->input.data;
    timestamp.length = length;
    return func_0089BE20(&D_0066CC54->decoder.input, &timestamp);
}

static inline unsigned char *uncachedVideoBuffer(unsigned char *buffer)
{
    return reinterpret_cast<unsigned char *>((reinterpret_cast<unsigned int>(buffer) & 0x0FFFFFFF)
        | 0x20000000);
}

extern "C" int videoDecFlush(VideoDecoder *decoder)
{
    unsigned char *first;
    unsigned char *second;
    unsigned char sequenceEnd[4] = {0, 0, 1, 0xB7};
    int firstLength;
    int secondLength;

    func_0089B220(&decoder->input, &first, &firstLength, &second, &secondLength);
    if (firstLength + secondLength < static_cast<int>(sizeof(sequenceEnd)))
        return 0;

    int copied = func_0089C820(uncachedVideoBuffer(first), firstLength,
        uncachedVideoBuffer(second), secondLength, sequenceEnd, sizeof(sequenceEnd), 0, 0);
    func_0089B320(&D_0066CC54->decoder.input, copied);
    func_0089BC80(&decoder->input);
    if (decoder->state == VIDEO_DECODER_NORMAL)
        decoder->state = VIDEO_DECODER_FLUSH;
    return 1;
}

extern "C" int func_008936B8(MpegDecoder *, unsigned char *, int);
extern "C" MpegCallback func_008944D0(MpegDecoder *, int, MpegCallback, void *);
extern "C" int func_0089C700(MpegDecoder *, void *, void *);
extern "C" int func_0089C730(MpegDecoder *, void *, void *);
extern "C" int func_0089C770(MpegDecoder *, void *, void *);
extern "C" int func_0089C7A0(MpegDecoder *, void *, void *);
extern "C" int func_0089C7D0(MpegDecoder *, void *, void *);
extern "C" int func_0089B000(VideoInputBuffer *, void *, void *, int, VideoTimestamp *, int);

enum MpegCallbackType
{
    MPEG_CALLBACK_ERROR = 0,
    MPEG_CALLBACK_NO_DATA = 1,
    MPEG_CALLBACK_STOP_DMA = 2,
    MPEG_CALLBACK_RESTART_DMA = 3,
    MPEG_CALLBACK_TIMESTAMP = 5
};

extern "C" int videoDecCreate(VideoDecoder *decoder, unsigned char *work, int workSize, void *input,
                              void *dmaTags, int tagCount, VideoTimestamp *timestamps, int timestampCount)
{
    func_008936B8(&decoder->mpeg, work, workSize);

    func_008944D0(&decoder->mpeg, MPEG_CALLBACK_ERROR, func_0089C700, 0);
    func_008944D0(&decoder->mpeg, MPEG_CALLBACK_NO_DATA, func_0089C730, 0);
    func_008944D0(&decoder->mpeg, MPEG_CALLBACK_STOP_DMA, func_0089C770, 0);
    func_008944D0(&decoder->mpeg, MPEG_CALLBACK_RESTART_DMA, func_0089C7A0, 0);
    func_008944D0(&decoder->mpeg, MPEG_CALLBACK_TIMESTAMP, func_0089C7D0, 0);

    videoDecReset(decoder);
    func_0089B000(&decoder->input, input, dmaTags, tagCount, timestamps, timestampCount);
    return 1;
}
