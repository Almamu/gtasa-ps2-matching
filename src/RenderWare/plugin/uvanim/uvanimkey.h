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

/* The key frame callbacks' bodies are statement macros (RenderWare's MACRO_START/MACRO_STOP, do { } while (0)), as
   hanim's stdkey.c, which the uvanim files were made from, has its callbacks expand its RpHAnimKeyFrame*Macro ones.
   The game's code keeps each one's loop note: the param Blend's aligned else-if label (the nop at 0x4fe4b4), the
   frame pointers worked out ahead of the first loads (Add at 0x4fe2b8, Apply at 0x4fe0f8). The ToMatrix macros are
   rpuvanim.h's (RpMaterialUVAnimApplyUpdate expands them too); the Blend and AddTogether names are invented, after
   hanim's. Interpolate works out fAlpha from the time and blends */
#define RpUVAnimLinearKeyFrameToMatrixMacro(matrix, iFrame)                                  \
    do                                                                                       \
    {                                                                                        \
        RpUVAnimLinearKeyFrameData *_lkf = &((RpUVAnimInterpFrame *)(iFrame))->data.linear; \
        (matrix)->right.x = _lkf->uv[0];                                                     \
        (matrix)->right.y = _lkf->uv[1];                                                     \
        (matrix)->right.z = 0.0f;                                                            \
        (matrix)->up.x = _lkf->uv[2];                                                        \
        (matrix)->up.y = _lkf->uv[3];                                                        \
        (matrix)->up.z = 0.0f;                                                               \
        (matrix)->at.x = 0.0f;                                                               \
        (matrix)->at.y = 0.0f;                                                               \
        (matrix)->at.z = 0.0f;                                                               \
        (matrix)->pos.x = _lkf->uv[4];                                                       \
        (matrix)->pos.y = _lkf->uv[5];                                                       \
        (matrix)->pos.z = 0.0f;                                                              \
        RwMatrixUpdate(matrix);                                                              \
    } while (0)

/* The z axis is an argument, as the pivots are: each file copies its own z axis constant (param.c's at 0x6520D8,
   uvanimattach.cpp's at 0x652150) */
#define RpUVAnimParamKeyFrameToMatrixMacro(matrix, iFrame, zAxis, pivot, invPivot)           \
    do                                                                                       \
    {                                                                                        \
        RpUVAnimParamKeyFrameData *_pkf = &((RpUVAnimInterpFrame *)(iFrame))->data.param;    \
        RwV3d _zAxis = (zAxis);                                                              \
        (matrix)->right.x = _pkf->s0;                                                        \
        (matrix)->right.y = _pkf->skew;                                                      \
        (matrix)->right.z = 0.0f;                                                            \
        (matrix)->up.x = 0.0f;                                                               \
        (matrix)->up.y = _pkf->s1;                                                           \
        (matrix)->up.z = 0.0f;                                                               \
        (matrix)->at.x = 0.0f;                                                               \
        (matrix)->at.y = 0.0f;                                                               \
        (matrix)->at.z = 0.0f;                                                               \
        (matrix)->pos.x = _pkf->x;                                                           \
        (matrix)->pos.y = _pkf->y;                                                           \
        (matrix)->pos.z = 0.0f;                                                              \
        RwMatrixUpdate(matrix);                                                              \
        RwMatrixTranslate(matrix, pivot, rwCOMBINEPOSTCONCAT);                               \
        RwMatrixRotate(matrix, &_zAxis, _pkf->theta * (180.0f / rwPI), rwCOMBINEPOSTCONCAT); \
        RwMatrixTranslate(matrix, invPivot, rwCOMBINEPOSTCONCAT);                            \
    } while (0)

/* between two key frames' data by fAlpha (Interpolate's from the time, Blend's given) */
#define RpUVAnimLinearKeyFrameBlendMacro(kOut, kIn1, kIn2, fAlpha)                          \
    do                                                                                      \
    {                                                                                       \
        RwInt32 _i;                                                                         \
                                                                                            \
        for (_i = 0; _i < 6; _i++)                                                          \
            (kOut)->uv[_i] = (kIn1)->uv[_i] + (fAlpha) * ((kIn2)->uv[_i] - (kIn1)->uv[_i]); \
    } while (0)

/* the 2x2 parts multiply (kIn1's rows by kIn2's columns), the positions add */
#define RpUVAnimLinearKeyFrameAddTogetherMacro(kOut, kIn1, kIn2) \
    do                                                           \
    {                                                            \
        RwReal *_uvA = (kIn1)->uv, *_uvB = (kIn2)->uv;           \
                                                                 \
        (kOut)->uv[0] = _uvA[0] * _uvB[0] + _uvA[1] * _uvB[2];   \
        (kOut)->uv[1] = _uvA[0] * _uvB[1] + _uvA[1] * _uvB[3];   \
        (kOut)->uv[2] = _uvA[2] * _uvB[0] + _uvA[3] * _uvB[2];   \
        (kOut)->uv[3] = _uvA[2] * _uvB[1] + _uvA[3] * _uvB[3];   \
        (kOut)->uv[4] = _uvA[4] + _uvB[4];                       \
        (kOut)->uv[5] = _uvA[5] + _uvB[5];                       \
    } while (0)

/* as the linear one, but theta takes the short way round: a difference past +-pi is brought back by 2pi */
#define RpUVAnimParamKeyFrameBlendMacro(kOut, kIn1, kIn2, fAlpha)               \
    do                                                                          \
    {                                                                           \
        RwReal _deltaTheta = (kIn2)->theta - (kIn1)->theta;                     \
                                                                                \
        if (_deltaTheta < -rwPI)                                                \
            _deltaTheta += 2.0f * rwPI;                                         \
        else if (_deltaTheta > rwPI)                                            \
            _deltaTheta -= 2.0f * rwPI;                                         \
                                                                                \
        (kOut)->theta = (kIn1)->theta + (fAlpha) * _deltaTheta;                 \
        (kOut)->s0 = (kIn1)->s0 + (fAlpha) * ((kIn2)->s0 - (kIn1)->s0);         \
        (kOut)->s1 = (kIn1)->s1 + (fAlpha) * ((kIn2)->s1 - (kIn1)->s1);         \
        (kOut)->skew = (kIn1)->skew + (fAlpha) * ((kIn2)->skew - (kIn1)->skew); \
        (kOut)->x = (kIn1)->x + (fAlpha) * ((kIn2)->x - (kIn1)->x);             \
        (kOut)->y = (kIn1)->y + (fAlpha) * ((kIn2)->y - (kIn1)->y);             \
    } while (0)

RpUVAnimLinearKeyFrameData *RpUVAnimLinearKeyFrameDataInitFromMatrix(RpUVAnimLinearKeyFrameData *data,
                                                                    const RwMatrix *matrix);
RpUVAnimParamKeyFrameData *RpUVAnimParamKeyFrameDataInitFromMatrix(RpUVAnimParamKeyFrameData *data,
                                                                  const RwMatrix *matrix);

#endif
