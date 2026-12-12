#pragma once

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

extern "C" void voBufReset(VideoOutputBuffer *);
extern "C" VideoOutputFrame *voBufGetData(VideoOutputBuffer *);
extern "C" void voBufIncCount(VideoOutputBuffer *);
