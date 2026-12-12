#include <rwplcore.h>
#include <string.h>

extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);

enum
{
    rwID_COREPLUGIN = 1,
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYCURRENTVERSION = 0x36003,
    E_RW_BADVERSION = 0x80000004,
    E_RW_READ = 0x8000001A
};

static RwBool ChunkIsComplex(RwChunkHeaderInfo *chunkHeaderInfo)
{
    switch (chunkHeaderInfo->type)
    {
    case rwID_STRUCT:
        return FALSE;
    case rwID_STRING:
        return FALSE;
    case rwID_EXTENSION:
        return FALSE;
    case rwID_CAMERA:
        return TRUE;
    case rwID_TEXTURE:
        return TRUE;
    case rwID_MATERIAL:
        return TRUE;
    case rwID_MATLIST:
        return TRUE;
    case rwID_ATOMICSECT:
        return TRUE;
    case rwID_PLANESECT:
        return TRUE;
    case rwID_WORLD:
        return TRUE;
    case rwID_SPLINE:
        return FALSE;
    case rwID_MATRIX:
        return FALSE;
    case rwID_FRAMELIST:
        return TRUE;
    case rwID_GEOMETRY:
        return TRUE;
    case rwID_CLUMP:
        return TRUE;
    case rwID_LIGHT:
        return TRUE;
    case rwID_UNICODESTRING:
        return FALSE;
    case rwID_ATOMIC:
        return TRUE;
    case rwID_TEXTURENATIVE:
        return FALSE;
    case rwID_TEXDICTIONARY:
        return FALSE;
    case rwID_ANIMDATABASE:
        return FALSE;
    case rwID_IMAGE:
        return FALSE;
    case rwID_SKINANIMATION:
        return FALSE;
    case rwID_GEOMETRYLIST:
        return TRUE;
    }

    return FALSE;
}

#define SetStreamError(code) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_COREPLUGIN; \
        error.errorCode = func_003331D8(code); \
        func_003332A0(&error); \
    } while (0)

#define RWLIBRARYIDPACK(_version, _buildNum) \
    ((((((_version) - 0x30000) & 0x3ff00) << 14) | (((_version) & 0x3f) << 16) | ((_buildNum) & 0xffff)))

/* RWLIBRARYIDPACK's reverse, for _rwStreamReadChunkHeader: whether an id is packed (an older stream's is a plain
   version, 0x300 for 3.0.0, in the bottom half), an older id's version in rwLIBRARYCURRENTVERSION's form, and a packed
   id's version and build */
#define RWLIBRARYIDISPACKED(_libraryID) ((_libraryID) & 0xffff0000)  /* real name unknown */
#define RWLIBRARYIDOLDVERSION(_libraryID) ((_libraryID) << 8)  /* real name unknown */
#define RWLIBRARYIDUNPACKVERSION(_libraryID) \
    (((((_libraryID) >> 14) & 0x3ff00) + 0x30000) | (((_libraryID) >> 16) & 0x3f))  /* real name unknown */
#define RWLIBRARYIDUNPACKBUILDNUM(_libraryID) ((_libraryID) & 0xffff)  /* real name unknown */

/* RwStreamWriteReal writes the values one buffer at a time. */
#define rwSTREAMREALBUFFERSIZE 256  /* real name unknown */

typedef struct __rwMark _rwMark;

struct __rwMark
{
    RwUInt32 type;
    RwUInt32 length;
    RwUInt32 libraryID;
};

static inline RwBool ReadChunkHeader(RwStream *stream, RwUInt32 *type, RwUInt32 *length, RwUInt32 *version,
                                RwUInt32 *buildNum)
{
    _rwMark mark;
    RwChunkHeaderInfo chunkHeaderInfo;

    if (RwStreamRead(stream, &mark, sizeof(_rwMark)) != sizeof(_rwMark))
    {
        SetStreamError(E_RW_READ);
        return FALSE;
    }

    chunkHeaderInfo.type = mark.type;
    chunkHeaderInfo.length = mark.length;
    /* older streams store a plain version number (its top half clear) and no build number; newer ones pack both
       (RWLIBRARYIDPACK) */
    if (!RWLIBRARYIDISPACKED(mark.libraryID))
    {
        chunkHeaderInfo.version = RWLIBRARYIDOLDVERSION(mark.libraryID);
        chunkHeaderInfo.buildNum = 0;
    }
    else
    {
        chunkHeaderInfo.version = RWLIBRARYIDUNPACKVERSION(mark.libraryID);
        chunkHeaderInfo.buildNum = RWLIBRARYIDUNPACKBUILDNUM(mark.libraryID);
    }
    chunkHeaderInfo.isComplex = ChunkIsComplex(&chunkHeaderInfo);

    if (type)
    {
        *type = chunkHeaderInfo.type;
    }
    if (length)
    {
        *length = chunkHeaderInfo.length;
    }
    if (buildNum)
    {
        *buildNum = chunkHeaderInfo.buildNum;
    }
    if (version)
    {
        *version = chunkHeaderInfo.version;
    }

    return TRUE;
}

