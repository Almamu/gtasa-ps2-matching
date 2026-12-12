enum
{
    MAX_VIDEO_WIDTH = 720,
    MAX_VIDEO_HEIGHT = 576,
    VIDEO_PIXEL_SIZE = 4,
    VIDEO_TAG_BUFFERS = 2,
    VIDEO_LOAD_TAG_COUNT = (MAX_VIDEO_WIDTH / 16) * (MAX_VIDEO_HEIGHT / 16) * 6 + 10,
    VIDEO_TAG_WORDS = ((VIDEO_LOAD_TAG_COUNT + 100) * 4 + 63) & ~63,
    VIDEO_OUTPUT_EMPTY = 0,
    VIDEO_OUTPUT_FULL = 2
};

struct VideoOutputFrame
{
    unsigned char pixels[MAX_VIDEO_WIDTH * MAX_VIDEO_HEIGHT * VIDEO_PIXEL_SIZE];
};

struct VideoOutputTag
{
    int status;
    int padding[15];
    unsigned int tags[VIDEO_TAG_BUFFERS][VIDEO_TAG_WORDS];
};

struct VideoOutputBuffer
{
    VideoOutputFrame *data;
    VideoOutputTag *tags;
    volatile int write;
    volatile int count;
    int size;
};

extern "C" int DIntr();
extern "C" int func_005459B0();

extern "C" void voBufCreate(VideoOutputBuffer *buffer, VideoOutputFrame *frames, VideoOutputTag *tags, int count)
{
    buffer->data = frames;
    buffer->tags = tags;
    buffer->size = count;
    buffer->count = 0;
    buffer->write = 0;
    for (int i = 0; i < count; ++i)
        buffer->tags[i].status = VIDEO_OUTPUT_EMPTY;
}

extern "C" void voBufDelete(VideoOutputBuffer *)
{
}

extern "C" void voBufReset(VideoOutputBuffer *buffer)
{
    buffer->count = 0;
    buffer->write = 0;
}

static inline int outputIsFull(VideoOutputBuffer *buffer)
{
    return buffer->count == buffer->size;
}

extern "C" int voBufIsFull(VideoOutputBuffer *buffer)
{
    return outputIsFull(buffer);
}

extern "C" void voBufIncCount(VideoOutputBuffer *buffer)
{
    DIntr();
    buffer->tags[buffer->write].status = VIDEO_OUTPUT_FULL;
    ++buffer->count;
    buffer->write = (buffer->write + 1) % buffer->size;
    func_005459B0();
}

extern "C" VideoOutputFrame *voBufGetData(VideoOutputBuffer *buffer)
{
    return outputIsFull(buffer) ? 0 : buffer->data + buffer->write;
}

static inline int outputIsEmpty(VideoOutputBuffer *buffer)
{
    return buffer->count == 0;
}

extern "C" VideoOutputTag *voBufGetTag(VideoOutputBuffer *buffer)
{
    return outputIsEmpty(buffer) ? 0
        : buffer->tags + (buffer->write - buffer->count + buffer->size) % buffer->size;
}

extern "C" void voBufDecCount(VideoOutputBuffer *buffer)
{
    if (buffer->count > 0)
        --buffer->count;
}
