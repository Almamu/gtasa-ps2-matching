typedef struct MpegWorkArea
{
    unsigned char *base;
    unsigned int capacity;
    unsigned char *next;
    unsigned char *dynamicStart;
} MpegWorkArea;

void _sceMpegAlalcInit(MpegWorkArea *area, unsigned char *base, unsigned int capacity)
{
    area->base = base;
    area->capacity = capacity;
    area->next = base;
    area->dynamicStart = base;
}

void _sceMpegAlalcSetDynamic(MpegWorkArea *area)
{
    area->dynamicStart = area->next;
}

void _sceMpegAlalcFree(MpegWorkArea *area)
{
    area->next = area->dynamicStart;
}

static const char workAreaTooSmall[] = "work area size is too small";

struct MpegErrorState;
extern void _sceMpegError(struct MpegErrorState *decoder, const char *message);

void *_sceMpegAlalcAlloc(struct MpegErrorState *decoder, MpegWorkArea *area, unsigned int size, unsigned int alignment)
{
    unsigned int aligned = ((unsigned int)area->next + alignment - 1) / alignment * alignment;
    unsigned int next = aligned + size;
    unsigned int end = (unsigned int)area->base + area->capacity;

    if (next > end)
    {
        _sceMpegError(decoder, workAreaTooSmall);
        return 0;
    }

    area->next = (unsigned char *)next;
    return (void *)aligned;
}

unsigned int _sceMpegAlalcReset(MpegWorkArea *area)
{
    return (unsigned int)area->base + area->capacity - (unsigned int)area->next;
}
