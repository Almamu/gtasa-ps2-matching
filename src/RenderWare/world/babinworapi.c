#include <rwcore.h>
#include <rpworld.h>

#include <string.h>

extern RwStream *func_00332FE0(RwStream *stream, void *data, RwUInt32 bytes);
extern RwStream *func_00332F40(RwStream *stream, const void *data, RwUInt32 bytes);

extern RwUInt32 lastSeenSectExtraData;
extern RwUInt32 lastSeenWorldExtraData;
extern RwUInt32 lastSeenWorldRightsPluginId;
extern RwUInt32 lastSeenSectRightsPluginId;

static RwModuleInfo binWorldModule;

void *_rpBinaryWorldClose(void *instance, RwInt32 offset, RwInt32 size)
{
    binWorldModule.numInstances--;

    return instance;
}

void *_rpBinaryWorldOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    binWorldModule.numInstances++;

    return instance;
}

RwStream *_rpReadWorldRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size)
{
    if (!func_00332FE0(s, &lastSeenWorldRightsPluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (len == sizeof(RwInt32) * 2)
    {
        if (!func_00332FE0(s, &lastSeenWorldExtraData, sizeof(RwInt32)))
        {
            return NULL;
        }
    }

    return s;
}

RwStream *_rpWriteWorldRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorld *world = (const RpWorld *)obj;

    if (!func_00332F40(s, &world->pipeline->pluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!func_00332F40(s, &world->pipeline->pluginData, sizeof(RwInt32)))
    {
        return NULL;
    }

    return s;
}

RwInt32 _rpSizeWorldRights(const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorld *world = (const RpWorld *)obj;

    if (world->pipeline && world->pipeline->pluginId)
    {
        return sizeof(RwInt32) * 2;
    }

    return 0;
}

RwStream *_rpReadSectRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size)
{
    if (!func_00332FE0(s, &lastSeenSectRightsPluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (len == sizeof(RwInt32) * 2)
    {
        if (!func_00332FE0(s, &lastSeenSectExtraData, sizeof(RwInt32)))
        {
            return NULL;
        }
    }

    return s;
}

RwStream *_rpWriteSectRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorldSector *sector = (const RpWorldSector *)obj;

    if (!func_00332F40(s, &sector->pipeline->pluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!func_00332F40(s, &sector->pipeline->pluginData, sizeof(RwInt32)))
    {
        return NULL;
    }

    return s;
}

RwInt32 _rpSizeSectRights(const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorldSector *sector = (const RpWorldSector *)obj;

    if (sector->pipeline && sector->pipeline->pluginId)
    {
        return sizeof(RwInt32) * 2;
    }

    return 0;
}

enum
{
    rwCHUNKHEADERSIZE = 12
};

typedef struct _rpWorldSector
{
    RwInt32 matListWindowBase;
    RwInt32 numTriangles;
    RwInt32 numVertices;
    RwV3d inf;
    RwV3d sup;
    /* The writer at 0x003754A0 leaves this word reserved. */
    RwInt32 reserved;
    RwInt32 unused;
} _rpWorldSector;

typedef struct _rpPlaneSector
{
    RwInt32 type;
    RwReal value;
    RwBool leftIsWorldSector;
    RwBool rightIsWorldSector;
    RwReal leftValue;
    RwReal rightValue;
} _rpPlaneSector;

_rpWorldSector *_rpWorldSectorChunkInfoRead(RwStream *stream, _rpWorldSector *worldSectorChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
    {
        return NULL;
    }

    memset(worldSectorChunkInfo, 0, sizeof(_rpWorldSector));

    if (RwStreamRead(stream, worldSectorChunkInfo, sizeof(_rpWorldSector)) != sizeof(_rpWorldSector))
    {
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;
    RwStreamSkip(stream, size - sizeof(_rpWorldSector));

    return worldSectorChunkInfo;
}

_rpPlaneSector *_rpPlaneSectorChunkInfoRead(RwStream *stream, _rpPlaneSector *planeSectorChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
    {
        return NULL;
    }

    memset(planeSectorChunkInfo, 0, sizeof(_rpPlaneSector));

    if (RwStreamRead(stream, planeSectorChunkInfo, sizeof(_rpPlaneSector)) != sizeof(_rpPlaneSector))
    {
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;
    RwStreamSkip(stream, size - sizeof(_rpPlaneSector));

    return planeSectorChunkInfo;
}
