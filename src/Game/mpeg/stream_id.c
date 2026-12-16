#include <libmpeg.h>
#include <eekernel.h>

typedef struct MpegStreamIdFormat
{
    unsigned long id;
    unsigned long mask;
} MpegStreamIdFormat;

/* The program stream ID table shared with the demultiplexer at 0x00895D30. */
static MpegStreamIdFormat _strmap[] =
{
    { 0xE000000000UL, 0xFF00000000UL },
    { 0xBDFFC00000UL, 0xFFFFFFFFFFUL },
    { 0xBDFFA00000UL, 0xFFFFFFFFFFUL },
    { 0xBDFFA10000UL, 0xFFFFFFFFFFUL },
    { 0xBDFF900000UL, 0xFFFFFFFFFFUL },
    { 0xC000000000UL, 0xFF00000000UL },
    { 0xBD80000000UL, 0xFFFF000000UL },
    { 0xBDA0000000UL, 0xFFFF000000UL },
    { 0xBD88000000UL, 0xFFFF000000UL },
    { 0xBD90000000UL, 0xFFFF000000UL }
};

/* the stream type and channel of a stream ID (the stream_id, and for private stream 1 its sub-stream ID, as
   _sceMpegType2id makes them); 0 for an ID no type has */
int _sceMpegId2type(int *type, int *channel, unsigned long id)
{
    int found = 0;
    int index;

    for (index = 0; index < sizeof(_strmap) / sizeof(_strmap[0]) && !found; index++)
    {
        unsigned long masked;
        unsigned long streamId;
        long channelMask;

        switch (_strmap[index].mask)
        {
        case 0xFFFFFFFFFFUL:
            masked = id & 0xFFFFFF0000UL;
            if (masked == _strmap[index].id)
            {
                *type = index;
                *channel = id & 0xFFFF;
                found = 1;
            }
            break;
        case 0xFFFF000000UL:
            streamId = _strmap[index].id;
            switch (streamId)
            {
            case 0xBD20000000UL:
                masked = id & 0xFFE0000000UL;
                channelMask = 31;
                break;
            case 0xBD80000000UL:
            case 0xBD88000000UL:
            case 0xBD90000000UL:
            case 0xBDA0000000UL:
                masked = id & 0xFFF8000000UL;
                channelMask = 7;
                break;
            default:
                masked = id & 0xFFFF000000UL;
                channelMask = 0;
                break;
            }
            if (masked == streamId)
            {
                *type = index;
                *channel = (id >> 24) & channelMask;
                found = 1;
            }
            break;
        case 0xFF00000000UL:
            streamId = _strmap[index].id;
            if (streamId == 0xE000000000UL)
            {
                masked = id & 0xF000000000UL;
                channelMask = 15;
            }
            else if (streamId == 0xC000000000UL)
            {
                masked = id & 0xE000000000UL;
                channelMask = 31;
            }
            else
            {
                masked = id & _strmap[index].mask;
                channelMask = 0;
            }
            if (masked == streamId)
            {
                *type = index;
                *channel = (id >> 32) & channelMask;
                found = 1;
            }
            break;
        }
    }
    return found;
}

inline unsigned long _sceMpegType2id(unsigned int type, int channel)
{
    unsigned long id = 0;
    int shift = 0;

    if (type < sizeof(_strmap) / sizeof(_strmap[0]))
    {
        switch (_strmap[type].mask)
        {
        case 0xFFFFFFFFFFUL:
            shift = 0;
            break;
        case 0xFFFF000000UL:
            shift = 24;
            break;
        case 0xFF00000000UL:
            shift = 32;
            break;
        default:
            return 0;
        }

        id = _strmap[type].id | ((unsigned long)channel << shift);
    }

    return id;
}

typedef struct MpegStreamCallbackEntry
{
    unsigned long id;
    unsigned long mask;
    sceMpegCallback function;
    void *data;
    void *moduleGp;
} MpegStreamCallbackEntry;

typedef struct MpegStreamCallbackState
{
    char decoder[0x60];
    MpegStreamCallbackEntry *entries;
    int count;
} MpegStreamCallbackState;

sceMpegCallback sceMpegAddStrCallback(sceMpeg *mpeg, sceMpegStrType type, int channel,
                                     sceMpegCallback function, void *data)
{
    MpegStreamCallbackState *state = mpeg->sys;
    MpegStreamCallbackEntry *entries = state->entries;
    sceMpegCallback previous = 0;
    unsigned long id = _sceMpegType2id(type, channel);
    int index;

    for (index = 0; index < state->count; ++index)
    {
        if (id == entries[index].id)
        {
            previous = entries[index].function;
            break;
        }
    }
    if (index < 64)
    {
        entries[index].id = id;
        entries[index].function = function;
        entries[index].data = data;
        entries[index].mask = _strmap[type].mask;
        entries[index].moduleGp = GetGp(); /* TODO(#945): Replace the SDK inline-assembly GP read. */
        ++state->count;
    }

    return previous;
}
