#include <string.h>

#include <rpuvanim.h>
#include <rtanim.h>

#include "RenderWare/tool/dict/rtdictschema.h"
#include "uvanimkey.h"
#include "uvanimprivate.h"

extern RwModuleInfo rpUVAnimModule;

typedef enum RpUVAnimKeyFrameType
{
    rpUVANIMNUMKEYFRAMETYPES = -1,
    rpUVANIMLINEARKEYFRAMES = 0,
    rpUVANIMPARAMKEYFRAMES = 1
} RpUVAnimKeyFrameType;

extern "C" {
extern const RwV3d rpUVAnimPivot;
extern const RwV3d rpUVAnimInvPivot;
extern RtAnimInterpolator *RtAnimInterpolatorCreate(RwInt32 numNodes, RwInt32 maxInterpKeyFrameSize);
extern void RtAnimInterpolatorDestroy(RtAnimInterpolator *anim);
extern RwBool RtAnimInterpolatorSetCurrentTime(RtAnimInterpolator *animI, RwReal time);
extern RwBool RtAnimInterpolatorAddAnimTime(RtAnimInterpolator *animI, RwReal time);
extern RwBool RtAnimInterpolatorSubAnimTime(RtAnimInterpolator *animI, RwReal time);
/* RtAnimAnimationGetNumNodes, still unnamed in the game */
extern RwInt32 func_003C10C8(const RtAnimAnimation *animation);
extern RwStream *func_00332E50(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern RwStream *func_00332F40(RwStream *stream, const RwInt32 *values, RwUInt32 numBytes);
extern RwStream *func_00332FE0(RwStream *stream, void *data, RwUInt32 numBytes);
extern RpUVAnimKeyFrame *RpUVAnimKeyFrameInit(const RtAnimAnimation *animation, RpUVAnimKeyFrame *keyFrame,
                                              RpUVAnimKeyFrame *prevFrame, RwReal time, const RwMatrix *matrix);
extern void RpUVAnimLinearKeyFrameApply(void *pMatrix, void *pVoidIFrame);
extern void RpUVAnimParamKeyFrameApply(void *pMatrix, void *pVoidIFrame);
}

extern RtDictEntryType RtDictFindNamedEntry(RtDict *dict, const RwChar *name);
extern RpUVAnim *RpUVAnimCreate(const RwChar *name, RwUInt32 numNodes, RwUInt32 numFrames, RwReal duration,
                                RwUInt32 *nodeIndexToUVChannelMap, RpUVAnimKeyFrameType keyframeType);
extern RpMaterial *RpMatFXMaterialSetUVTransformMatrices(RpMaterial *material, RwMatrix *baseTransform,
                                                         RwMatrix *dualTransform);

extern "C" const RwV3d D_00652150; /* the z axis the rotation is about (name unknown) */

/* rpuvanim.h's key frame to matrix macros: the key frame Apply callbacks' bodies */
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

#define RpUVAnimParamKeyFrameToMatrixMacro(matrix, iFrame, pivot, invPivot)                \
    do                                                                                     \
    {                                                                                      \
        RwV3d _zAxis = D_00652150;                                                         \
        RpUVAnimParamKeyFrameData *_pkf = &((RpUVAnimInterpFrame *)(iFrame))->data.param; \
        (matrix)->right.x = _pkf->s0;                                                      \
        (matrix)->right.y = _pkf->skew;                                                    \
        (matrix)->right.z = 0.0f;                                                          \
        (matrix)->up.x = 0.0f;                                                             \
        (matrix)->up.y = _pkf->s1;                                                         \
        (matrix)->up.z = 0.0f;                                                             \
        (matrix)->at.x = 0.0f;                                                             \
        (matrix)->at.y = 0.0f;                                                             \
        (matrix)->at.z = 0.0f;                                                             \
        (matrix)->pos.x = _pkf->x;                                                         \
        (matrix)->pos.y = _pkf->y;                                                         \
        (matrix)->pos.z = 0.0f;                                                            \
        RwMatrixUpdate(matrix);                                                            \
        RwMatrixTranslate(matrix, pivot, rwCOMBINEPOSTCONCAT);                             \
        RwMatrixRotate(matrix, &_zAxis, _pkf->theta * (180.0f / rwPI), rwCOMBINEPOSTCONCAT);    \
        RwMatrixTranslate(matrix, invPivot, rwCOMBINEPOSTCONCAT);                          \
    } while (0)

#define RtAnimAnimationGetNumNodes func_003C10C8
#define RwStreamWriteInt32 func_00332F40
#define RwStreamReadInt32 func_00332FE0
#define RwStreamWriteChunkHeader(stream, type, size) func_00332E50(stream, type, size, 0x36003, 0xFFFF)

enum
{
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwCHUNKHEADERSIZE = 12
};

static void *UVAnimDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMMATERIAL(object);
    RwUInt32 i;

    for (i = 0; i < RP_UVANIM_APPLIEDCHANNELS; i++)
    {
        RwMatrix **matrix = &materialExt->uv[i];
        if (*matrix)
            RwMatrixDestroy(*matrix);
        *matrix = NULL;
    }

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RtAnimInterpolator *interp = materialExt->interp[i];
        if (interp)
        {
            RtAnimAnimation *anim = interp->pCurrentAnim;
            RpUVAnimDestroy(anim);
            RtAnimInterpolatorDestroy(interp);
        }
    }

    return object;
}

