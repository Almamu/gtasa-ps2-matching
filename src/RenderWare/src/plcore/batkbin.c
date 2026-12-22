#include "batkreg.h"

RwInt32 _rwPluginRegistryAddPluginStream(RwPluginRegistry *registry, RwUInt32 pluginID,
                                        RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB,
                                        RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwPluginRegEntry *entry = registry->firstRegEntry;
    while (entry && entry->pluginID != pluginID)
        entry = entry->nextRegEntry;
    if (entry)
    {
        entry->readCB = readCB;
        entry->writeCB = writeCB;
        entry->getSizeCB = getSizeCB;
        return entry->offset;
    }
    return -1;
}

RwInt32 _rwPluginRegistryAddPlgnStrmlwysCB(RwPluginRegistry *registry, RwUInt32 pluginID,
                                          RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwPluginRegEntry *entry = registry->firstRegEntry;
    while (entry && entry->pluginID != pluginID)
        entry = entry->nextRegEntry;
    if (entry)
    {
        entry->alwaysCB = alwaysCB;
        return entry->offset;
    }
    return -1;
}

RwInt32 _rwPluginRegistryAddPlgnStrmRightsCB(RwPluginRegistry *registry, RwUInt32 pluginID,
                                           RwPluginDataChunkRightsCallBack rightsCB)
{
    RwPluginRegEntry *entry = registry->firstRegEntry;
    while (entry && entry->pluginID != pluginID)
        entry = entry->nextRegEntry;
    if (entry)
    {
        entry->rightsCB = rightsCB;
        return entry->offset;
    }
    return -1;
}

enum
{
    rwPLUGINCHUNKHEADERSIZE = 12,
    rwPLUGINCHUNKVERSION = 0x36003,
    rwPLUGINCHUNKBUILD = 0xFFFF
};

extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern RwBool _rwStreamReadChunkHeader(RwStream *stream, RwUInt32 *type, RwUInt32 *length, RwUInt32 *version, RwUInt32 *build);

static inline RwInt32 GetPluginDataSize(const RwPluginRegistry *registry, const void *object)
{
    RwInt32 total = 0;
    const RwPluginRegEntry *entry = registry->firstRegEntry;
    while (entry)
    {
        if (entry->getSizeCB)
        {
            RwInt32 length = entry->getSizeCB(object, entry->offset, entry->size);
            if (length > 0)
                total += rwPLUGINCHUNKHEADERSIZE + length;
        }
        entry = entry->nextRegEntry;
    }
    return total;
}

RwInt32 _rwPluginRegistryGetSize(const RwPluginRegistry *registry, const void *object)
{
    return GetPluginDataSize(registry, object);
}

const RwPluginRegistry *_rwPluginRegistryWriteDataChunks(const RwPluginRegistry *registry, RwStream *stream, const void *object)
{
    RwInt32 total = GetPluginDataSize(registry, object);
    RwPluginRegEntry *entry;
    if (!_rwStreamWriteVersionedChunkHeader(stream, rwID_EXTENSION, total, rwPLUGINCHUNKVERSION, rwPLUGINCHUNKBUILD))
        return NULL;

    for (entry = registry->firstRegEntry; entry; entry = entry->nextRegEntry)
    {
        if (entry->getSizeCB && entry->writeCB)
        {
            RwInt32 length = entry->getSizeCB(object, entry->offset, entry->size);
            if (length > 0)
            {
                if (!_rwStreamWriteVersionedChunkHeader(stream, entry->pluginID, length, rwPLUGINCHUNKVERSION, rwPLUGINCHUNKBUILD))
                    return NULL;
                if (!entry->writeCB(stream, length, object, entry->offset, entry->size))
                    return NULL;
            }
        }
    }
    return registry;
}

const RwPluginRegistry *_rwPluginRegistrySkipDataChunks(const RwPluginRegistry *registry, RwStream *stream)
{
    RwUInt32 remaining;
    RwUInt32 length;
    if (!RwStreamFindChunk(stream, rwID_EXTENSION, &remaining, NULL))
        return NULL;

    while (remaining)
    {
        if (!_rwStreamReadChunkHeader(stream, NULL, &length, NULL, NULL))
            return NULL;
        if (!RwStreamSkip(stream, length))
            return NULL;
        remaining -= rwPLUGINCHUNKHEADERSIZE + length;
    }
    return registry;
}

const RwPluginRegistry *_rwPluginRegistryInvokeRights(const RwPluginRegistry *registry, RwUInt32 pluginID,
                                               void *object, RwUInt32 extraData)
{
    RwPluginRegEntry *entry = registry->firstRegEntry;
    while (entry && entry->pluginID != pluginID)
        entry = entry->nextRegEntry;
    if (entry && entry->rightsCB)
    {
        if (!entry->rightsCB(object, entry->offset, entry->size, extraData))
            registry = NULL;
        return registry;
    }
    return NULL;
}

const RwPluginRegistry *_rwPluginRegistryReadDataChunks(const RwPluginRegistry *reg, RwStream *stream, void *object)
{
    RwUInt32 length, version;

    if (!RwStreamFindChunk(stream, rwID_EXTENSION, &length, &version))
    {
        return NULL;
    }

    if ((version >= 0x34000) && (version <= rwPLUGINCHUNKVERSION))
    {
        {
            RwPluginRegEntry *entry;

            while (length > 0)
            {
                RwUInt32 readType, readLength;

                if (!_rwStreamReadChunkHeader(stream, &readType, &readLength, NULL, NULL))
                {
                    return NULL;
                }

                entry = reg->firstRegEntry;
                while (entry)
                {
                    if (entry->pluginID == readType)
                    {
                        break;
                    }

                    entry = entry->nextRegEntry;
                }

                if (entry && entry->readCB)
                {
                    if (!entry->readCB(stream, readLength, object, entry->offset, entry->size))
                    {
                        return NULL;
                    }
                }
                else
                {
                    if (!RwStreamSkip(stream, readLength))
                    {
                        return NULL;
                    }
                }

                length -= readLength + rwPLUGINCHUNKHEADERSIZE;
            }

            entry = reg->firstRegEntry;
            while (entry)
            {
                if (entry->alwaysCB)
                {
                    if (!entry->alwaysCB(object, entry->offset, entry->size))
                    {
                        return NULL;
                    }
                }

                entry = entry->nextRegEntry;
            }
        }

        return reg;
    }

    SetRegistryError(0x80000004);
    return NULL;
}
