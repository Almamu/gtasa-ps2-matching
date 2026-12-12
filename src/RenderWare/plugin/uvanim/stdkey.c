#include "uvanimkey.h"
#include "uvanimprivate.h"

extern RwStream *func_00332FE0(RwStream *stream, void *data, RwUInt32 numBytes);
extern RwStream *RwStreamReadInt16(RwStream *stream, RwInt16 *data, RwUInt32 numBytes);
extern RwStream *func_00332F40(RwStream *stream, const RwInt32 *values, RwUInt32 numBytes);

/* The file's RCS id, which the exe holds with these bytes: hanim's stdkey.c's, which the uvanim files were made from */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/dev/rwsdk/plugin/hanim/stdkey.c#27 $";

RpUVAnimKeyFrame *RpUVAnimKeyFrameInit(const RtAnimAnimation *animation, RpUVAnimKeyFrame *keyFrame,
                                       RpUVAnimKeyFrame *prevFrame, RwReal time, const RwMatrix *matrix)
{
    keyFrame->prevFrame = prevFrame;
    keyFrame->time = time;

    /* The PS2 returns NULL even when the data initializer succeeds. */
    if (animation->interpInfo->typeID == _rpUVAnimLinearInterpolatorInfo.typeID &&
        RpUVAnimLinearKeyFrameDataInitFromMatrix(&keyFrame->data.linear, matrix))
        return NULL;

    if (animation->interpInfo->typeID == _rpUVAnimParamInterpolatorInfo.typeID &&
        RpUVAnimParamKeyFrameDataInitFromMatrix(&keyFrame->data.param, matrix))
        return NULL;

    return NULL;
}

RtAnimAnimation *RpUVAnimKeyFrameStreamRead(RwStream *stream, RtAnimAnimation *pAnimation)
{
    RwUInt32 version;
    RwInt32 i;
    RwInt32 temp;
    RpUVAnimKeyFrame *pFrames;
    _rpUVAnimCustomData *customData;

    if (!func_00332FE0(stream, &version, sizeof(RwInt32)))
        return NULL;

    customData = _rpUVAnimCustomDataStreamRead(stream);
    if (!customData)
        return NULL;

    pAnimation->customData = customData;

    pFrames = (RpUVAnimKeyFrame *)pAnimation->pFrames;
    for (i = 0; i < pAnimation->numFrames; i++)
    {
        /* The PS2 reads the time and six values through the 16-bit stream helper. */
        if (!RwStreamReadInt16(stream, (RwInt16 *)&pFrames[i].time, sizeof(RwReal) + sizeof(RpUVAnimKeyFrameData)))
            return NULL;

        if (!func_00332FE0(stream, &temp, sizeof(RwInt32)))
            return NULL;

        /* the stream holds each frame's previous frame as an index */
        pFrames[i].prevFrame = &pFrames[temp];
    }

    return pAnimation;
}

RwBool RpUVAnimKeyFrameStreamWrite(const RtAnimAnimation *pAnimation, RwStream *stream)
{
    RwUInt32 version = 0;
    RwInt32 i;
    RwInt32 temp;
    RpUVAnimKeyFrame *pFrames;

    if (!func_00332F40(stream, (RwInt32 *)&version, sizeof(RwInt32)))
        return FALSE;

    if (!_rpUVAnimCustomDataStreamWrite((const _rpUVAnimCustomData *)pAnimation->customData, stream))
        return FALSE;

    pFrames = (RpUVAnimKeyFrame *)pAnimation->pFrames;
    for (i = 0; i < pAnimation->numFrames; i++)
    {
        if (!RwStreamWriteReal(stream, &pFrames[i].time, sizeof(RwReal) + sizeof(RpUVAnimKeyFrameData)))
            return FALSE;

        temp = (RwInt32)(pFrames[i].prevFrame - pFrames);
        if (!func_00332F40(stream, &temp, sizeof(RwInt32)))
            return FALSE;
    }

    return TRUE;
}

RwInt32 RpUVAnimKeyFrameStreamGetSize(const RtAnimAnimation *animation)
{
    RwInt32 size;

    size = sizeof(RwInt32);
    size += _rpUVAnimCustomDataStreamGetSize((const _rpUVAnimCustomData *)animation->customData);
    size += animation->numFrames * (sizeof(RwReal) + sizeof(RpUVAnimKeyFrameData) + sizeof(RwInt32));

    return size;
}
