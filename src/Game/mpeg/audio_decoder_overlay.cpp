struct AudioStreamHeader
{
    unsigned char id[4];
    int size;
    int type;
    int sampleRate;
    int channels;
    int interleaveSize;
    int loopStart;
    int loopEnd;
};

struct AudioStreamBody
{
    unsigned char id[4];
    int size;
};

struct AudioDecoder
{
    int state;
    AudioStreamHeader header;
    AudioStreamBody body;
    int headerBytes;
    unsigned char *data;
    int put;
    int count;
    int size;
    int totalBytes;
    int iopBuffer;
    int iopBufferSize;
    int iopLastPosition;
    int iopPausePosition;
    int totalBytesSent;
    int iopSilence;
};

enum
{
    AUDIO_INIT = 0,
    AUDIO_PRESET = 1,
    AUDIO_PLAY = 2,
    AUDIO_PAUSE = 3,
    AUDIO_HEADER_SIZE = sizeof(AudioStreamHeader) + sizeof(AudioStreamBody),
    AUDIO_DMA_UNIT_SIZE = 1024,
    AUDIO_DMA_CHANNEL = 0,
    AUDIO_IOP_SERVER = 1,
    AUDIO_BLOCK_TRANSFER = 0x80E0,
    AUDIO_WRITE_FROM_LOOP = 0x13,
    AUDIO_SET_PARAMETER = 0x8010,
    AUDIO_MASTER_LEFT = 0x980,
    AUDIO_MASTER_RIGHT = 0xA80,
    AUDIO_INPUT_LEFT = 0xF80,
    AUDIO_INPUT_RIGHT = 0x1080,
    AUDIO_CHANNEL_VOLUME_MAX = 0x7FFF
};

extern "C" int sceSdRemote(int, int, ...);
extern "C" int sceSifFreeIopHeap(void *);
extern "C" void audioDecReset(AudioDecoder *);
extern "C" void changeInputVolume(unsigned int);

extern "C" int sceSifAllocIopHeap(int);

extern "C" int printf(const char *, ...);

extern "C" unsigned char *gMoviePlaybackWork;

extern "C" void *memset(void *, int, unsigned int);

extern "C" void changeMasterVolume(unsigned int value);
extern "C" int sendToIOP(int destination, const unsigned char *source, int size);

extern "C" int audioDecCreate(AudioDecoder *decoder, unsigned char *buffer, int bufferSize, int iopBufferSize)
{
    const int silenceSize = 0x800;
    const unsigned int masterVolume = 0x3FFF;

    decoder->state = AUDIO_INIT;
    decoder->headerBytes = 0;
    decoder->data = buffer;
    decoder->put = 0;
    decoder->count = 0;
    decoder->size = bufferSize;
    decoder->totalBytes = 0;
    decoder->totalBytesSent = 0;
    decoder->iopBufferSize = iopBufferSize;
    decoder->iopLastPosition = 0;
    decoder->iopPausePosition = 0;

    decoder->iopBuffer = sceSifAllocIopHeap(iopBufferSize);
    if (decoder->iopBuffer < 0)
    {
        printf("Cannot allocate IOP memory\n");
        return 0;
    }
    printf("IOP memory 0x%08x(size:%d) is allocated\n", decoder->iopBuffer, iopBufferSize);

    decoder->iopSilence = sceSifAllocIopHeap(silenceSize);
    if (decoder->iopSilence < 0)
    {
        printf("Cannot allocate IOP memory\n");
        return 0;
    }
    printf("IOP memory 0x%08x(size:%d) is allocated\n", decoder->iopSilence, silenceSize);

    memset(gMoviePlaybackWork, 0, silenceSize);
    sendToIOP(decoder->iopSilence, gMoviePlaybackWork, silenceSize);
    changeMasterVolume(masterVolume);
    return 1;
}

extern "C" int audioDecDelete(AudioDecoder *decoder)
{
    sceSifFreeIopHeap(reinterpret_cast<void *>(decoder->iopBuffer));
    sceSifFreeIopHeap(reinterpret_cast<void *>(decoder->iopSilence));
    audioDecReset(decoder);
    return 1;
}

extern "C" void audioDecResume(AudioDecoder *decoder)
{
    changeInputVolume(AUDIO_CHANNEL_VOLUME_MAX);
    sceSdRemote(AUDIO_IOP_SERVER, AUDIO_BLOCK_TRANSFER, AUDIO_DMA_CHANNEL, AUDIO_WRITE_FROM_LOOP,
        decoder->iopBuffer, (decoder->iopBufferSize / AUDIO_DMA_UNIT_SIZE) * AUDIO_DMA_UNIT_SIZE,
        decoder->iopBuffer + decoder->iopPausePosition);
    decoder->state = AUDIO_PLAY;
}