static void *UVAnimCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    const RpUVAnimMaterialExtension *srcMaterialExt = MATERIALUVANIMEXTFROMCONSTMATERIAL(srcObject);
    RpUVAnimMaterialExtension *dstMaterialExt = MATERIALUVANIMEXTFROMMATERIAL(dstObject);
    RwUInt32 i;

    *dstMaterialExt = *srcMaterialExt;

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RtAnimInterpolator *interp = dstMaterialExt->interp[i];
        if (interp)
        {
            RtAnimAnimation *anim = interp->pCurrentAnim;
            RpUVAnimAddRef(anim);
        }
    }

    return dstObject;
}

static RwStream *UVAnimWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                             RwInt32 sizeInObject)
{
    const RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMCONSTMATERIAL(object);
    RwUInt32 size;
    RwInt32 flags;
    RwUInt32 i;

    /* flags first: Android sets size first, which stores flags after the two registers */
    flags = 0;
    size = sizeof(RwUInt32);
    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RtAnimInterpolator *interp = materialExt->interp[i];
        if (interp)
        {
            flags |= 1 << i;
            size += RP_UVANIM_MAXNAME;
        }
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, size))
        return NULL;

    if (!RwStreamWriteInt32(stream, &flags, sizeof(flags)))
        return NULL;

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RtAnimInterpolator *interp = materialExt->interp[i];
        if (interp)
        {
            RtAnimAnimation *anim = interp->pCurrentAnim;
            const RwChar *name = RpUVAnimGetName(anim);
            RwStreamWrite(stream, name, RP_UVANIM_MAXNAME);
        }
    }

    return stream;
}

/* UVAnimRead and RpMaterialSetUVAnim have it inlined and the game has no copy of its own; -finline-functions finds it
   too large, so it is declared inline. TODO(#1439) */
static inline RpUVAnimMaterialExtension *_rpUVAnimCreateConsistantMatrices(RpUVAnimMaterialExtension *matExt)
{
    RwUInt32 channel;

    for (channel = 0; channel < RP_UVANIM_APPLIEDCHANNELS; channel++)
    {
        RwUInt32 slot = 0;
        RwUInt32 node = 0;
        RwMatrix **matrix = &matExt->uv[channel];
        RwBool needAMatrix = FALSE;

        while (slot < RP_UVANIM_MAXSLOTS)
        {
            RpUVAnimInterpolator *interp = matExt->interp[slot];
            if (interp)
            {
                RpUVAnim *anim = interp->pCurrentAnim;
                if (channel == ((_rpUVAnimCustomData *)anim->customData)->nodeToUVChannelMap[node])
                {
                    needAMatrix = TRUE;
                    break;
                }
                node++;
                if (node >= (RwUInt32)interp->numNodes)
                {
                    node = 0;
                    slot++;
                }
            }
            else
                slot++;
        }

        if (needAMatrix)
        {
            if (!*matrix)
            {
                *matrix = RwMatrixCreate();
                if (!*matrix)
                    return NULL;
            }
        }
        else if (*matrix)
        {
            RwMatrixDestroy(*matrix);
            *matrix = NULL;
        }
    }

    return matExt;
}

