#include "video_input_buffer.h"

struct SemaParam
{
    int currentCount;
    int maxCount;
    int initCount;
    int numWaitThreads;
    unsigned int attr;
    unsigned int option;
};

extern "C" int CreateSema(SemaParam *);
extern "C" int WaitSema(int);
extern "C" int SignalSema(int);
extern "C" int viBufReset(VideoInputBuffer *);

enum
{
    VIDEO_INPUT_BLOCK_SIZE = 2048,
    VIDEO_INPUT_RESERVED_BLOCKS = 2,
    DMA_TAG_NEXT = 2,
    DMA_TAG_REFERENCE = 3,
    DMA_INPUT_CHAIN = 5,
    DMA_INPUT_CONTROL = 0x1000B400,
    DMA_INPUT_MEMORY_ADDRESS = 0x1000B410,
    DMA_INPUT_QUADWORDS = 0x1000B420,
    DMA_INPUT_TAG_ADDRESS = 0x1000B430,
    DMA_OUTPUT_CONTROL = 0x1000B000,
    DMA_OUTPUT_MEMORY_ADDRESS = 0x1000B010,
    DMA_OUTPUT_QUADWORDS = 0x1000B020,
    DMA_ENABLE_READ = 0x1000F520,
    DMA_ENABLE_WRITE = 0x1000F590,
    IPU_CONTROL = 0x10002010,
    IPU_BIT_POSITION = 0x10002020
};

extern "C" int viBufCreate(VideoInputBuffer *buffer, unsigned char *data, void *tags, int count,
                            VideoTimestamp *timestamps, int timestampCount)
{
    SemaParam parameter;
    buffer->data = data;
    buffer->dmaTags = reinterpret_cast<void *>((reinterpret_cast<unsigned int>(tags) & 0x0FFFFFFF)
        | 0x20000000);
    buffer->tagCount = count;
    buffer->bufferSize = count * VIDEO_INPUT_BLOCK_SIZE;
    buffer->timestamps = timestamps;
    buffer->timestampCapacity = timestampCount;
    parameter.initCount = 1;
    parameter.maxCount = 1;
    buffer->semaphore = CreateSema(&parameter);
    viBufReset(buffer);
    buffer->bytesSent = 0;
    return 1;
}

extern "C" void viBufBeginPut(VideoInputBuffer *buffer, unsigned char **first, int *firstLength,
                              unsigned char **second, int *secondLength)
{
    WaitSema(buffer->semaphore);

    int freeStart = (buffer->dmaStart + buffer->dmaCount) * VIDEO_INPUT_BLOCK_SIZE;
    int freeBytes = (buffer->tagCount - VIDEO_INPUT_RESERVED_BLOCKS - buffer->dmaCount) * VIDEO_INPUT_BLOCK_SIZE;
    int position = (freeStart + buffer->readBytes) % buffer->bufferSize;
    int length = freeBytes - buffer->readBytes;

    if (buffer->bufferSize - position >= length)
    {
        *first = buffer->data + position;
        *firstLength = length;
        *second = 0;
        *secondLength = 0;
    }
    else
    {
        *first = buffer->data + position;
        *firstLength = buffer->bufferSize - position;
        *second = buffer->data;
        *secondLength = length - (buffer->bufferSize - position);
    }
    SignalSema(buffer->semaphore);
}

extern "C" void viBufEndPut(VideoInputBuffer *buffer, int count)
{
    WaitSema(buffer->semaphore);
    buffer->readBytes += count;
    buffer->bytesSent += count;
    SignalSema(buffer->semaphore);
}

extern "C" int viBufCount(VideoInputBuffer *buffer)
{
    WaitSema(buffer->semaphore);
    int count = buffer->dmaCount * VIDEO_INPUT_BLOCK_SIZE + buffer->readBytes;
    SignalSema(buffer->semaphore);
    return count;
}

extern "C" void viBufFlush(VideoInputBuffer *buffer)
{
    WaitSema(buffer->semaphore);
    buffer->readBytes = ((buffer->readBytes + VIDEO_INPUT_BLOCK_SIZE - 1) / VIDEO_INPUT_BLOCK_SIZE)
        * VIDEO_INPUT_BLOCK_SIZE;
    SignalSema(buffer->semaphore);
}

static inline int timestampIsInRegion(int target, int position, int length, int size)
{
    int relative = (target + size - position) % size;
    return relative < length;
}

