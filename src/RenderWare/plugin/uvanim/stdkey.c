#include <math.h>

#include "uvanimkey.h"
#include "uvanimprivate.h"

extern RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *values, RwUInt32 numBytes);

/* The file's RCS id, which the exe holds with these bytes: hanim's stdkey.c's, which the uvanim files were made from */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/dev/rwsdk/plugin/hanim/stdkey.c#27 $";

RtAnimAnimation *RpUVAnimKeyFrameStreamRead(RwStream *stream, RtAnimAnimation *pAnimation)
{
    RwUInt32 version;
    RwInt32 i;
    RwInt32 temp;
    RpUVAnimKeyFrame *pFrames;
    _rpUVAnimCustomData *customData;

    if (!RwStreamReadInt32(stream, &version, sizeof(RwInt32)))
        return NULL;

    customData = _rpUVAnimCustomDataStreamRead(stream);
    if (!customData)
        return NULL;

    pAnimation->customData = customData;

    pFrames = (RpUVAnimKeyFrame *)pAnimation->pFrames;
    for (i = 0; i < pAnimation->numFrames; i++)
    {
        /* The PS2 reads the time and six values through the 16-bit stream helper. */
        if (!RwStreamReadReal(stream, &pFrames[i].time, sizeof(RwReal) + sizeof(RpUVAnimKeyFrameData)))
            return NULL;

        if (!RwStreamReadInt32(stream, &temp, sizeof(RwInt32)))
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

    if (!RwStreamWriteInt32(stream, (RwInt32 *)&version, sizeof(RwInt32)))
        return FALSE;

    if (!_rpUVAnimCustomDataStreamWrite((const _rpUVAnimCustomData *)pAnimation->customData, stream))
        return FALSE;

    pFrames = (RpUVAnimKeyFrame *)pAnimation->pFrames;
    for (i = 0; i < pAnimation->numFrames; i++)
    {
        if (!RwStreamWriteReal(stream, &pFrames[i].time, sizeof(RwReal) + sizeof(RpUVAnimKeyFrameData)))
            return FALSE;

        temp = (RwInt32)(pFrames[i].prevFrame - pFrames);
        if (!RwStreamWriteInt32(stream, &temp, sizeof(RwInt32)))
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

/* uvOrig is copied before uvInv is worked out */
void RpUVAnimLinearKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart)
{
    RpUVAnimKeyFrame *pAnimFrame = (RpUVAnimKeyFrame *)pVoidFrame;
    RpUVAnimKeyFrame *pStartFrame = (RpUVAnimKeyFrame *)pVoidStart;

    RpUVAnimLinearKeyFrameData *kStart = &pStartFrame->data.linear;
    RpUVAnimLinearKeyFrameData *kNew = &pAnimFrame->data.linear;

    RwReal det;
    RwReal *uvStart = kStart->uv;
    RwReal *uvNew = kNew->uv;

    det = uvStart[0] * uvStart[3] - uvStart[1] * uvStart[2];

    if (det != 0.0f)
    {
        RwReal invDet = 1.0f / det;
        RwReal uvInv[4];
        RwReal uvOrig[4];

        uvOrig[0] = uvNew[0];
        uvOrig[1] = uvNew[1];
        uvOrig[2] = uvNew[2];
        uvOrig[3] = uvNew[3];

        uvInv[0] = uvStart[3] * invDet;
        uvInv[1] = -uvStart[1] * invDet;
        uvInv[2] = -uvStart[2] * invDet;
        uvInv[3] = uvStart[0] * invDet;

        uvNew[0] = uvInv[0] * uvOrig[0] + uvInv[1] * uvOrig[2];
        uvNew[1] = uvInv[0] * uvOrig[1] + uvInv[1] * uvOrig[3];
        /* original bug: uvInv[2] where uvInv[3] belongs (0x4fe094-0x4fe098), uvInv[3] is worked out but unused */
        uvNew[2] = uvInv[2] * uvOrig[0] + uvInv[2] * uvOrig[2];
        uvNew[3] = uvInv[2] * uvOrig[1] + uvInv[2] * uvOrig[3];
    }

    uvNew[4] -= uvStart[4];
    uvNew[5] -= uvStart[5];
}

/* A linear key frame's uv[6] is a 2D affine transform: uv[0] and uv[1] the right vector's x and y, uv[2] and uv[3]
   the up vector's, uv[4] and uv[5] the position's. The subscripts stay bare (PC #4452): rpuvanim.h's own comment on uv
   gives the layout by them (`| uv[0] uv[1] - | (right)`), so a name would be invented over the SDK's, and the 2x2
   products in MulRecip and Add read as the matrix entries they are; uvInv[4] and uvOrig[4] are that 2x2 part */
void RpUVAnimLinearKeyFrameApply(void *pMatrix, void *pVoidIFrame)
{
    RwMatrix *matrix = (RwMatrix *)pMatrix;

    RpUVAnimLinearKeyFrameToMatrixMacro(matrix, pVoidIFrame);
}

void RpUVAnimLinearKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimInterpFrame *pIn1 = (RpUVAnimInterpFrame *)pVoidIn1;
    RpUVAnimInterpFrame *pIn2 = (RpUVAnimInterpFrame *)pVoidIn2;

    RpUVAnimLinearKeyFrameData *kOut = &pOut->data.linear;
    RpUVAnimLinearKeyFrameData *kIn1 = &pIn1->data.linear;
    RpUVAnimLinearKeyFrameData *kIn2 = &pIn2->data.linear;

    RpUVAnimLinearKeyFrameBlendMacro(kOut, kIn1, kIn2, fAlpha);
}

void RpUVAnimLinearKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimKeyFrame *pIn1 = (RpUVAnimKeyFrame *)pVoidIn1;
    RpUVAnimKeyFrame *pIn2 = (RpUVAnimKeyFrame *)pVoidIn2;

    RpUVAnimLinearKeyFrameData *kOut = &pOut->data.linear;
    RpUVAnimLinearKeyFrameData *kIn1 = &pIn1->data.linear;
    RpUVAnimLinearKeyFrameData *kIn2 = &pIn2->data.linear;

    RwReal fAlpha = (time - pIn1->time) / (pIn2->time - pIn1->time);

    RpUVAnimLinearKeyFrameBlendMacro(kOut, kIn1, kIn2, fAlpha);
}

void RpUVAnimLinearKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimInterpFrame *pIn1 = (RpUVAnimInterpFrame *)pVoidIn1;
    RpUVAnimInterpFrame *pIn2 = (RpUVAnimInterpFrame *)pVoidIn2;

    RpUVAnimLinearKeyFrameData *kOut = &pOut->data.linear;
    RpUVAnimLinearKeyFrameData *kIn1 = &pIn1->data.linear;
    RpUVAnimLinearKeyFrameData *kIn2 = &pIn2->data.linear;

    RpUVAnimLinearKeyFrameAddTogetherMacro(kOut, kIn1, kIn2);
}

RpUVAnimLinearKeyFrameData *RpUVAnimLinearKeyFrameDataInitFromMatrix(RpUVAnimLinearKeyFrameData *data,
                                                                     const RwMatrix *matrix)
{
    data->uv[0] = matrix->right.x;
    data->uv[1] = matrix->right.y;
    data->uv[2] = matrix->up.x;
    data->uv[3] = matrix->up.y;
    data->uv[4] = matrix->pos.x;
    data->uv[5] = matrix->pos.y;

    return data;
}

/* 0x006520D8, name inferred */
const RwV3d rpUVAnimZAxis = { 0.0f, 0.0f, 1.0f };
extern const RwV3d rpUVAnimPivot;
extern const RwV3d rpUVAnimInvPivot;


void RpUVAnimParamKeyFrameApply(void *pMatrix, void *pVoidIFrame)
{
    RwMatrix *matrix = (RwMatrix *)pMatrix;

    RpUVAnimParamKeyFrameToMatrixMacro(matrix, pVoidIFrame, rpUVAnimZAxis, &rpUVAnimPivot, &rpUVAnimInvPivot);
}

void RpUVAnimParamKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimInterpFrame *pIn1 = (RpUVAnimInterpFrame *)pVoidIn1;
    RpUVAnimInterpFrame *pIn2 = (RpUVAnimInterpFrame *)pVoidIn2;

    RpUVAnimParamKeyFrameData *kOut = &pOut->data.param;
    RpUVAnimParamKeyFrameData *kIn1 = &pIn1->data.param;
    RpUVAnimParamKeyFrameData *kIn2 = &pIn2->data.param;

    RpUVAnimParamKeyFrameBlendMacro(kOut, kIn1, kIn2, fAlpha);
}

void RpUVAnimParamKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimKeyFrame *pIn1 = (RpUVAnimKeyFrame *)pVoidIn1;
    RpUVAnimKeyFrame *pIn2 = (RpUVAnimKeyFrame *)pVoidIn2;

    RpUVAnimParamKeyFrameData *kOut = &pOut->data.param;
    RpUVAnimParamKeyFrameData *kIn1 = &pIn1->data.param;
    RpUVAnimParamKeyFrameData *kIn2 = &pIn2->data.param;

    RwReal fAlpha = (time - pIn1->time) / (pIn2->time - pIn1->time);

    RpUVAnimParamKeyFrameBlendMacro(kOut, kIn1, kIn2, fAlpha);
}

void RpUVAnimParamKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2)
{
}

/* The parameterized scheme leaves reciprocal multiplication and addition empty. */
void RpUVAnimParamKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart)
{
}

RpUVAnimParamKeyFrameData *RpUVAnimParamKeyFrameDataInitFromMatrix(RpUVAnimParamKeyFrameData *data,
                                                                   const RwMatrix *matrix)
{
    RwMatrix m = *matrix;

    {
        RwV3d ZAxis = rpUVAnimZAxis;
        RwReal a = m.right.x;
        RwReal c = m.up.x;

        data->theta = atan2f(-c, a);

        RwMatrixTranslate(&m, &rpUVAnimPivot, rwCOMBINEPOSTCONCAT);
        RwMatrixRotate(&m, &ZAxis, -data->theta * (180.0f / rwPI), rwCOMBINEPOSTCONCAT);
        RwMatrixTranslate(&m, &rpUVAnimInvPivot, rwCOMBINEPOSTCONCAT);
    }

    data->s0 = m.right.x;
    data->skew = m.right.y;
    data->s1 = m.up.y;
    data->x = m.pos.x;
    data->y = m.pos.y;

    return data;
}