static RpUVAnim *CreateDummyAnim(const RwChar *name)
{
    RpUVAnim *anim;
    RwUInt32 dummyChannelMap[1] = {0};
    RpUVAnimKeyFrame *first, *last;
    RwMatrix identity;

    anim = RpUVAnimCreate(name, 1, 2, 1.0f, dummyChannelMap, rpUVANIMLINEARKEYFRAMES);
    if (!anim)
        return NULL;

    first = (RpUVAnimKeyFrame *)anim->pFrames;
    last = (RpUVAnimKeyFrame *)((RwUInt8 *)first + anim->interpInfo->animKeyFrameSize);

    RwMatrixSetIdentityMacro(&identity);

    RpUVAnimKeyFrameInit(anim, first, NULL, 0.0f, &identity);
    RpUVAnimKeyFrameInit(anim, last, first, 1.0f, &identity);

    return anim;
}

RwStream *_rwStreamReadSingleUVAnim(RwStream *stream, RpUVAnim **anim);

static RwStream *UVAnimRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                            RwInt32 sizeInObject)
{
    RwInt32 flags;
    RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMMATERIAL(object);
    RwUInt32 i;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, NULL, NULL))
        return NULL;

    if (!RwStreamReadInt32(stream, &flags, sizeof(RwInt32)))
        return NULL;

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        RwInt32 slotFlag = 1 << i;

        if (flags & slotFlag)
        {
            RpUVAnim *anim;

            if (!_rwStreamReadSingleUVAnim(stream, &anim))
                return NULL;

            if (anim)
            {
                RtAnimInterpolator **interp = &matExt->interp[i];

                *interp = RtAnimInterpolatorCreate(RtAnimAnimationGetNumNodes(anim),
                                                   anim->interpInfo->interpKeyFrameSize);
                if (!*interp || !RtAnimInterpolatorSetCurrentAnim(*interp, anim))
                {
                    RpUVAnimDestroy(anim);
                    return NULL;
                }
            }
        }
    }

    return _rpUVAnimCreateConsistantMatrices(matExt) ? stream : NULL;
}

RwStream *_rwStreamReadSingleUVAnim(RwStream *stream, RpUVAnim **anim)
{
    RwChar name[RP_UVANIM_MAXNAME];

    if (!RwStreamRead(stream, name, sizeof(name)))
        return NULL;

    {
        RtDictSchema *schema = &_rpUVAnimDictSchema;
        RtDict *dict = RtDictSchemaGetCurrentDict(schema);

        if (dict)
        {
            *anim = (RpUVAnim *)RtDictFindNamedEntry(dict, name);
            if (*anim)
                RpUVAnimAddRef(*anim);
            else
                *anim = CreateDummyAnim(name);
        }
        else
            *anim = CreateDummyAnim(name);

        if (!*anim)
            return NULL;
    }

    return stream;
}

static RwInt32 UVAnimSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    if (RpMaterialUVAnimExists((const RpMaterial *)object))
    {
        const RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMCONSTMATERIAL(object);
        RwInt32 size = rwCHUNKHEADERSIZE + sizeof(RwUInt32);
        RwUInt32 i;

        for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
        {
            if (matExt->interp[i])
                size += RP_UVANIM_MAXNAME;
        }

        return size;
    }

    return 0;
}

static RpUVAnim *_rpUVAnimInit(RpUVAnim *anim, const RwChar *name, RwUInt32 numNodes, RwUInt32 *nodeToUVChannelMap)
{
    _rpUVAnimCustomData *customData =
        (_rpUVAnimCustomData *)RWSRCGLOBAL(memoryAlloc)(_rpUVAnimCustomDataFreeList, rwMEMHINTDUR_EVENT | rwID_UVANIMPLUGIN);
    if (!customData)
        return NULL;

    strncpy(customData->name, name, sizeof(customData->name));
    customData->name[sizeof(customData->name) - 1] = '\0';
    memcpy(customData->nodeToUVChannelMap, nodeToUVChannelMap, numNodes * sizeof(RwUInt32));
    customData->refCount = 1;

    anim->customData = customData;

    return anim;
}