extern "C" int viBufModifyPts(VideoInputBuffer *buffer, VideoTimestamp *incoming)
{
    int readIndex = (buffer->timestampWrite - buffer->timestampCount + buffer->timestampCapacity)
        % buffer->timestampCapacity;
    int ringSize = buffer->tagCount * VIDEO_INPUT_BLOCK_SIZE;
    int keepGoing = 1;

    if (buffer->timestampCount > 0)
    {
        while (keepGoing)
        {
            VideoTimestamp *entry = buffer->timestamps + readIndex;
            if (entry->length == 0 || incoming->length == 0)
                break;

            if (timestampIsInRegion(entry->position, incoming->position, incoming->length, ringSize))
            {
                int overlap = incoming->position + incoming->length - entry->position;
                int consumed = entry->length < overlap ? entry->length : overlap;
                entry->position = (entry->position + consumed) % ringSize;
                entry->length -= consumed;
                if (entry->length == 0)
                {
                    if (entry->pts >= 0)
                    {
                        entry->pts = -1;
                        entry->dts = -1;
                        entry->position = 0;
                        entry->length = 0;
                    }
                    int remaining = buffer->timestampCount - 1;
                    buffer->timestampCount = remaining < 0 ? 0 : remaining;
                }
            }
            else
            {
                keepGoing = 0;
            }
            readIndex = (readIndex + 1) % buffer->timestampCapacity;
        }
    }
    return 0;
}

extern "C" int viBufPutTs(VideoInputBuffer *buffer, VideoTimestamp *timestamp)
{
    int stored = 0;
    WaitSema(buffer->semaphore);

    if (buffer->timestampCount < buffer->timestampCapacity)
    {
        viBufModifyPts(buffer, timestamp);
        if (timestamp->pts >= 0 || timestamp->dts >= 0)
        {
            buffer->timestamps[buffer->timestampWrite].pts = timestamp->pts;
            buffer->timestamps[buffer->timestampWrite].dts = timestamp->dts;
            buffer->timestamps[buffer->timestampWrite].position = timestamp->position;
            buffer->timestamps[buffer->timestampWrite].length = timestamp->length;
            buffer->timestampCount++;
            buffer->timestampWrite = (buffer->timestampWrite + 1) % buffer->timestampCapacity;
        }
        stored = 1;
    }

    SignalSema(buffer->semaphore);
    return stored;
}

extern "C" int viBufGetTs(VideoInputBuffer *buffer, VideoTimestamp *timestamp)
{
    volatile unsigned int *dmaInputAddress = reinterpret_cast<volatile unsigned int *>(DMA_INPUT_MEMORY_ADDRESS);
    volatile unsigned int *ipuBitPosition = reinterpret_cast<volatile unsigned int *>(IPU_BIT_POSITION);
    unsigned int dmaAddress = *dmaInputAddress;
    unsigned int ipuPosition = *ipuBitPosition;
    int bitPosition = buffer->dmaEnvironment[7] & 0x7F;
    int ringSize = buffer->tagCount * VIDEO_INPUT_BLOCK_SIZE;
    int finished = 0;

    WaitSema(buffer->semaphore);

    int pendingQwords = ((ipuPosition >> 16) & 3) + ((ipuPosition >> 8) & 15);
    unsigned int readAddress = dmaAddress - pendingQwords * 16;
    timestamp->pts = -1;
    timestamp->dts = -1;
    unsigned int stop = (readAddress + (bitPosition >> 3) + ringSize
        - reinterpret_cast<unsigned int>(buffer->data)) % ringSize;
    int count = buffer->timestampCount;
    int writeIndex = buffer->timestampWrite;
    for (int i = 0; i < count && !finished; ++i)
    {
        int readIndex = (writeIndex - count + buffer->timestampCapacity + i) % buffer->timestampCapacity;
        if (timestampIsInRegion(stop, buffer->timestamps[readIndex].position, buffer->timestamps[readIndex].length, ringSize))
        {
            timestamp->pts = buffer->timestamps[readIndex].pts;
            timestamp->dts = buffer->timestamps[readIndex].dts;
            buffer->timestamps[readIndex].pts = -1;
            buffer->timestamps[readIndex].dts = -1;
            finished = 1;
            buffer->timestampCount -= buffer->timestampCount < 1 ? buffer->timestampCount : 1;
        }
    }

    SignalSema(buffer->semaphore);
    return 1;
}

extern "C" int DIntr();
extern "C" int func_005459B0();
extern "C" int DeleteSema(int);

static inline volatile unsigned int &register32(unsigned int address)
{
    return *reinterpret_cast<volatile unsigned int *>(address);
}

