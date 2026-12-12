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