RpUVAnim *RpUVAnimCreate(const RwChar *name, RwUInt32 numNodes, RwUInt32 numFrames, RwReal duration,
                         RwUInt32 *nodeIndexToUVChannelMap, RpUVAnimKeyFrameType keyframeType)
{
    RpUVAnim *anim = NULL;

    switch (keyframeType)
    {
    case rpUVANIMLINEARKEYFRAMES:
        anim = RtAnimAnimationCreate(_rpUVAnimLinearInterpolatorInfo.typeID, numFrames, 0, duration);
        break;
    case rpUVANIMPARAMKEYFRAMES:
        anim = RtAnimAnimationCreate(_rpUVAnimParamInterpolatorInfo.typeID, numFrames, 0, duration);
        break;
    default:
        break;
    }

    if (anim)
    {
        return _rpUVAnimInit(anim, name, numNodes, nodeIndexToUVChannelMap);
    }

    return NULL;
}

RpMaterial *RpMaterialUVAnimApplyUpdate(RpMaterial *material)
{
    RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMMATERIAL(material);
    RwUInt32 channel;

    for (channel = 0; channel < RP_UVANIM_APPLIEDCHANNELS; channel++)
    {
        RwMatrix *matrix = matExt->uv[channel];
        if (matrix)
            RwMatrixSetIdentityMacro(matrix);
    }

    {
        RwInt32 iSlot;

        for (iSlot = 0; iSlot < RP_UVANIM_MAXSLOTS; iSlot++)
        {
            RtAnimInterpolator *interp = matExt->interp[iSlot];
            if (interp)
            {
                RpUVAnim *anim = interp->pCurrentAnim;
                RwInt32 keyFrameSize = interp->currentInterpKeyFrameSize;
                RtAnimKeyFrameApplyCallBack *keyFrameApplyCB = interp->keyFrameApplyCB;
                RwUInt32 *nodeToUVChannelMap = ((_rpUVAnimCustomData *)anim->customData)->nodeToUVChannelMap;

                {
                    RwInt32 iNode;
                    void *nodeInterpFrame = rtANIMGETINTERPFRAME(interp, 0);

                    for (iNode = 0; iNode < interp->numNodes; iNode++)
                    {
                        channel = nodeToUVChannelMap[iNode];
                        if (channel < RP_UVANIM_APPLIEDCHANNELS)
                        {
                            RwMatrix *matrix = matExt->uv[channel];
                            RwMatrix interpMatrix;

                            if (matrix)
                            {
                                if (keyFrameApplyCB == RpUVAnimLinearKeyFrameApply)
                                {
                                    RpUVAnimLinearKeyFrameToMatrixMacro(&interpMatrix, nodeInterpFrame);
                                }
                                else if (keyFrameApplyCB == RpUVAnimParamKeyFrameApply)
                                {
                                    RpUVAnimParamKeyFrameToMatrixMacro(&interpMatrix, nodeInterpFrame, &rpUVAnimPivot,
                                                                       &rpUVAnimInvPivot);
                                }
                                else
                                    keyFrameApplyCB(&interpMatrix, nodeInterpFrame);

                                RwMatrixTransform(matrix, &interpMatrix, rwCOMBINEPRECONCAT);

                                nodeInterpFrame = (RwUInt8 *)nodeInterpFrame + keyFrameSize;
                            }
                        }
                    }
                }
            }
        }
    }

    RpMatFXMaterialSetUVTransformMatrices(material, matExt->uv[0], matExt->uv[1]);

    return material;
}

/* before RpMaterialSetUVAnim, which inlines it (0x4fefb4); the stream functions above call it */
extern "C" RpUVAnim *RpUVAnimAddRef(RpUVAnim *anim)
{
    _rpUVAnimCustomData *data = (_rpUVAnimCustomData *)anim->customData;

    data->refCount++;

    return anim;
}

