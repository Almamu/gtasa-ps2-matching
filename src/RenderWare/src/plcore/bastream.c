#include <rwplcore.h>

#include <string.h>

typedef struct rwStreamGlobals { RwFreeList *streamFreeList; } rwStreamGlobals;

enum
{
    SEEK_CUR = 1,
    rwID_COREPLUGIN = 1,
    rwID_STREAMMODULE = 0x404,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwMEMHINTFLAG_RESIZABLE = 0x1000000,
    rwSTREAMSTACKSIZE = 0x200,
    E_RW_BADOPEN = 0x80000002,
    E_RW_ENDOFSTREAM = 0x5,
    E_RW_INVSTREAMACCESSTYPE = 0xD,
    E_RW_INVSTREAMTYPE = 0xE,
    E_RW_NOMEM = 0x80000013,
    E_RW_READ = 0x8000001A,
    E_RW_WRITE = 0x8000001C
};

extern RwModuleInfo streamModule;
extern RwInt32 _rwStreamFreeListBlockSize;
extern RwInt32 _rwStreamFreeListPreallocBlocks;
extern RwFreeList _rwStreamFreeList;

extern RwFreeList *func_00335D38(RwInt32 size, RwInt32 entries, RwInt32 alignment, RwInt32 preallocate,
                                 RwFreeList *storage, RwUInt32 hint);
extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);

#define SetStreamError(args) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_COREPLUGIN; \
        error.errorCode = func_003331D8 args; \
        func_003332A0(&error); \
    } while (0)

#define RwFopen(_name, _mode) (RWSRCGLOBAL(fileFuncs).rwfopen(_name, _mode))
#define RwFclose(_fptr) (RWSRCGLOBAL(fileFuncs).rwfclose(_fptr))
#define RwFread(_addr, _size, _count, _fptr) (RWSRCGLOBAL(fileFuncs).rwfread(_addr, _size, _count, _fptr))
#define RwFwrite(_addr, _size, _count, _fptr) (RWSRCGLOBAL(fileFuncs).rwfwrite(_addr, _size, _count, _fptr))
#define RwFeof(_fptr) (RWSRCGLOBAL(fileFuncs).rwfeof(_fptr))
#define RwFseek(_fptr, _offset, _origin) (RWSRCGLOBAL(fileFuncs).rwfseek(_fptr, _offset, _origin))
#define RwFtell(_fptr) (RWSRCGLOBAL(fileFuncs).rwftell(_fptr))

#define RWSTREAMGLOBAL(var) (RWPLUGINOFFSET(rwStreamGlobals, RwEngineInstance, streamModule.globalsOffset)->var)

/* A pointer the file functions take without const (libGTASA's DWARF declares it in bastream.cpp; Android's bastream.h
   has it) */
typedef union _rwvoidptr _rwvoidptr;

union _rwvoidptr
{
    const void *constvoidptr;
    void *voidptr;
};

void RwStreamSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwStreamFreeListBlockSize = blockSize;
    _rwStreamFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rwStreamModuleOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    streamModule.globalsOffset = offset;

    RWSTREAMGLOBAL(streamFreeList) =
        func_00335D38(sizeof(RwStream), _rwStreamFreeListBlockSize, sizeof(RwUInt32),
                                            _rwStreamFreeListPreallocBlocks, &_rwStreamFreeList,
                                            rwID_STREAMMODULE | rwMEMHINTDUR_GLOBAL);
    if (!RWSTREAMGLOBAL(streamFreeList))
    {
        return NULL;
    }

    streamModule.numInstances++;

    return instance;
}

void *_rwStreamModuleClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWSTREAMGLOBAL(streamFreeList))
    {
        RwFreeListDestroy(RWSTREAMGLOBAL(streamFreeList));
    }

    streamModule.numInstances--;

    return instance;
}

static inline RwStream *StreamFileInitialize(RwStream *stream, const void *pData)
{
    _rwvoidptr voidptr;

    /* the file functions take a non-const pointer */
    voidptr.constvoidptr = pData;

    /* RwFtell fails on a handle that isn't an open file */
    if (RwFtell(voidptr.voidptr) == -1)
    {
        return NULL;
    }

    stream->Type.file.fpFile = voidptr.voidptr;

    return stream;
}

extern const RwChar D_00667920[]; // "rb"
extern const RwChar D_00667928[]; // "wb"
extern const RwChar D_00667930[]; // "ab"