static inline void setDmaControl(unsigned int channel, unsigned int value)
{
    const unsigned int dmaPauseMask = 0x10000;
    DIntr();
    register32(DMA_ENABLE_WRITE) = register32(DMA_ENABLE_READ) | dmaPauseMask;
    register32(channel) = value;
    register32(DMA_ENABLE_WRITE) = register32(DMA_ENABLE_READ) & ~dmaPauseMask;
    func_005459B0();
}

extern "C" int viBufDelete(VideoInputBuffer *buffer)
{
    setDmaControl(DMA_INPUT_CONTROL, DMA_INPUT_CHAIN);
    register32(DMA_INPUT_QUADWORDS) = 0;
    register32(DMA_INPUT_MEMORY_ADDRESS) = 0;
    register32(DMA_INPUT_TAG_ADDRESS) = 0;
    DeleteSema(buffer->semaphore);
    return 1;
}

struct VideoDmaTag
{
    unsigned long long addressAndControl;
    unsigned long long transferData;
};

static inline unsigned int dmaAddress(const void *address)
{
    return reinterpret_cast<unsigned int>(address) & 0x0FFFFFFF;
}

static inline void setVideoDmaTag(VideoDmaTag *tag, unsigned int address, unsigned int id, unsigned int qwords)
{
    tag->addressAndControl = (static_cast<unsigned long long>(address) << 32)
        | (static_cast<unsigned long long>(id) << 28) | qwords;
}

extern "C" int viBufReset(VideoInputBuffer *buffer)
{
    int i;
    buffer->dmaStart = 0;
    buffer->dmaCount = 0;
    buffer->readBytes = 0;
    buffer->active = 1;
    buffer->timestampCount = 0;
    buffer->timestampWrite = 0;

    for (i = 0; i < buffer->timestampCapacity; ++i)
    {
        buffer->timestamps[i].pts = -1;
        buffer->timestamps[i].dts = -1;
        buffer->timestamps[i].position = 0;
        buffer->timestamps[i].length = 0;
    }

    for (i = 0; i < buffer->tagCount; ++i)
    {
        setVideoDmaTag(static_cast<VideoDmaTag *>(buffer->dmaTags) + i,
            dmaAddress(buffer->data + VIDEO_INPUT_BLOCK_SIZE * i), DMA_TAG_REFERENCE, VIDEO_INPUT_BLOCK_SIZE / 16);
    }
    setVideoDmaTag(static_cast<VideoDmaTag *>(buffer->dmaTags) + i, dmaAddress(buffer->dmaTags), DMA_TAG_NEXT, 0);

    register32(DMA_INPUT_QUADWORDS) = 0;
    register32(DMA_INPUT_MEMORY_ADDRESS) = dmaAddress(buffer->data);
    register32(DMA_INPUT_TAG_ADDRESS) = dmaAddress(buffer->dmaTags);
    setDmaControl(DMA_INPUT_CONTROL, DMA_INPUT_CHAIN);
    return 1;
}

extern "C" int viBufStopDMA(VideoInputBuffer *buffer)
{
    WaitSema(buffer->semaphore);
    buffer->active = 0;
    setDmaControl(DMA_INPUT_CONTROL, DMA_INPUT_CHAIN);

    buffer->dmaEnvironment[0] = register32(DMA_INPUT_MEMORY_ADDRESS);
    buffer->dmaEnvironment[1] = register32(DMA_INPUT_TAG_ADDRESS);
    buffer->dmaEnvironment[2] = register32(DMA_INPUT_QUADWORDS);
    buffer->dmaEnvironment[3] = register32(DMA_INPUT_CONTROL);

    // The IPU output FIFO drains before the output DMA channel stops (0x0089B714).
    while (register32(IPU_CONTROL) & 0xF0)
    {
    }

    setDmaControl(DMA_OUTPUT_CONTROL, 0);
    buffer->dmaEnvironment[4] = register32(DMA_OUTPUT_MEMORY_ADDRESS);
    buffer->dmaEnvironment[5] = register32(DMA_OUTPUT_QUADWORDS);
    buffer->dmaEnvironment[6] = register32(DMA_OUTPUT_CONTROL);
    buffer->dmaEnvironment[7] = register32(IPU_BIT_POSITION);
    buffer->dmaEnvironment[8] = register32(IPU_CONTROL);
    SignalSema(buffer->semaphore);
    return 1;
}
extern "C" void ErrMessage(const char *);