RpMaterial *RpMaterialSetUVAnim(RpMaterial *material, RpUVAnim *anim, RwUInt32 slot)
{
    RpUVAnimMaterialExtension *materialExt = MATERIALUVANIMEXTFROMMATERIAL(material);

    {
        RtAnimInterpolator **interp = &materialExt->interp[slot];

        *interp = RtAnimInterpolatorCreate(RtAnimAnimationGetNumNodes(anim), anim->interpInfo->interpKeyFrameSize);
        if (!*interp)
            return NULL;

        RtAnimInterpolatorSetCurrentAnim(*interp, anim);

        if (!_rpUVAnimCreateConsistantMatrices(materialExt))
        {
            RtAnimInterpolatorDestroy(*interp);
            return NULL;
        }
    }

    RpUVAnimAddRef(anim);

    return material;
}

RpMaterial *RpMaterialUVAnimSetCurrentTime(RpMaterial *material, RwReal time)
{
    RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMMATERIAL(material);
    RwUInt32 i;

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        if (matExt->interp[i])
            RtAnimInterpolatorSetCurrentTime(matExt->interp[i], time);
    }

    return material;
}

RpMaterial *RpMaterialUVAnimAddAnimTime(RpMaterial *material, RwReal deltaTime)
{
    RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMMATERIAL(material);
    RwUInt32 i;

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        if (matExt->interp[i])
            RtAnimInterpolatorAddAnimTime(matExt->interp[i], deltaTime);
    }

    return material;
}

RpMaterial *RpMaterialUVAnimSubAnimTime(RpMaterial *material, RwReal deltaTime)
{
    RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMMATERIAL(material);
    RwUInt32 i;

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        if (matExt->interp[i])
            RtAnimInterpolatorSubAnimTime(matExt->interp[i], deltaTime);
    }

    return material;
}

RwBool RpMaterialUVAnimExists(const RpMaterial *material)
{
    const RpUVAnimMaterialExtension *matExt = MATERIALUVANIMEXTFROMCONSTMATERIAL(material);
    RwUInt32 i;

    for (i = 0; i < RP_UVANIM_MAXSLOTS; i++)
    {
        if (matExt->interp[i])
            return TRUE;
    }

    return FALSE;
}

static void *UVAnimOpen(void *instance, RwInt32, RwInt32)
{
    _rpUVAnimCustomDataFreeList = RwFreeListCreateAndPreallocateSpace(
        sizeof(_rpUVAnimCustomData), _rpUVAnimCustomDataFreeListBlockSize, sizeof(RwUInt32),
        _rpUVAnimCustomDataFreeListPreallocBlocks, _rpUVAnimCustomDataFreeList,
        rwMEMHINTDUR_GLOBAL | rwID_UVANIMPLUGIN);
    if (!_rpUVAnimCustomDataFreeList)
        instance = NULL;

    RtDictSchemaInit(&_rpUVAnimDictSchema);

    RtAnimRegisterInterpolationScheme(&_rpUVAnimLinearInterpolatorInfo);
    RtAnimRegisterInterpolationScheme(&_rpUVAnimParamInterpolatorInfo);

    rpUVAnimModule.numInstances++;

    return instance;
}

static void *UVAnimClose(void *instance, RwInt32, RwInt32)
{
    rpUVAnimModule.numInstances--;

    RtDictSchemaDestruct(&_rpUVAnimDictSchema);

    if (_rpUVAnimCustomDataFreeList)
    {
        RwFreeListDestroy(_rpUVAnimCustomDataFreeList);
        _rpUVAnimCustomDataFreeList = NULL;
    }

    return instance;
}

static void *UVAnimConstructor(void *object, RwInt32, RwInt32)
{
    memset(MATERIALUVANIMEXTFROMMATERIAL(object), 0, sizeof(RpUVAnimMaterialExtension));

    return object;
}

RwBool RpUVAnimPluginAttach(void)
{
    RwInt32 success;

    success = RwEngineRegisterPlugin(0, rwID_UVANIMPLUGIN, UVAnimOpen, UVAnimClose);
    if (success < 0)
        return FALSE;

    RpUVAnimMaterialGlobals.engineOffset = RpMaterialRegisterPlugin(
        sizeof(RpUVAnimMaterialExtension), rwID_UVANIMPLUGIN, UVAnimConstructor, UVAnimDestructor, UVAnimCopy);

    success = RpMaterialRegisterPluginStream(rwID_UVANIMPLUGIN, UVAnimRead, UVAnimWrite, UVAnimSize);

    return success >= 0 && RpUVAnimMaterialGlobals.engineOffset >= 0;
}