RwBool _rwStreamReadChunkHeader(RwStream *stream, RwUInt32 *type, RwUInt32 *length, RwUInt32 *version,
                                RwUInt32 *buildNum)
{
    return ReadChunkHeader(stream, type, length, version, buildNum);
}

/* _rwStreamWriteVersionedChunkHeader is still referenced by its original address. */
RwStream *func_00332E50(RwStream *stream, RwUInt32 type, RwUInt32 size, RwUInt32 version, RwUInt32 buildNum)
{
    _rwMark mark;
    RwStream *streamRet;

    mark.type = type;
    mark.length = size;
    mark.libraryID = RWLIBRARYIDPACK(version, buildNum);

    streamRet = RwStreamWrite(stream, &mark, sizeof(mark));

    return streamRet;
}

RwBool RwStreamFindChunk(RwStream *stream, RwUInt32 type, RwUInt32 *lengthOut, RwUInt32 *versionOut)
{
    RwUInt32 readType;
    RwUInt32 readLength;
    RwUInt32 readVersion;

    while (ReadChunkHeader(stream, &readType, &readLength, &readVersion, NULL))
    {
        if (readType == type)
        {
            if (readVersion < rwLIBRARYBASEVERSION)
            {
                SetStreamError(E_RW_BADVERSION);
                return FALSE;
            }

            if (readVersion > rwLIBRARYCURRENTVERSION)
            {
                SetStreamError(E_RW_BADVERSION);
                return FALSE;
            }

            if (lengthOut)
            {
                *lengthOut = readLength;
            }
            if (versionOut)
            {
                *versionOut = readVersion;
            }

            return TRUE;
        }

        if (!RwStreamSkip(stream, readLength))
        {
            return FALSE;
        }
    }

    return FALSE;
}

RwStream *RwStreamWriteReal(RwStream *stream, const RwReal *reals, RwUInt32 numBytes)
{
    RwUInt8 convertBuffer[rwSTREAMREALBUFFERSIZE];

    while (numBytes != 0)
    {
        RwUInt32 bytesToWrite = (numBytes >= sizeof(convertBuffer)) ? sizeof(convertBuffer) : numBytes;

        memcpy(convertBuffer, reals, bytesToWrite);

        if (!RwStreamWrite(stream, convertBuffer, bytesToWrite))
        {
            return NULL;
        }

        numBytes -= bytesToWrite;
        reals = (const RwReal *)(((const RwUInt8 *)reals) + bytesToWrite);
    }

    return stream;
}

/* RwStreamWriteInt32 is still referenced by its original address. */
RwStream *func_00332F40(RwStream *stream, const RwInt32 *ints, RwUInt32 numBytes)
{
    RwStreamWrite(stream, ints, numBytes);

    return stream;
}

RwStream *RwStreamWriteInt16(RwStream *stream, const RwInt16 *ints, RwUInt32 numBytes)
{
    RwStreamWrite(stream, ints, numBytes);

    return stream;
}

RwStream *RwStreamReadInt16(RwStream *stream, RwInt16 *ints, RwUInt32 numBytes)
{
    if (!RwStreamRead(stream, ints, numBytes))
    {
        SetStreamError(E_RW_READ);
        return NULL;
    }

    return stream;
}

/* RwStreamReadReal is still referenced by its original address. */
RwStream *func_00332FE0(RwStream *stream, void *reals, RwUInt32 numBytes)
{
    if (!RwStreamRead(stream, reals, numBytes))
    {
        SetStreamError(E_RW_READ);
        return NULL;
    }

    return stream;
}

RwStream *RwStreamReadInt32(RwStream *stream, RwInt32 *ints, RwUInt32 numBytes)
{
    if (!RwStreamRead(stream, ints, numBytes))
    {
        SetStreamError(E_RW_READ);
        return NULL;
    }

    return stream;
}

RwStream *RwStreamReadChunkHeaderInfo(RwStream *stream, RwChunkHeaderInfo *chunkHeaderInfo)
{
    RwUInt32 readType, readLength, readVersion, readBuildNum;

    if (!ReadChunkHeader(stream, &readType, &readLength, &readVersion, &readBuildNum))
    {
        return NULL;
    }

    chunkHeaderInfo->type = readType;
    chunkHeaderInfo->length = readLength;
    chunkHeaderInfo->version = readVersion;
    chunkHeaderInfo->buildNum = readBuildNum;
    chunkHeaderInfo->isComplex = ChunkIsComplex(chunkHeaderInfo);

    return stream;
}
