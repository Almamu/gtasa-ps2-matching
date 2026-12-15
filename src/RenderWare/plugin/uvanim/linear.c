#include "uvanimkey.h"

/* The file's RCS id, which the exe holds with these bytes: hanim's stdkey.c's, which the uvanim files were made from */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/dev/rwsdk/plugin/hanim/stdkey.c#27 $";

/* A linear key frame's uv[6] is a 2D affine transform: uv[0] and uv[1] the right vector's x and y, uv[2] and uv[3]
   the up vector's, uv[4] and uv[5] the position's. The subscripts stay bare (#4452): rpuvanim.h's own comment on uv
   gives the layout by them (`| uv[0] uv[1] - | (right)`), so a name would be invented over the SDK's, and the 2x2
   products in MulRecip and Add read as the matrix entries they are; uvInv[4] and uvOrig[4] are that 2x2 part */
/* Near miss (0x4fe0f8): the game keeps the frame's data pointer in a register of its own (addiu v1,a1,8) where this
   reuses a1 */
void RpUVAnimLinearKeyFrameApply(void *pMatrix, void *pVoidIFrame)
{
    RpUVAnimLinearKeyFrameData *lkf = &((RpUVAnimInterpFrame *)pVoidIFrame)->data.linear;
    RwMatrix *matrix = (RwMatrix *)pMatrix;

    matrix->right.x = lkf->uv[0];
    matrix->right.y = lkf->uv[1];
    matrix->right.z = 0.0f;
    matrix->up.x = lkf->uv[2];
    matrix->up.y = lkf->uv[3];
    matrix->up.z = 0.0f;
    matrix->at.x = 0.0f;
    matrix->at.y = 0.0f;
    matrix->at.z = 0.0f;
    matrix->pos.x = lkf->uv[4];
    matrix->pos.y = lkf->uv[5];
    matrix->pos.z = 0.0f;
    RwMatrixUpdate(matrix);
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
    RwInt32 i;

    for (i = 0; i < 6; i++)
        kOut->uv[i] = kIn1->uv[i] + fAlpha * (kIn2->uv[i] - kIn1->uv[i]);
}

void RpUVAnimLinearKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimInterpFrame *pIn1 = (RpUVAnimInterpFrame *)pVoidIn1;
    RpUVAnimInterpFrame *pIn2 = (RpUVAnimInterpFrame *)pVoidIn2;

    RpUVAnimLinearKeyFrameData *kOut = &pOut->data.linear;
    RpUVAnimLinearKeyFrameData *kIn1 = &pIn1->data.linear;
    RpUVAnimLinearKeyFrameData *kIn2 = &pIn2->data.linear;
    RwInt32 i;

    for (i = 0; i < 6; i++)
        kOut->uv[i] = kIn1->uv[i] + fAlpha * (kIn2->uv[i] - kIn1->uv[i]);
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

/* Near miss (0x4fe2b8): the first two products load their operands in another order */
void RpUVAnimLinearKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimInterpFrame *pIn1 = (RpUVAnimInterpFrame *)pVoidIn1;
    RpUVAnimInterpFrame *pIn2 = (RpUVAnimInterpFrame *)pVoidIn2;

    RpUVAnimLinearKeyFrameData *kOut = &pOut->data.linear;
    RpUVAnimLinearKeyFrameData *kIn1 = &pIn1->data.linear;
    RpUVAnimLinearKeyFrameData *kIn2 = &pIn2->data.linear;

    {
        RwReal *uvA = kIn1->uv, *uvB = kIn2->uv;

        kOut->uv[0] = uvA[0] * uvB[0] + uvA[1] * uvB[2];
        kOut->uv[1] = uvA[0] * uvB[1] + uvA[1] * uvB[3];
        kOut->uv[2] = uvA[2] * uvB[0] + uvA[3] * uvB[2];
        kOut->uv[3] = uvA[2] * uvB[1] + uvA[3] * uvB[3];
        kOut->uv[4] = uvA[4] + uvB[4];
        kOut->uv[5] = uvA[5] + uvB[5];
    }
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
