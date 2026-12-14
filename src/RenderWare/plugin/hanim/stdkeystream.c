#include <rphanim.h>

/* The PS2 keyframe reader sends the 32-byte payload to 0x00332F90 and its previous-frame offset to 0x00332FE0. */
extern RwStream *RwStreamReadInt16(RwStream *stream, RwInt16 *data, RwUInt32 size);
extern RwStream *func_00332FE0(RwStream *stream, void *data, RwUInt32 size);

// The native stream module provides RwStreamWriteInt32 at 0x00332F40.
extern RwStream *func_00332F40(RwStream *stream, const RwInt32 *data, RwUInt32 size);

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
        if (!RwStreamReadInt16(stream, (RwInt16 *)&pFrames[i].time, sizeof(RwReal) * rpHANIMKEYFRAMESTREAMREALS))
            return NULL;

        if (!func_00332FE0(stream, &temp, sizeof(RwInt32)))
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

        if (!func_00332F40(stream, &temp, sizeof(RwInt32)))
            return FALSE;
    }

    return TRUE;
}

RwInt32 RpHAnimKeyFrameStreamGetSize(const RtAnimAnimation *animation)
{
    return animation->numFrames * (sizeof(RwReal) * rpHANIMKEYFRAMESTREAMREALS + sizeof(RwInt32));
}