extern "C" void audioDecReset(AudioDecoder *decoder)
{
    const int audioStopTransfer = 2;
    const int audioVoiceTransfer = 0x80D0;
    const int audioVoiceWriteDMA = 0;
    const int spuSilenceAddress = 0x4000;
    const int silenceSize = 0x800;

    decoder->state = AUDIO_PAUSE;
    changeInputVolume(0);
    int position = sceSdRemote(AUDIO_IOP_SERVER, AUDIO_BLOCK_TRANSFER, AUDIO_DMA_CHANNEL,
        audioStopTransfer, 0, 0) & 0x00FFFFFF;
    decoder->iopPausePosition = position - decoder->iopBuffer;
    sceSdRemote(AUDIO_IOP_SERVER, audioVoiceTransfer, AUDIO_DMA_CHANNEL, audioVoiceWriteDMA,
        decoder->iopSilence, spuSilenceAddress, silenceSize);

    decoder->state = AUDIO_INIT;
    decoder->headerBytes = 0;
    decoder->put = 0;
    decoder->count = 0;
    decoder->totalBytes = 0;
    decoder->totalBytesSent = 0;
    decoder->iopLastPosition = 0;
    decoder->iopPausePosition = 0;
}

extern "C" void audioDecBeginPut(AudioDecoder *decoder, unsigned char **first, int *firstLength,
                                 unsigned char **second, int *secondLength)
{
    if (decoder->state == AUDIO_INIT)
    {
        *first = reinterpret_cast<unsigned char *>(&decoder->header) + decoder->headerBytes;
        *firstLength = AUDIO_HEADER_SIZE - decoder->headerBytes;
        *second = decoder->data;
        *secondLength = decoder->size;
        return;
    }

    int length = decoder->size - decoder->count;
    if (decoder->size - decoder->put >= length)
    {
        *first = decoder->data + decoder->put;
        *firstLength = length;
        *second = 0;
        *secondLength = 0;
    }
    else
    {
        *first = decoder->data + decoder->put;
        *firstLength = decoder->size - decoder->put;
        *second = decoder->data;
        *secondLength = length - (decoder->size - decoder->put);
    }
}

extern "C" void audioDecEndPut(AudioDecoder *decoder, int size)
{
    if (decoder->state == AUDIO_INIT)
    {
        unsigned int headerSpace = AUDIO_HEADER_SIZE - decoder->headerBytes;
        int headerAdded = headerSpace < static_cast<unsigned int>(size) ? headerSpace : size;
        decoder->headerBytes += headerAdded;
        if (static_cast<unsigned int>(decoder->headerBytes) >= AUDIO_HEADER_SIZE)
        {
            decoder->state = AUDIO_PRESET;
            printf("-------- audio information --------------------\n");
            printf("[%c%c%c%c]\n"
                   "header size:                            %d\n"
                   "type(0:PCM big, 1:PCM little, 2:ADPCM): %d\n"
                   "sampling rate:                          %dHz\n"
                   "channels:                               %d\n"
                   "interleave size:                        %d\n"
                   "interleave start block address:         %d\n"
                   "interleave end block address:           %d\n",
                   decoder->header.id[0], decoder->header.id[1], decoder->header.id[2], decoder->header.id[3],
                   decoder->header.size, decoder->header.type, decoder->header.sampleRate, decoder->header.channels,
                   decoder->header.interleaveSize, decoder->header.loopStart, decoder->header.loopEnd);
            printf("[%c%c%c%c]\n"
                   "data size:                              %d\n",
                   decoder->body.id[0], decoder->body.id[1], decoder->body.id[2], decoder->body.id[3],
                   decoder->body.size);
        }
        size -= headerAdded;
    }

    decoder->put = (decoder->put + size) % decoder->size;
    decoder->count += size;
    decoder->totalBytes += size;
}

extern "C" int audioDecIsPreset(AudioDecoder *decoder)
{
    return decoder->totalBytesSent >= decoder->iopBufferSize;
}

extern "C" int sendToIOP2area(int firstDestination, int firstCapacity, int secondDestination, int secondCapacity,
                             unsigned char *firstSource, int firstSize, unsigned char *secondSource, int secondSize);

extern "C" void iopGetArea(int *first, int *firstLength, int *second, int *secondLength,
                           AudioDecoder *decoder, int playbackPosition);
