#include <rwplcore.h>
#include "bamemory.h"
#include <string.h>

enum
{
    rwCHUNKGROUPMAXNAME = 32,
    rwCHUNKGROUPVERSION = 1,
    rwCHUNKHEADERSIZE = 12,
    rwID_CHUNKGROUPMODULE = 0x412,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwLIBRARYBUILD = 0xFFFF,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTDUR_GLOBAL = 0x40000
};

typedef struct RwChunkGroup
{
    RwChar name[rwCHUNKGROUPMAXNAME + 1];
} RwChunkGroup;

extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern RwChar *_rwStringStreamFindAndRead(RwChar *string, RwStream *stream);
extern RwUInt32 _rwStringStreamGetSize(const RwChar *string);
extern const RwChar *_rwStringStreamWrite(const RwChar *string, RwStream *stream);
/* the chunk group functions, in the original's order: ee-gcc writes the small ones at the end of the file in the
   order of these first declarations */
void *_rwChunkGroupOpen(void *instance, RwInt32 offset, RwInt32 size);
void *_rwChunkGroupClose(void *instance, RwInt32 offset, RwInt32 size);
void RwChunkGroupSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwChunkGroup *RwChunkGroupCreate(void);
RwBool RwChunkGroupDestroy(RwChunkGroup *grp);
RwChunkGroup *RwChunkGroupBeginStreamRead(RwStream *stream);
RwChunkGroup *RwChunkGroupEndStreamRead(RwChunkGroup *grp, RwStream *stream);
const RwChunkGroup *RwChunkGroupBeginStreamWrite(const RwChunkGroup *grp, RwStream *stream);
const RwChunkGroup *RwChunkGroupEndStreamWrite(const RwChunkGroup *grp, RwStream *stream);
RwUInt32 RwChunkGroupStreamGetSize(const RwChunkGroup *grp);
RwChunkGroup *RwChunkGroupSetName(RwChunkGroup *grp, const RwChar *name);


#define RwStreamWriteChunkHeader(stream, type, size) \
    _rwStreamWriteVersionedChunkHeader(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)

/* the module's globals are just its free list */
#define RWCHUNKGROUPFREELIST (*RWPLUGINOFFSET(RwFreeList *, RwEngineInstance, chunkGroupModule.globalsOffset))

RwModuleInfo chunkGroupModule;

RwInt32 _rwChunkGroupFListBlockSize = 16;
RwInt32 _rwChunkGroupFListPreallocBlocks = 1;
/* (0x825060) */
RwFreeList _rwChunkGroupFList;

void *_rwChunkGroupOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    chunkGroupModule.globalsOffset = offset;

    RWCHUNKGROUPFREELIST =
        RwFreeListCreateAndPreallocateSpace(sizeof(RwChunkGroup), _rwChunkGroupFListBlockSize, sizeof(RwInt32),
                                            _rwChunkGroupFListPreallocBlocks, &_rwChunkGroupFList,
                                            rwMEMHINTDUR_GLOBAL | rwID_CHUNKGROUPMODULE);
    if (!RWCHUNKGROUPFREELIST)
    {
        return NULL;
    }

    chunkGroupModule.numInstances++;

    return instance;
}

void *_rwChunkGroupClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWCHUNKGROUPFREELIST)
    {
        RwFreeListDestroy(RWCHUNKGROUPFREELIST);
    }

    chunkGroupModule.numInstances--;

    return instance;
}

void RwChunkGroupSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwChunkGroupFListBlockSize = blockSize;
    _rwChunkGroupFListPreallocBlocks = numBlocksToPrealloc;
}

static inline RwChunkGroup *ChunkGroupCreate(void)
{
    RwChunkGroup *grp;

    grp = (RwChunkGroup *)RWSRCGLOBAL(memoryAlloc)(RWCHUNKGROUPFREELIST, rwMEMHINTDUR_EVENT | rwID_CHUNKGROUPMODULE);
    if (grp)
    {
        memset(grp, 0, sizeof(RwChunkGroup));
    }

    return grp;
}

static inline RwBool ChunkGroupDestroy(RwChunkGroup *grp)
{
    if (grp)
    {
        RWSRCGLOBAL(memoryFree)(RWCHUNKGROUPFREELIST, grp);
    }

    return TRUE;
}

RwChunkGroup *RwChunkGroupCreate(void)
{
    return ChunkGroupCreate();
}

RwBool RwChunkGroupDestroy(RwChunkGroup *grp)
{
    return ChunkGroupDestroy(grp);
}

RwChunkGroup *RwChunkGroupBeginStreamRead(RwStream *stream)
{
    RwChunkGroup *grp;
    RwInt32 version;

    grp = ChunkGroupCreate();
    if (grp)
    {
        if (RwStreamReadInt32(stream, &version, sizeof(RwInt32)) != stream ||
            _rwStringStreamFindAndRead(grp->name, stream) != grp->name)
        {
            ChunkGroupDestroy(grp);
            return NULL;
        }
    }

    return grp;
}

RwChunkGroup *RwChunkGroupEndStreamRead(RwChunkGroup *grp, RwStream *stream)
{
    return grp;
}

const RwChunkGroup *RwChunkGroupBeginStreamWrite(const RwChunkGroup *grp, RwStream *stream)
{
    RwUInt32 size;
    RwInt32 version;

    size = RwChunkGroupStreamGetSize(grp);
    if (RwStreamWriteChunkHeader(stream, rwID_CHUNKGROUPSTART, size) != stream)
    {
        return NULL;
    }

    version = rwCHUNKGROUPVERSION;
    if (RwStreamWriteInt32(stream, &version, sizeof(RwInt32)) != stream)
    {
        return NULL;
    }

    if (_rwStringStreamWrite(grp->name, stream) != grp->name)
    {
        return NULL;
    }

    return grp;
}

const RwChunkGroup *RwChunkGroupEndStreamWrite(const RwChunkGroup *grp, RwStream *stream)
{
    if (RwStreamWriteChunkHeader(stream, rwID_CHUNKGROUPEND, 0) != stream)
    {
        return NULL;
    }

    return grp;
}

RwUInt32 RwChunkGroupStreamGetSize(const RwChunkGroup *grp)
{
    return _rwStringStreamGetSize(grp->name) + rwCHUNKHEADERSIZE + sizeof(RwInt32);
}

RwChunkGroup *RwChunkGroupSetName(RwChunkGroup *grp, const RwChar *name)
{
    if (name)
    {
        if ((RwInt32)rwstrlen(name) >= rwCHUNKGROUPMAXNAME)
        {
            return NULL;
        }

        rwstrcpy(grp->name, name);
    }
    else
    {
        grp->name[0] = '\0';
    }

    return grp;
}
