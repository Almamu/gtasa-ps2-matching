#include "video_output_buffer.h"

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
