#ifndef UVANIMKEY_H
#define UVANIMKEY_H

#include <rwcore.h>

typedef struct RpUVAnimLinearKeyFrameData
{
    RwReal uv[6];
} RpUVAnimLinearKeyFrameData;

typedef struct RpUVAnimParamKeyFrameData
{
    RwReal theta;
    RwReal s0;
    RwReal s1;
    RwReal skew;
    RwReal x;
    RwReal y;
} RpUVAnimParamKeyFrameData;

typedef union RpUVAnimKeyFrameData
{
    RpUVAnimLinearKeyFrameData linear;
    RpUVAnimParamKeyFrameData param;
} RpUVAnimKeyFrameData;

typedef struct RpUVAnimKeyFrame
{
    struct RpUVAnimKeyFrame *prevFrame;
    RwReal time;
    RpUVAnimKeyFrameData data;
} RpUVAnimKeyFrame;

typedef struct RpUVAnimInterpFrame
{
    RpUVAnimKeyFrame *keyFrame1;
    RpUVAnimKeyFrame *keyFrame2;
    RpUVAnimKeyFrameData data;
} RpUVAnimInterpFrame;

RpUVAnimLinearKeyFrameData *RpUVAnimLinearKeyFrameDataInitFromMatrix(RpUVAnimLinearKeyFrameData *data,
                                                                    const RwMatrix *matrix);
RpUVAnimParamKeyFrameData *RpUVAnimParamKeyFrameDataInitFromMatrix(RpUVAnimParamKeyFrameData *data,
                                                                  const RwMatrix *matrix);

#endif