extern "C" int viBufAddDMA(VideoInputBuffer *buffer)
{
    const unsigned int dmaStartBit = 0x100;
    unsigned int control;
    unsigned int address;
    int index;
    int consumed;
    int tagCount;
    int updatedChain = 0;
    WaitSema(buffer->semaphore);
    if (!buffer->active)
    {
        ErrMessage("DMA ADD not active\n");
        return 0;
    }

    setDmaControl(DMA_INPUT_CONTROL, DMA_INPUT_CHAIN);
    control = register32(DMA_INPUT_CONTROL);
    tagCount = buffer->tagCount;
    unsigned int endTag = dmaAddress(static_cast<VideoDmaTag *>(buffer->dmaTags) + (tagCount + 1));
    address = register32(DMA_INPUT_MEMORY_ADDRESS);
    index = address == endTag
        ? 0 : (address - reinterpret_cast<unsigned int>(buffer->data)) / VIDEO_INPUT_BLOCK_SIZE;
    consumed = (index + tagCount - buffer->dmaStart) % tagCount;
    buffer->dmaStart = (buffer->dmaStart + consumed) % tagCount;
    buffer->dmaCount -= consumed;

    int firstBlock = (buffer->dmaStart + buffer->dmaCount) % buffer->tagCount;
    int newBlocks = buffer->readBytes / VIDEO_INPUT_BLOCK_SIZE;
    buffer->readBytes %= VIDEO_INPUT_BLOCK_SIZE;
    if (newBlocks > 0)
    {
        int last = (buffer->dmaStart + buffer->dmaCount - 1 + buffer->tagCount) % buffer->tagCount;
        setVideoDmaTag(static_cast<VideoDmaTag *>(buffer->dmaTags) + last,
            reinterpret_cast<unsigned int>(buffer->data + VIDEO_INPUT_BLOCK_SIZE * last), DMA_TAG_REFERENCE, VIDEO_INPUT_BLOCK_SIZE / 16);
        updatedChain = 1;
    }

    index = firstBlock;
    for (int i = 0; i < newBlocks; ++i)
    {
        unsigned long long dataAddress =
            static_cast<unsigned long long>(reinterpret_cast<unsigned int>(buffer->data + VIDEO_INPUT_BLOCK_SIZE * index)) << 32;
        unsigned int id = i == newBlocks - 1 ? 0 : DMA_TAG_REFERENCE;
        VideoDmaTag *tag = static_cast<VideoDmaTag *>(buffer->dmaTags) + index;
        tag->addressAndControl = dataAddress | (static_cast<unsigned long long>(id) << 28) | VIDEO_INPUT_BLOCK_SIZE / 16;
        index = (index + 1) % buffer->tagCount;
    }

    buffer->dmaCount += newBlocks;
    if (buffer->dmaCount)
    {
        if (updatedChain)
            control = (control & 0x0FFFFFFF) | (DMA_TAG_REFERENCE << 28);
        setDmaControl(DMA_INPUT_CONTROL, control | dmaStartBit);
    }
    SignalSema(buffer->semaphore);
    return 1;
}

#define VIDEO_DMA_DATA_ADDRESS(buffer, index) \
    (reinterpret_cast<unsigned int>(buffer->data) + VIDEO_INPUT_BLOCK_SIZE * (index))
#define VIDEO_DMA_WRAP_ADDRESS(buffer, address) \
    (VIDEO_DMA_DATA_ADDRESS(buffer, 0) + (((address) - VIDEO_DMA_DATA_ADDRESS(buffer, 0)) % (VIDEO_INPUT_BLOCK_SIZE * buffer->tagCount)))
#define VIDEO_DMA_INDEX_IN_REGION(index, start, count, size) \
    (0 <= (((index) + (size) - (start)) % (size)) && (((index) + (size) - (start)) % (size)) < (count))

static inline unsigned int videoDmaTagAddress(VideoInputBuffer *buffer, int index)
{
    return dmaAddress(static_cast<VideoDmaTag *>(buffer->dmaTags) + index);
}

static inline int dmaBufferIndex(VideoInputBuffer *buffer, void *address)
{
    if (reinterpret_cast<unsigned int>(address) == videoDmaTagAddress(buffer, buffer->tagCount + 1))
        return 0;
    return (reinterpret_cast<unsigned int>(address) - VIDEO_DMA_DATA_ADDRESS(buffer, 0)) / VIDEO_INPUT_BLOCK_SIZE;
}

