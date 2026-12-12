struct MovieReadRing
{
    unsigned char data[0x50000];
    int put;
    int count;
    int size;
};

extern "C" void *memcpy(void *, const void *, unsigned int);

extern "C" int copy2area(unsigned char *firstDestination, int firstCapacity, unsigned char *secondDestination,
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

extern "C" void readBufCreate(MovieReadRing *ring)
{
    ring->put = ring->count = 0;
    ring->size = sizeof(ring->data);
}

extern "C" void readBufDelete(MovieReadRing *)
{
}

extern "C" int readBufBeginPut(MovieReadRing *ring, unsigned char **destination)
{
    int available = ring->size - ring->count;
    if (available)
        *destination = ring->data + ring->put;
    return available;
}

extern "C" int readBufEndPut(MovieReadRing *ring, int size)
{
    int available = ring->size - ring->count;
    int written = size < available ? size : available;
    ring->put = (ring->put + written) % ring->size;
    ring->count += written;
    return written;
}

extern "C" int readBufBeginGet(MovieReadRing *ring, unsigned char **source)
{
    if (ring->count)
        *source = ring->data + (ring->put - ring->count + ring->size) % ring->size;
    return ring->count;
}

extern "C" int readBufEndGet(MovieReadRing *ring, int size)
{
    int consumed = size < ring->count ? size : ring->count;
    ring->count -= consumed;
    return consumed;
}

struct MpegDecoder;
struct AudioDecoder;
struct MoviePlaybackWork;

struct MpegStreamPacket
{
    int callbackType;
    const unsigned char *header;
    const unsigned char *data;
    unsigned int length;
    long long pts;
    long long dts;
};

extern MoviePlaybackWork *D_0066CC54;

extern "C" int audioDecSendToIOP(AudioDecoder *);
extern "C" void audioDecBeginPut(AudioDecoder *, unsigned char **, int *, unsigned char **, int *);
extern "C" void audioDecEndPut(AudioDecoder *, int);
extern "C" int copy2area(unsigned char *, int, unsigned char *, int,
                          const unsigned char *, int, const unsigned char *, int);

static inline AudioDecoder *movieAudioDecoder()
{
    // The movie work area stores its audio decoder at this offset (0x0089A950).
    const unsigned int audioDecoderOffset = 0x673038;
    return reinterpret_cast<AudioDecoder *>(reinterpret_cast<unsigned char *>(D_0066CC54) + audioDecoderOffset);
}

extern "C" void proceedAudio()
{
    audioDecSendToIOP(movieAudioDecoder());
}

extern "C" int pcmCallback(MpegDecoder *, MpegStreamPacket *packet, void *data)
{
    // Skip the private stream header before handing the PCM data to the decoder.
    const int privateStreamHeaderSize = 4;
    MovieReadRing *ring = static_cast<MovieReadRing *>(data);
    const unsigned char *secondSource = ring->data;
    const unsigned char *firstSource = packet->data + privateStreamHeaderSize;
    if (firstSource >= ring->data + ring->size)
        firstSource -= ring->size;

    int length = packet->length - privateStreamHeaderSize;
    int tail = ring->data + ring->size - firstSource;
    int firstSize = tail > length ? length : tail;

    unsigned char *firstDestination, *secondDestination;
    int firstCapacity, secondCapacity;
    audioDecBeginPut(movieAudioDecoder(), &firstDestination, &firstCapacity, &secondDestination, &secondCapacity);
    int copied = copy2area(firstDestination, firstCapacity, secondDestination, secondCapacity,
        firstSource, firstSize, secondSource, length - firstSize);
    audioDecEndPut(movieAudioDecoder(), copied);
    return copied > 0;
}
