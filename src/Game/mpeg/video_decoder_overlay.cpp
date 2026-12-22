#include "video_input_buffer.h"
#include "video_output_buffer.h"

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

enum VideoDecoderState
{
    VIDEO_DECODER_NORMAL = 0,
    VIDEO_DECODER_ABORT = 1,
    VIDEO_DECODER_FLUSH = 2,
    VIDEO_DECODER_END = 3
};

struct VideoDecoder
{
    MpegDecoder mpeg;
    VideoInputBuffer input;
    unsigned int state;
};

typedef int (*MpegCallback)(MpegDecoder *, void *, void *);

extern "C" MpegCallback sceMpegAddStrCallback(MpegDecoder *, int, int, MpegCallback, void *);
extern "C" void viBufBeginPut(VideoInputBuffer *, unsigned char **, int *, unsigned char **, int *);
extern "C" void viBufEndPut(VideoInputBuffer *, int);
extern "C" int viBufDelete(VideoInputBuffer *);
extern "C" int sceMpegDelete(MpegDecoder *);

extern "C" int videoDecSetStream(VideoDecoder *decoder, int type, int channel, MpegCallback callback, void *data)
{
    sceMpegAddStrCallback(&decoder->mpeg, type, channel, callback, data);
    return 1;
}

extern "C" void videoDecBeginPut(VideoDecoder *decoder, unsigned char **first, int *firstLength,
                                 unsigned char **second, int *secondLength)
{
    viBufBeginPut(&decoder->input, first, firstLength, second, secondLength);
}

extern "C" void videoDecEndPut(VideoDecoder *decoder, int size)
{
    viBufEndPut(&decoder->input, size);
}

extern "C" void videoDecReset(VideoDecoder *decoder)
{
    decoder->state = VIDEO_DECODER_NORMAL;
}

extern "C" int videoDecDelete(VideoDecoder *decoder)
{
    viBufDelete(&decoder->input);
    sceMpegDelete(&decoder->mpeg);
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

/* The player queues timestamps in its work area (0x0089C310 in MPEG.PM). */
struct MoviePlaybackWork
{
    unsigned char bufferMemory[0x672F80];
    VideoDecoder decoder;
    // The output ring starts at 0x673094 in the movie work area.
    unsigned char audioWork[0x673094 - 0x672F80 - sizeof(VideoDecoder)];
    VideoOutputBuffer output;
};

extern MoviePlaybackWork *gMoviePlaybackWork;
extern "C" int viBufPutTs(VideoInputBuffer *, VideoTimestamp *);
extern "C" void viBufFlush(VideoInputBuffer *);
static int cpy2area(unsigned char *, int, unsigned char *, int,
                            const unsigned char *, int, const unsigned char *, int);

extern "C" int videoDecPutTs(VideoDecoder *decoder, long long pts, long long dts,
                            unsigned char *start, int length)
{
    VideoTimestamp timestamp;
    timestamp.pts = pts;
    timestamp.dts = dts;
    timestamp.position = start - decoder->input.data;
    timestamp.length = length;
    return viBufPutTs(&gMoviePlaybackWork->decoder.input, &timestamp);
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

    viBufBeginPut(&decoder->input, &first, &firstLength, &second, &secondLength);
    if (firstLength + secondLength < static_cast<int>(sizeof(sequenceEnd)))
        return 0;

    int copied = cpy2area(uncachedVideoBuffer(first), firstLength,
        uncachedVideoBuffer(second), secondLength, sequenceEnd, sizeof(sequenceEnd), 0, 0);
    viBufEndPut(&gMoviePlaybackWork->decoder.input, copied);
    viBufFlush(&decoder->input);
    if (decoder->state == VIDEO_DECODER_NORMAL)
        decoder->state = VIDEO_DECODER_FLUSH;
    return 1;
}

extern "C" int sceMpegCreate(MpegDecoder *, unsigned char *, int);
extern "C" MpegCallback sceMpegAddCallback(MpegDecoder *, int, MpegCallback, void *);
extern "C" int mpegError(MpegDecoder *, void *, void *);
extern "C" int mpegNodata(MpegDecoder *, void *, void *);
extern "C" int mpegStopDMA(MpegDecoder *, void *, void *);
extern "C" int mpegRestartDMA(MpegDecoder *, void *, void *);
extern "C" int mpegTS(MpegDecoder *, void *, void *);
extern "C" int viBufCreate(VideoInputBuffer *, void *, void *, int, VideoTimestamp *, int);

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
    sceMpegCreate(&decoder->mpeg, work, workSize);

    sceMpegAddCallback(&decoder->mpeg, MPEG_CALLBACK_ERROR, mpegError, 0);
    sceMpegAddCallback(&decoder->mpeg, MPEG_CALLBACK_NO_DATA, mpegNodata, 0);
    sceMpegAddCallback(&decoder->mpeg, MPEG_CALLBACK_STOP_DMA, mpegStopDMA, 0);
    sceMpegAddCallback(&decoder->mpeg, MPEG_CALLBACK_RESTART_DMA, mpegRestartDMA, 0);
    sceMpegAddCallback(&decoder->mpeg, MPEG_CALLBACK_TIMESTAMP, mpegTS, 0);

    videoDecReset(decoder);
    viBufCreate(&decoder->input, input, dmaTags, tagCount, timestamps, timestampCount);
    return 1;
}

struct MpegErrorCallbackData
{
    int type;
    const char *message;
};

struct MpegTimestampCallbackData
{
    int type;
    long long pts;
    long long dts;
};

