#include <math.h>

#include "uvanimkey.h"

extern const RwV3d rpUVAnimZAxis; // 0x006520D8, name inferred
extern const RwV3d rpUVAnimPivot;
extern const RwV3d rpUVAnimInvPivot;

/* The file's RCS id, which the exe holds with these bytes: hanim's stdkey.c's, which the uvanim files were made from */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/dev/rwsdk/plugin/hanim/stdkey.c#27 $";

void RpUVAnimParamKeyFrameApply(void *pMatrix, void *pVoidIFrame)
{
    RwMatrix *matrix = (RwMatrix *)pMatrix;

    {
        RwV3d zAxis = rpUVAnimZAxis;
        /* read through RpUVAnimKeyFrame, whose data is at 8 as in the interpolated frame */
        RpUVAnimParamKeyFrameData *param = &((RpUVAnimKeyFrame *)pVoidIFrame)->data.param;

        matrix->right.x = param->s0;
        matrix->right.y = param->skew;
        matrix->right.z = 0.0f;
        matrix->up.x = 0.0f;
        matrix->up.y = param->s1;
        matrix->up.z = 0.0f;
        matrix->at.x = 0.0f;
        matrix->at.y = 0.0f;
        matrix->at.z = 0.0f;
        matrix->pos.x = param->x;
        matrix->pos.y = param->y;
        matrix->pos.z = 0.0f;
        RwMatrixUpdate(matrix);

        RwMatrixTranslate(matrix, &rpUVAnimPivot, rwCOMBINEPOSTCONCAT);
        RwMatrixRotate(matrix, &zAxis, param->theta / rwPI * 180.0f, rwCOMBINEPOSTCONCAT);
        RwMatrixTranslate(matrix, &rpUVAnimInvPivot, rwCOMBINEPOSTCONCAT);
    }
}

/* Near miss (0x4fe560; Blend is 0x4fe480, Apply 0x4fe3a0): the game loads -pi before the first theta and aligns the
   else-if's label after the branch to it (a nop) */
void RpUVAnimParamKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimKeyFrame *pIn1 = (RpUVAnimKeyFrame *)pVoidIn1;
    RpUVAnimKeyFrame *pIn2 = (RpUVAnimKeyFrame *)pVoidIn2;

    RpUVAnimParamKeyFrameData *kOut = &pOut->data.param;
    RpUVAnimParamKeyFrameData *kIn1 = &pIn1->data.param;
    RpUVAnimParamKeyFrameData *kIn2 = &pIn2->data.param;

    RwReal fAlpha = (time - pIn1->time) / (pIn2->time - pIn1->time);

    {
        RwReal deltaTheta = kIn2->theta - kIn1->theta;

        if (deltaTheta < -rwPI)
            deltaTheta += 2.0f * rwPI;
        else if (deltaTheta > rwPI)
            deltaTheta -= 2.0f * rwPI;

        kOut->theta = kIn1->theta + fAlpha * deltaTheta;
    }

    kOut->s0 = kIn1->s0 + fAlpha * (kIn2->s0 - kIn1->s0);
    kOut->s1 = kIn1->s1 + fAlpha * (kIn2->s1 - kIn1->s1);
    kOut->skew = kIn1->skew + fAlpha * (kIn2->skew - kIn1->skew);
    kOut->x = kIn1->x + fAlpha * (kIn2->x - kIn1->x);
    kOut->y = kIn1->y + fAlpha * (kIn2->y - kIn1->y);
}

void RpUVAnimParamKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimInterpFrame *pIn1 = (RpUVAnimInterpFrame *)pVoidIn1;
    RpUVAnimInterpFrame *pIn2 = (RpUVAnimInterpFrame *)pVoidIn2;

    RpUVAnimParamKeyFrameData *kOut = &pOut->data.param;
    RpUVAnimParamKeyFrameData *kIn1 = &pIn1->data.param;
    RpUVAnimParamKeyFrameData *kIn2 = &pIn2->data.param;

    {
        RwReal deltaTheta = kIn2->theta - kIn1->theta;

        if (deltaTheta < -rwPI)
            deltaTheta += 2.0f * rwPI;
        else if (deltaTheta > rwPI)
            deltaTheta -= 2.0f * rwPI;

        kOut->theta = kIn1->theta + fAlpha * deltaTheta;
    }

    kOut->s0 = kIn1->s0 + fAlpha * (kIn2->s0 - kIn1->s0);
    kOut->s1 = kIn1->s1 + fAlpha * (kIn2->s1 - kIn1->s1);
    kOut->skew = kIn1->skew + fAlpha * (kIn2->skew - kIn1->skew);
    kOut->x = kIn1->x + fAlpha * (kIn2->x - kIn1->x);
    kOut->y = kIn1->y + fAlpha * (kIn2->y - kIn1->y);
}

/* The parameterized scheme leaves reciprocal multiplication and addition empty. */
void RpUVAnimParamKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart)
{
}

void RpUVAnimParamKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2)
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
