#include <rtanim.h>

extern RtAnimAnimation *RtAnimAnimationStreamRead(RwStream *stream);
RwBool RtAnimAnimationStreamWrite(const RtAnimAnimation *animation, RwStream *stream);
RwInt32 RtAnimAnimationStreamGetSize(const RtAnimAnimation *animation);

extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 size, RwUInt32 version, RwUInt32 build);
extern RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *values, RwUInt32 size);

enum
{
    rtANIMSTREAMCURRENTVERSION = 0x100,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwLIBRARYCURRENTBUILD = 0xFFFF
};

RtAnimAnimation *RtAnimAnimationRead(const RwChar *filename)
{
    RtAnimAnimation *pAnimation;
    RwStream *pStream;

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, filename);
    if (!pStream)
    {
        return NULL;
    }

    if (!RwStreamFindChunk(pStream, rwID_ANIMANIMATION, NULL, NULL))
    {
        return NULL;
    }

    pAnimation = RtAnimAnimationStreamRead(pStream);

    RwStreamClose(pStream, NULL);

    return pAnimation;
}

RwBool RtAnimAnimationWrite(const RtAnimAnimation *animation, const RwChar *filename)
{
    RwStream *pStream;

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, filename);
    if (!pStream)
    {
        return FALSE;
    }

    RtAnimAnimationStreamWrite(animation, pStream);

    RwStreamClose(pStream, NULL);

    return TRUE;
}

RwBool RtAnimAnimationStreamWrite(const RtAnimAnimation *animation, RwStream *stream)
{
    RwInt32 streamVersion = rtANIMSTREAMCURRENTVERSION;

    _rwStreamWriteVersionedChunkHeader(stream, rwID_ANIMANIMATION, RtAnimAnimationStreamGetSize(animation),
                 rwLIBRARYCURRENTVERSION, rwLIBRARYCURRENTBUILD);

    if (!RwStreamWriteInt32(stream, &streamVersion, sizeof(RwInt32)))
    {
        return FALSE;
    }

    if (!RwStreamWriteInt32(stream, &animation->interpInfo->typeID, sizeof(RwInt32)))
    {
        return FALSE;
    }

    if (!RwStreamWriteInt32(stream, &animation->numFrames, sizeof(RwInt32)))
    {
        return FALSE;
    }

    if (!RwStreamWriteInt32(stream, &animation->flags, sizeof(RwInt32)))
    {
        return FALSE;
    }

    if (!RwStreamWriteReal(stream, &animation->duration, sizeof(RwReal)))
    {
        return FALSE;
    }

    animation->interpInfo->keyFrameStreamWriteCB(animation, stream);

    return TRUE;
}

RwInt32 RtAnimAnimationStreamGetSize(const RtAnimAnimation *animation)
{
    RwInt32 size;

    size = sizeof(RwInt32) * 4 + sizeof(RwReal); /* version, type, frame count, flags, and duration */
    size += animation->interpInfo->keyFrameStreamGetSizeCB(animation);

    return size;
}