static inline RwStream *StreamFileNameInitialize(RwStream *stream, RwStreamAccessType accessType, const void *pData)
{
    RwStream *result = NULL;
    void *fp = NULL;
    const RwChar *cpFile = (const RwChar *)pData;

    switch (accessType)
    {
    case rwSTREAMREAD:
        fp = RwFopen(cpFile, D_00667920);
        break;
    case rwSTREAMWRITE:
        fp = RwFopen(cpFile, D_00667928);
        break;
    case rwSTREAMAPPEND:
        fp = RwFopen(cpFile, D_00667930);
        break;
    default:
        SetStreamError((E_RW_INVSTREAMACCESSTYPE));
        break;
    }

    if (fp)
    {
        stream->Type.file.fpFile = fp;
        result = stream;
    }
    else
    {
        SetStreamError((E_RW_BADOPEN, cpFile));
    }

    return result;
}

static inline RwStream *StreamMemoryInitialize(RwStream *stream, RwStreamAccessType accessType, const void *pData)
{
    const RwMemory *mepMem = (const RwMemory *)pData;
    RwStream *result = NULL;

    switch (accessType)
    {
    case rwSTREAMREAD:
        stream->Type.memory.position = 0;
        stream->Type.memory.nSize = mepMem->length;
        stream->Type.memory.memBlock = mepMem->start;
        result = stream;
        break;
    case rwSTREAMWRITE:
        /* the block is allocated on the first write */
        stream->Type.memory.position = 0;
        stream->Type.memory.nSize = 0;
        stream->Type.memory.memBlock = NULL;
        result = stream;
        break;
    case rwSTREAMAPPEND:
        stream->Type.memory.position = mepMem->length;
        stream->Type.memory.nSize = mepMem->length;
        stream->Type.memory.memBlock = mepMem->start;
        result = stream;
        break;
    default:
        SetStreamError((E_RW_INVSTREAMACCESSTYPE));
        break;
    }

    return result;
}

static inline RwStream *StreamCustomInitialize(RwStream *stream, const void *pData)
{
    memcpy(&stream->Type.custom, pData, sizeof(RwStreamCustom));

    return stream;
}

RwStream *_rwStreamInitialize__FP8RwStreami12RwStreamType18RwStreamAccessTypePCv(RwStream *stream, RwBool rwOwned, RwStreamType type, RwStreamAccessType accessType,
                              const void *pData)
{
    RwStream *result = NULL;

    if (!stream)
    {
        return NULL;
    }

    stream->type = type;
    stream->accessType = accessType;
    stream->rwOwned = rwOwned;

    switch (type)
    {
    case rwSTREAMFILE:
        result = StreamFileInitialize(stream, pData);
        break;
    case rwSTREAMFILENAME:
        result = StreamFileNameInitialize(stream, accessType, pData);
        break;
    case rwSTREAMMEMORY:
        result = StreamMemoryInitialize(stream, accessType, pData);
        break;
    case rwSTREAMCUSTOM:
        result = StreamCustomInitialize(stream, pData);
        break;
    default:
        SetStreamError((E_RW_INVSTREAMTYPE));
        break;
    }

    return result;
}

RwUInt32 RwStreamRead(RwStream *stream, void *buffer, RwUInt32 length)
{
    switch (stream->type)
    {
    case rwSTREAMFILE:
    case rwSTREAMFILENAME:
    {
        void *fp = stream->Type.file.fpFile;
        RwUInt32 nBytesRead = (RwUInt32)RwFread(buffer, 1, length, fp);

        if (nBytesRead != length)
        {
            if (RwFeof(fp))
            {
                SetStreamError((E_RW_ENDOFSTREAM));
            }
            else
            {
                SetStreamError((E_RW_READ));
            }
        }

        return nBytesRead;
    }
    case rwSTREAMMEMORY:
    {
        RwStreamMemory *smpMem = &stream->Type.memory;

        /* a short read: only what's left */
        if (length > (smpMem->nSize - smpMem->position))
        {
            length = smpMem->nSize - smpMem->position;
            SetStreamError((E_RW_ENDOFSTREAM));
        }

        memcpy(buffer, smpMem->memBlock + smpMem->position, length);
        smpMem->position += length;

        return length;
    }
    case rwSTREAMCUSTOM:
        return stream->Type.custom.sfnread(stream->Type.custom.data, buffer, length);
    default:
        SetStreamError((E_RW_INVSTREAMTYPE));
        return 0;
    }
}

