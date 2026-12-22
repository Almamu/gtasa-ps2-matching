#include <rphanim.h>

/* The PS2 keyframe reader sends the 32-byte payload to 0x00332F90 and its previous-frame offset to 0x00332FE0. */

// The native stream module provides RwStreamWriteInt32 at 0x00332F40.
extern RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *data, RwUInt32 size);

/* a key frame's streamed reals: its time, its rotation's four and its translation's three (then its previous frame's
   offset, an RwInt32) */
#define rpHANIMKEYFRAMESTREAMREALS 8 /* real name unknown */

RtAnimAnimation *RpHAnimKeyFrameStreamRead(RwStream *stream, RtAnimAnimation *pAnimation)
{
    RwInt32 i;
    RwInt32 temp;
    RpHAnimKeyFrame *pFrames;

    pFrames = (RpHAnimKeyFrame *)pAnimation->pFrames;

    for (i = 0; i < pAnimation->numFrames; i++)
    {
        if (!RwStreamReadReal(stream, &pFrames[i].time, sizeof(RwReal) * rpHANIMKEYFRAMESTREAMREALS))
            return NULL;

        if (!RwStreamReadInt32(stream, &temp, sizeof(RwInt32)))
            return NULL;

        pFrames[i].prevFrame = &pFrames[temp / sizeof(RpHAnimKeyFrame)];
    }

    return pAnimation;
}

RwBool RpHAnimKeyFrameStreamWrite(const RtAnimAnimation *pAnimation, RwStream *stream)
{
    RwInt32 i;
    RpHAnimKeyFrame *pFrames;

    pFrames = (RpHAnimKeyFrame *)pAnimation->pFrames;

    for (i = 0; i < pAnimation->numFrames; i++)
    {
        RwInt32 temp;

        if (!RwStreamWriteReal(stream, (RwReal *)&pFrames[i].time, sizeof(RwReal) * rpHANIMKEYFRAMESTREAMREALS))
            return FALSE;

        temp = (RwUInt32)pFrames[i].prevFrame - (RwUInt32)pFrames;

        if (!RwStreamWriteInt32(stream, &temp, sizeof(RwInt32)))
            return FALSE;
    }

    return TRUE;
}

RwInt32 RpHAnimKeyFrameStreamGetSize(const RtAnimAnimation *animation)
{
    return animation->numFrames * (sizeof(RwReal) * rpHANIMKEYFRAMESTREAMREALS + sizeof(RwInt32));
}
