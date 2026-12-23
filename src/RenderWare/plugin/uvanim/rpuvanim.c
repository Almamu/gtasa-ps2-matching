/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/dev/rwsdk/plugin/uvanim/rpuvanim.c#18 $";

#include <string.h>

#include "uvanimprivate.h"
#include <rpuvanim.h>

#include "RenderWare/tool/dict/rtdictschema.h"
#include "uvanimkey.h"

/* two words ahead of the module in the original's .sdata that nothing refers to: unreferenced small static consts,
 * which ee-gcc keeps (names invented) */
static const RwInt32 uvAnimUnused0 = 0;
static const RwInt32 uvAnimUnused1 = 0;

RwModuleInfo rpUVAnimModule = { 0, 0 };
RwInt32 _rpUVAnimCustomDataFreeListBlockSize = 128;
RwInt32 _rpUVAnimCustomDataFreeListPreallocBlocks = 1;
RwFreeList *_rpUVAnimCustomDataFreeList;
RpUVAnimMaterialGlobalVars RpUVAnimMaterialGlobals;


extern const RwV3d rpUVAnimPivot;
extern const RwV3d rpUVAnimInvPivot;
extern RtAnimInterpolator *RtAnimInterpolatorCreate(RwInt32 numNodes, RwInt32 maxInterpKeyFrameSize);
extern void RtAnimInterpolatorDestroy(RtAnimInterpolator *anim);
extern RwBool RtAnimInterpolatorSetCurrentTime(RtAnimInterpolator *animI, RwReal time);
extern RwBool RtAnimInterpolatorAddAnimTime(RtAnimInterpolator *animI, RwReal time);
extern RwBool RtAnimInterpolatorSubAnimTime(RtAnimInterpolator *animI, RwReal time);
extern RwInt32 RtAnimAnimationGetNumNodes(const RtAnimAnimation *animation);
extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *values, RwUInt32 numBytes);
extern RpUVAnimKeyFrame *RpUVAnimKeyFrameInit(const RtAnimAnimation *animation, RpUVAnimKeyFrame *keyFrame,
                                              RpUVAnimKeyFrame *prevFrame, RwReal time, const RwMatrix *matrix);
extern void RpUVAnimLinearKeyFrameApply(void *pMatrix, void *pVoidIFrame);
extern void RpUVAnimParamKeyFrameApply(void *pMatrix, void *pVoidIFrame);

extern RtDictEntryType RtDictFindNamedEntry(RtDict *dict, const RwChar *name);
#include <rpmatfx.h>

extern const RwV3d _rpUVAnimZAxis; /* the z axis the rotation is about (name invented; Android's rpuvanim.cpp has it as a local zAxis) */

/* the pivots stdkey.c's param key frames use, and the axis the material update rotates about */
const RwV3d rpUVAnimPivot = { -0.5f, -0.5f, 0.0f };
const RwV3d rpUVAnimInvPivot = { 0.5f, 0.5f, 0.0f };
const RwV3d _rpUVAnimZAxis = { 0.0f, 0.0f, 1.0f };

#define RwStreamWriteChunkHeader(stream, type, size) _rwStreamWriteVersionedChunkHeader(stream, type, size, 0x36003, 0xFFFF)

enum
{
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwCHUNKHEADERSIZE = 12
};

static void *UVAnimConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    memset(MATERIALUVANIMEXTFROMMATERIAL(object), 0, sizeof(RpUVAnimMaterialExtension));

    return object;
}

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

static RwStream *UVAnimWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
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
            const RwChar *name;

            RtAnimAnimation *anim = interp->pCurrentAnim;
            name = RpUVAnimGetName(anim);
            RwStreamWrite(stream, name, RP_UVANIM_MAXNAME);
        }
    }

    return stream;
}

/* UVAnimRead and RpMaterialSetUVAnim have it inlined and the game has no copy of its own; -O3's inlining finds it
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

static RwStream *UVAnimRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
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

RpUVAnim *RpUVAnimCreate(const RwChar *name, RwUInt32 numNodes, RwUInt32 numFrames, RwReal duration, RwUInt32 *nodeIndexToUVChannelMap, RpUVAnimKeyFrameType keyframeType)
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
                RwUInt32 *nodeToUVChannelMap;

                RtAnimKeyFrameApplyCallBack *keyFrameApplyCB = interp->keyFrameApplyCB;
                nodeToUVChannelMap = ((_rpUVAnimCustomData *)anim->customData)->nodeToUVChannelMap;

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
                                    RpUVAnimParamKeyFrameToMatrixMacro(&interpMatrix, nodeInterpFrame, _rpUVAnimZAxis,
                                                                       &rpUVAnimPivot, &rpUVAnimInvPivot);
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
RpUVAnim *RpUVAnimAddRef(RpUVAnim *anim)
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

static void *UVAnimOpen(void *instance, RwInt32 offset, RwInt32 size)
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

static void *UVAnimClose(void *instance, RwInt32 offset, RwInt32 size)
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

extern void RpUVAnimLinearKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha);
extern void RpUVAnimLinearKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time,
                                              void *customData);
extern void RpUVAnimLinearKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2);
extern void RpUVAnimLinearKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart);
extern void RpUVAnimParamKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha);
extern void RpUVAnimParamKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time,
                                             void *customData);
extern void RpUVAnimParamKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2);
extern void RpUVAnimParamKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart);
extern RwInt32 RpUVAnimKeyFrameStreamGetSize(const RtAnimAnimation *animation);
extern RwBool RpUVAnimKeyFrameStreamWrite(const RtAnimAnimation *animation, RwStream *stream);
extern RtAnimAnimation *RpUVAnimKeyFrameStreamRead(RwStream *stream, RtAnimAnimation *animation);

/* the UV animation dictionaries' schema: their entries are the animations */
RtDictSchema _rpUVAnimDictSchema = {
    "UVAnim",
    0x2B, /* rwID_UVANIMDICT */
    0x1B, /* rwID_ANIMANIMATION */
    0x36000, /* the compatibility version: RenderWare 3.6's */
    NULL,
    NULL,
    (RtDictEntryAddRefCallBack *)RpUVAnimAddRef,
    (RtDictEntryDestroyCallBack *)RpUVAnimDestroy,
    (RtDictEntryGetNameCallBack *)RpUVAnimGetName,
    (RtDictEntryStreamGetSizeCallBack *)RtAnimAnimationStreamGetSize,
    (RtDictEntryStreamReadCallBack *)RtAnimAnimationStreamRead,
    NULL,
    (RtDictEntryStreamWriteCallBack *)RtAnimAnimationStreamWrite
};

