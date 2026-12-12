#pragma once

struct VideoTimestamp
{
    long long pts;
    long long dts;
    int position;
    int length;
};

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