extern "C" int audioDecSendToIOP(AudioDecoder *decoder)
{
    const int audioBlockTransferStatus = 0x8100;
    int firstDestination, secondDestination, firstCapacity, secondCapacity;
    int sent = 0;

    switch (decoder->state)
    {
    case AUDIO_INIT:
        return 0;
    case AUDIO_PRESET:
        firstDestination = decoder->iopBuffer + decoder->totalBytesSent % decoder->iopBufferSize;
        firstCapacity = decoder->iopBufferSize - decoder->totalBytesSent;
        secondDestination = 0;
        secondCapacity = 0;
        break;
    case AUDIO_PLAY:
    {
        int position = (sceSdRemote(AUDIO_IOP_SERVER, audioBlockTransferStatus, AUDIO_DMA_CHANNEL)
            & 0x00FFFFFF) - decoder->iopBuffer;
        iopGetArea(&firstDestination, &firstCapacity, &secondDestination, &secondCapacity, decoder, position);
        break;
    }
    case AUDIO_PAUSE:
        return 0;
    }

    unsigned char *firstSource = decoder->data + (decoder->put - decoder->count + decoder->size) % decoder->size;
    unsigned char *secondSource = decoder->data;
    int ready = (decoder->count / AUDIO_DMA_UNIT_SIZE) * AUDIO_DMA_UNIT_SIZE;
    int firstSize = decoder->data + decoder->size - firstSource;
    if (ready < firstSize)
        firstSize = ready;
    int secondSize = ready - firstSize;
    if (firstCapacity + secondCapacity >= AUDIO_DMA_UNIT_SIZE && firstSize + secondSize >= AUDIO_DMA_UNIT_SIZE)
    {
        sent = sendToIOP2area(firstDestination, firstCapacity, secondDestination, secondCapacity,
            firstSource, firstSize, secondSource, secondSize);
    }

    decoder->count -= sent;
    decoder->totalBytesSent += sent;
    decoder->iopLastPosition = (decoder->iopLastPosition + sent) % decoder->iopBufferSize;
    return sent;
}

extern "C" void iopGetArea(int *first, int *firstLength, int *second, int *secondLength,
                           AudioDecoder *decoder, int playbackPosition)
{
    int length = (playbackPosition + decoder->iopBufferSize - decoder->iopLastPosition - AUDIO_DMA_UNIT_SIZE)
        % decoder->iopBufferSize;
    length = (length / AUDIO_DMA_UNIT_SIZE) * AUDIO_DMA_UNIT_SIZE;
    if (decoder->iopBufferSize - decoder->iopLastPosition >= length)
    {
        *first = decoder->iopBuffer + decoder->iopLastPosition;
        *firstLength = length;
        *second = 0;
        *secondLength = 0;
    }
    else
    {
        *first = decoder->iopBuffer + decoder->iopLastPosition;
        *firstLength = decoder->iopBufferSize - decoder->iopLastPosition;
        *second = decoder->iopBuffer;
        *secondLength = length - (decoder->iopBufferSize - decoder->iopLastPosition);
    }
}

struct AudioSifDmaTransfer
{
    const unsigned char *source;
    unsigned int destination;
    int size;
    unsigned int mode;
};

extern "C" int sendToIOP2area(int firstDestination, int firstCapacity, int secondDestination, int secondCapacity,
                             unsigned char *firstSource, int firstSize, unsigned char *secondSource, int secondSize)
{
    if (firstCapacity + secondCapacity < firstSize + secondSize)
    {
        int excess = firstSize + secondSize - (firstCapacity + secondCapacity);
        if (excess >= secondSize)
        {
            firstSize -= excess - secondSize;
            secondSize = 0;
        }
        else
        {
            secondSize -= excess;
        }
    }

    if (firstSize >= firstCapacity)
    {
        sendToIOP(firstDestination, firstSource, firstCapacity);
        sendToIOP(secondDestination, firstSource + firstCapacity, firstSize - firstCapacity);
        sendToIOP(secondDestination + firstSize - firstCapacity, secondSource, secondSize);
    }
    else if (secondSize >= firstCapacity - firstSize)
    {
        sendToIOP(firstDestination, firstSource, firstSize);
        sendToIOP(firstDestination + firstSize, secondSource, firstCapacity - firstSize);
        sendToIOP(secondDestination, secondSource + firstCapacity - firstSize,
            secondSize - (firstCapacity - firstSize));
    }
    else
    {
        sendToIOP(firstDestination, firstSource, firstSize);
        sendToIOP(firstDestination + firstSize, secondSource, secondSize);
    }
    return firstSize + secondSize;
}

extern "C" void FlushCache(int);

extern "C" unsigned int sceSifSetDma(AudioSifDmaTransfer *, int);

extern "C" int sceSifDmaStat(unsigned int);

extern "C" int sendToIOP(int destination, const unsigned char *source, int size)
{
    if (size <= 0)
        return 0;

    AudioSifDmaTransfer transfer;
    transfer.source = source;
    transfer.destination = destination;
    transfer.size = size;
    transfer.mode = 0;
    FlushCache(0);

    unsigned int id = sceSifSetDma(&transfer, 1);
    while (sceSifDmaStat(id) >= 0)
    {
    }
    return size;
}

extern "C" void changeMasterVolume(unsigned int value)
{
    for (int core = 0; core < 2; ++core)
    {
        sceSdRemote(AUDIO_IOP_SERVER, AUDIO_SET_PARAMETER, AUDIO_MASTER_LEFT | core, value);
        sceSdRemote(AUDIO_IOP_SERVER, AUDIO_SET_PARAMETER, AUDIO_MASTER_RIGHT | core, value);
    }
}

extern "C" void changeInputVolume(unsigned int value)
{
    sceSdRemote(AUDIO_IOP_SERVER, AUDIO_SET_PARAMETER, AUDIO_INPUT_LEFT, value);
    sceSdRemote(AUDIO_IOP_SERVER, AUDIO_SET_PARAMETER, AUDIO_INPUT_RIGHT, value);
}