RwStream *RwStreamWrite(RwStream *stream, const void *buffer, RwUInt32 length)
{
    switch (stream->type)
    {
    case rwSTREAMFILE:
    case rwSTREAMFILENAME:
    {
        void *fp = stream->Type.file.fpFile;
        RwUInt32 nBytesWritten = (RwUInt32)RwFwrite(buffer, 1, length, fp);

        if (nBytesWritten != length)
        {
            SetStreamError((E_RW_WRITE));
            return NULL;
        }

        return stream;
    }
    case rwSTREAMMEMORY:
    {
        RwStreamMemory *smpMem = &stream->Type.memory;

        if (!smpMem->memBlock)
        {
            smpMem->memBlock = (RwUInt8 *)RwMalloc(rwSTREAMSTACKSIZE, rwID_STREAMMODULE | rwMEMHINTDUR_EVENT);
            if (!smpMem->memBlock)
            {
                SetStreamError((E_RW_NOMEM, rwSTREAMSTACKSIZE));
                return NULL;
            }

            smpMem->nSize = rwSTREAMSTACKSIZE;
        }

        /* grow the block by at least rwSTREAMSTACKSIZE */
        if ((smpMem->nSize - smpMem->position) < length)
        {
            RwUInt32 nAllocSize = (length < rwSTREAMSTACKSIZE) ? rwSTREAMSTACKSIZE + smpMem->nSize : length + smpMem->nSize;
            void *pData = RwRealloc(smpMem->memBlock, nAllocSize,
                                    rwID_STREAMMODULE | rwMEMHINTDUR_EVENT | rwMEMHINTFLAG_RESIZABLE);

            if (!pData)
            {
                SetStreamError((E_RW_NOMEM, nAllocSize - smpMem->nSize));
                return NULL;
            }

            smpMem->memBlock = (RwUInt8 *)pData;
            smpMem->nSize = nAllocSize;
        }

        memcpy(smpMem->memBlock + smpMem->position, buffer, length);
        smpMem->position += length;

        return stream;
    }
    case rwSTREAMCUSTOM:
        if (!stream->Type.custom.sfnwrite(stream->Type.custom.data, buffer, length))
        {
            return NULL;
        }

        return stream;
    default:
        SetStreamError((E_RW_INVSTREAMTYPE));
        return NULL;
    }
}

RwStream *RwStreamSkip(RwStream *stream, RwUInt32 offset)
{
    if (offset == 0)
    {
        return stream;
    }

    switch (stream->type)
    {
    case rwSTREAMFILE:
    case rwSTREAMFILENAME:
    {
        void *fp = stream->Type.file.fpFile;
        RwStream *result;

        if (RwFseek(fp, offset, SEEK_CUR))
        {
            if (RwFeof(fp))
            {
                SetStreamError((E_RW_ENDOFSTREAM));
            }

            result = NULL;
        }
        else
        {
            result = stream;
        }

        return result;
    }
    case rwSTREAMMEMORY:
    {
        RwStreamMemory *smpMem = &stream->Type.memory;
        RwUInt32 position = smpMem->position + offset;

        if (position > smpMem->nSize)
        {
            smpMem->position = smpMem->nSize;
            SetStreamError((E_RW_ENDOFSTREAM));
            return NULL;
        }

        smpMem->position = position;

        return stream;
    }
    case rwSTREAMCUSTOM:
        if (!stream->Type.custom.sfnskip(stream->Type.custom.data, offset))
        {
            return NULL;
        }

        return stream;
    default:
        SetStreamError((E_RW_INVSTREAMTYPE));
        return NULL;
    }
}

RwBool RwStreamClose(RwStream *stream, void *pData)
{
    RwBool result;

    switch (stream->type)
    {
    case rwSTREAMFILE:
        result = TRUE;
        break;
    case rwSTREAMFILENAME:
        result = (RwFclose(stream->Type.file.fpFile) == 0);
        break;
    case rwSTREAMMEMORY:
    {
        RwMemory *mepMem = (RwMemory *)pData;

        if (stream->accessType != rwSTREAMREAD)
        {
            if (mepMem)
            {
                mepMem->start = stream->Type.memory.memBlock;
                mepMem->length = stream->Type.memory.position;
            }
        }

        result = TRUE;
        break;
    }
    case rwSTREAMCUSTOM:
        if (stream->Type.custom.sfnclose)
        {
            stream->Type.custom.sfnclose(stream->Type.custom.data);
        }

        result = TRUE;
        break;
    default:
        SetStreamError((E_RW_INVSTREAMTYPE));
        return FALSE;
    }

    if (stream->rwOwned)
    {
        RWSRCGLOBAL(memoryFree)(RWSTREAMGLOBAL(streamFreeList), stream);
    }

    return result;
}

RwStream *RwStreamOpen(RwStreamType type, RwStreamAccessType accessType, const void *pData)
{
    RwStream *stream = (RwStream *)RWSRCGLOBAL(memoryAlloc)(RWSTREAMGLOBAL(streamFreeList),
                                                   rwID_STREAMMODULE | rwMEMHINTDUR_EVENT);

    if (!_rwStreamInitialize__FP8RwStreami12RwStreamType18RwStreamAccessTypePCv(stream, TRUE, type, accessType, pData))
    {
        RWSRCGLOBAL(memoryFree)(RWSTREAMGLOBAL(streamFreeList), stream);
        stream = NULL;
    }

    return stream;
}