/* the two keyframe schemes, by their IDs (rpUVANIMLINEARKEYFRAMES, rpUVANIMPARAMKEYFRAMES) */
RtAnimInterpolatorInfo _rpUVAnimLinearInterpolatorInfo = {
    0x1C0, /* rpUVANIMLINEARKEYFRAMES's type ID */
    32, /* the interpolated keyframe's size */
    32, /* the animation keyframe's size */
    RpUVAnimLinearKeyFrameApply,
    RpUVAnimLinearKeyFrameBlend,
    RpUVAnimLinearKeyFrameInterpolate,
    RpUVAnimLinearKeyFrameAdd,
    RpUVAnimLinearKeyFrameMulRecip,
    RpUVAnimKeyFrameStreamRead,
    RpUVAnimKeyFrameStreamWrite,
    RpUVAnimKeyFrameStreamGetSize,
    sizeof(_rpUVAnimCustomData)
};

RtAnimInterpolatorInfo _rpUVAnimParamInterpolatorInfo = {
    0x1C1, /* rpUVANIMPARAMKEYFRAMES's type ID */
    32, /* the interpolated keyframe's size */
    32, /* the animation keyframe's size */
    RpUVAnimParamKeyFrameApply,
    RpUVAnimParamKeyFrameBlend,
    RpUVAnimParamKeyFrameInterpolate,
    RpUVAnimParamKeyFrameAdd,
    RpUVAnimParamKeyFrameMulRecip,
    RpUVAnimKeyFrameStreamRead,
    RpUVAnimKeyFrameStreamWrite,
    RpUVAnimKeyFrameStreamGetSize,
    sizeof(_rpUVAnimCustomData)
};

#include "uvanimprivate.h"

extern RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *values, RwUInt32 numBytes);


_rpUVAnimCustomData *_rpUVAnimCustomDataStreamRead(RwStream *stream)
{
    _rpUVAnimCustomData *customData =
        (_rpUVAnimCustomData *)RWSRCGLOBAL(memoryAlloc)(_rpUVAnimCustomDataFreeList, rwMEMHINTDUR_EVENT | rwID_UVANIMPLUGIN);
    if (!customData)
        return NULL;

    if (!RwStreamRead(stream, customData->name, sizeof(customData->name)))
        return NULL;

    if (!RwStreamReadInt32(stream, customData->nodeToUVChannelMap, sizeof(customData->nodeToUVChannelMap)))
        return NULL;

    customData->refCount = 1;

    return customData;
}

const _rpUVAnimCustomData *_rpUVAnimCustomDataStreamWrite(const _rpUVAnimCustomData *customData, RwStream *stream)
{
    if (!RwStreamWrite(stream, customData->name, sizeof(customData->name)))
        return NULL;

    if (!RwStreamWriteInt32(stream, (const RwInt32 *)customData->nodeToUVChannelMap,
                       sizeof(customData->nodeToUVChannelMap)))
        return NULL;

    return customData;
}

RwUInt32 _rpUVAnimCustomDataStreamGetSize(const _rpUVAnimCustomData *customData)
{
    RwUInt32 size = sizeof(customData->name) + sizeof(customData->nodeToUVChannelMap);
    return size;
}

void RpUVAnimSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpUVAnimCustomDataFreeListBlockSize = blockSize;
    _rpUVAnimCustomDataFreeListPreallocBlocks = numBlocksToPrealloc;
}

static inline RwBool _rpUVAnimDestruct(RpUVAnim *anim)
{
    _rpUVAnimCustomData *data = (_rpUVAnimCustomData *)anim->customData;
    if (--data->refCount != 0)
        return FALSE;

    RWSRCGLOBAL(memoryFree)(_rpUVAnimCustomDataFreeList, data);
    return TRUE;
}

RwBool RpUVAnimDestroy(RpUVAnim *anim)
{
    if (_rpUVAnimDestruct(anim))
    {
        RtAnimAnimationDestroy(anim);
    }

    return TRUE;
}

#include "uvanimprivate.h"

const RwChar *RpUVAnimGetName(const RpUVAnim *anim)
{
    const _rpUVAnimCustomData *data = (const _rpUVAnimCustomData *)anim->customData;

    return data->name;
}

RpUVAnimInterpolator *RpMaterialUVAnimGetInterpolator(RpMaterial *material, RwUInt32 slot)
{
    return MATERIALUVANIMEXTFROMMATERIAL(material)->interp[slot];
}

RpMaterial *RpMaterialUVAnimSetInterpolator(RpMaterial *material, RpUVAnimInterpolator *interp, RwUInt32 slot)
{
    MATERIALUVANIMEXTFROMMATERIAL(material)->interp[slot] = interp;

    return material;
}