extern "C" int printf(const char *, ...);
extern "C" void switchThread();
extern "C" int viBufAddDMA(VideoInputBuffer *);
extern "C" int viBufStopDMA(VideoInputBuffer *);
extern "C" int viBufRestartDMA(VideoInputBuffer *);
extern "C" int viBufGetTs(VideoInputBuffer *, VideoTimestamp *);

extern "C" int mpegError(MpegDecoder *, void *data, void *)
{
    MpegErrorCallbackData *error = static_cast<MpegErrorCallbackData *>(data);
    printf("%s\n", error->message);
    return 1;
}

extern "C" int mpegNodata(MpegDecoder *, void *, void *)
{
    switchThread();
    viBufAddDMA(&gMoviePlaybackWork->decoder.input);
    return 1;
}

extern "C" int mpegStopDMA(MpegDecoder *, void *, void *)
{
    viBufStopDMA(&gMoviePlaybackWork->decoder.input);
    return 1;
}

extern "C" int mpegRestartDMA(MpegDecoder *, void *, void *)
{
    viBufRestartDMA(&gMoviePlaybackWork->decoder.input);
    return 1;
}

extern "C" int mpegTS(MpegDecoder *, void *data, void *)
{
    MpegTimestampCallbackData *callback = static_cast<MpegTimestampCallbackData *>(data);
    VideoTimestamp timestamp;
    viBufGetTs(&gMoviePlaybackWork->decoder.input, &timestamp);
    callback->pts = timestamp.pts;
    callback->dts = timestamp.dts;
    return 1;
}

extern "C" int RotateThreadReadyQueue(int priority);

extern "C" void switchThread()
{
    const int defaultThreadPriority = 2;
    RotateThreadReadyQueue(defaultThreadPriority);
}

extern "C" int viBufCount(VideoInputBuffer *);
extern "C" int sceMpegIsRefBuffEmpty(MpegDecoder *);

static inline int videoDecInputCount(VideoDecoder *decoder)
{
    return viBufCount(&decoder->input);
}

extern "C" int videoDecIsFlushed(VideoDecoder *decoder)
{
    return videoDecInputCount(decoder) == 0 && sceMpegIsRefBuffEmpty(&decoder->mpeg);
}

extern "C" int viBufReset(VideoInputBuffer *);
extern "C" int decBs0(VideoDecoder *);

extern "C" void videoDecMain(void *data)
{
    VideoDecoder *decoder = static_cast<VideoDecoder *>(data);
    viBufReset(&decoder->input);
    voBufReset(&gMoviePlaybackWork->output);
    decBs0(decoder);

    const volatile int &queuedFrames = gMoviePlaybackWork->output.count;
    while (queuedFrames)
    {
    }

    decoder->state = VIDEO_DECODER_END;
}

extern "C" int sceMpegIsEnd(MpegDecoder *);
extern "C" int sceMpegGetPicture(MpegDecoder *, void *, int);
extern "C" int sceMpegReset(MpegDecoder *);
extern "C" void ErrMessage(const char *);
extern "C" void setImageTag(unsigned int *, unsigned char *, int, int, int);

extern "C" int decBs0(VideoDecoder *decoder)
{
    const int maximumMacroblocks = (MAX_VIDEO_WIDTH / 16) * (MAX_VIDEO_HEIGHT / 16);
    int status = 1;
    MpegDecoder *mpeg = &decoder->mpeg;

    while (!sceMpegIsEnd(&decoder->mpeg))
    {
        if (decoder->state == VIDEO_DECODER_ABORT)
        {
            status = -1;
            printf("decode thread: aborted\n");
            break;
        }

        VideoOutputFrame *frame;
        while (!(frame = voBufGetData(&gMoviePlaybackWork->output)))
            switchThread();

        if (sceMpegGetPicture(mpeg, frame->pixels, maximumMacroblocks) < 0)
            ErrMessage("sceMpegGetPicture() decode error");

        if (mpeg->frameCount == 0)
        {
            int i;
            int width = mpeg->width;
            int height = mpeg->height;
            for (i = 0; i < gMoviePlaybackWork->output.size; ++i)
            {
                setImageTag(gMoviePlaybackWork->output.tags[i].tags[0], gMoviePlaybackWork->output.data[i].pixels, 0,
                    width, height);
                setImageTag(gMoviePlaybackWork->output.tags[i].tags[1], gMoviePlaybackWork->output.data[i].pixels, 1,
                    width, height);
            }
        }

        voBufIncCount(&gMoviePlaybackWork->output);
        switchThread();
    }

    sceMpegReset(mpeg);
    return status;
}

extern "C" void *memcpy(void *, const void *, unsigned int);

static int cpy2area(unsigned char *firstDestination, int firstCapacity, unsigned char *secondDestination,
                          int secondCapacity, const unsigned char *firstSource, int firstSize,
                          const unsigned char *secondSource, int secondSize)
{
    int length = firstSize + secondSize;
    if (firstCapacity + secondCapacity < length)
        return 0;

    if (firstSize >= firstCapacity)
    {
        memcpy(firstDestination, firstSource, firstCapacity);
        memcpy(secondDestination, firstSource + firstCapacity, firstSize - firstCapacity);
        memcpy(secondDestination + firstSize - firstCapacity, secondSource, secondSize);
    }
    else if (secondSize >= firstCapacity - firstSize)
    {
        memcpy(firstDestination, firstSource, firstSize);
        memcpy(firstDestination + firstSize, secondSource, firstCapacity - firstSize);
        memcpy(secondDestination, secondSource + firstCapacity - firstSize,
            secondSize - (firstCapacity - firstSize));
    }
    else
    {
        memcpy(firstDestination, firstSource, firstSize);
        memcpy(firstDestination + firstSize, secondSource, secondSize);
    }
    return length;
}