extern "C" int viBufRestartDMA(VideoInputBuffer *buffer)
{
    const unsigned int dmaStartBit = 0x100;
    const unsigned int ipuCommand = 0x10002000;
    const int referenceEndTag = 0;
    int bitPosition = buffer->dmaEnvironment[7] & 0x7F;
    int fifoPosition = (buffer->dmaEnvironment[7] >> 16) & 3;
    int fifoCount = (buffer->dmaEnvironment[7] >> 8) & 15;
    unsigned int memoryAddress = buffer->dmaEnvironment[0] - ((fifoPosition + fifoCount) << 4);
    unsigned int qwordCount = buffer->dmaEnvironment[2] + (fifoPosition + fifoCount);
    unsigned int tagAddress = buffer->dmaEnvironment[1];
    unsigned int inputControl = buffer->dmaEnvironment[3] | dmaStartBit;
    int index;
    int nextIndex;
    int tagId;

    WaitSema(buffer->semaphore);

    // Recover the previous DMA tag when the IPU read past a block boundary.
    if (memoryAddress < reinterpret_cast<unsigned int>(buffer->data))
    {
        qwordCount = (VIDEO_DMA_DATA_ADDRESS(buffer, 0) - memoryAddress) >> 4;
        memoryAddress += static_cast<unsigned int>(buffer->tagCount * VIDEO_INPUT_BLOCK_SIZE);
        tagAddress = videoDmaTagAddress(buffer, 0);
        const bool startsAtRingBoundary = buffer->dmaEnvironment[0] == VIDEO_DMA_DATA_ADDRESS(buffer, 0)
            || buffer->dmaEnvironment[0] == VIDEO_DMA_DATA_ADDRESS(buffer, buffer->tagCount);
        tagId = startsAtRingBoundary ? referenceEndTag : DMA_TAG_REFERENCE;
        inputControl = (buffer->dmaEnvironment[3] & 0x0FFFFFFF) | (tagId << 28) | dmaStartBit;

        if (!VIDEO_DMA_INDEX_IN_REGION(0, buffer->dmaStart, buffer->dmaCount, buffer->tagCount))
        {
            buffer->dmaStart = buffer->tagCount - 1;
            ++buffer->dmaCount;
        }
    }
    else if ((index = dmaBufferIndex(buffer, reinterpret_cast<void *>(buffer->dmaEnvironment[0])))
        != (nextIndex = dmaBufferIndex(buffer, reinterpret_cast<void *>(memoryAddress))))
    {
        tagAddress = videoDmaTagAddress(buffer, index);
        qwordCount = (VIDEO_DMA_DATA_ADDRESS(buffer, index) - memoryAddress) >> 4;
        tagId = VIDEO_DMA_WRAP_ADDRESS(buffer, buffer->dmaEnvironment[0])
            == VIDEO_DMA_DATA_ADDRESS(buffer, (buffer->dmaStart + buffer->dmaCount) % buffer->tagCount)
            ? referenceEndTag : DMA_TAG_REFERENCE;
        inputControl = (buffer->dmaEnvironment[3] & 0x0FFFFFFF) | (tagId << 28) | dmaStartBit;

        if (!VIDEO_DMA_INDEX_IN_REGION(nextIndex, buffer->dmaStart, buffer->dmaCount, buffer->tagCount))
        {
            buffer->dmaStart = nextIndex;
            ++buffer->dmaCount;
        }
    }

    if (buffer->dmaEnvironment[4] && buffer->dmaEnvironment[5])
    {
        register32(DMA_OUTPUT_MEMORY_ADDRESS) = buffer->dmaEnvironment[4];
        register32(DMA_OUTPUT_QUADWORDS) = buffer->dmaEnvironment[5];
        setDmaControl(DMA_OUTPUT_CONTROL, buffer->dmaEnvironment[6] | dmaStartBit);
    }

    if (buffer->dmaCount)
    {
        while (static_cast<int>(register32(IPU_CONTROL)) < 0)
        {
        }
        // Clear the IPU bitstream at its saved bit position.
        register32(ipuCommand) = bitPosition;
        while (static_cast<int>(register32(IPU_CONTROL)) < 0)
        {
        }
    }

    register32(DMA_INPUT_MEMORY_ADDRESS) = memoryAddress;
    register32(DMA_INPUT_TAG_ADDRESS) = tagAddress;
    register32(DMA_INPUT_QUADWORDS) = qwordCount;
    if (buffer->dmaCount)
        setDmaControl(DMA_INPUT_CONTROL, inputControl);

    register32(IPU_CONTROL) = buffer->dmaEnvironment[8];
    buffer->active = 1;
    SignalSema(buffer->semaphore);
    return 1;
}

#undef VIDEO_DMA_DATA_ADDRESS
#undef VIDEO_DMA_WRAP_ADDRESS
#undef VIDEO_DMA_INDEX_IN_REGION
