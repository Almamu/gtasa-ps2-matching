#include <rwcore.h>
#include "RenderWare/src/plcore/bamemory.h"
#include "baframe.h"
#include "plcore/batkreg.h"

enum
{
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTDUR_GLOBAL = 0x40000
};

RwPluginRegistry frameTKList = { sizeof(RwFrame), sizeof(RwFrame), 0, 0, NULL, NULL };
RwModuleInfo frameModule;
RwInt32 _rwFrameFreeListBlockSize = 50;
RwInt32 _rwFrameFreeListPreallocBlocks = 1;
/* (0x8290B0) */
RwFreeList frameFreeList;
extern void rwFrameInternalInit(RwFrame *frame);
extern RwFrame *rwFrameCloneRecurse(RwFrame *frame, RwFrame *root);
extern RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 pluginID);
extern RwBool _rwPluginRegistrySetStaticPluginsSize(RwPluginRegistry *registry, RwInt32 size);

#define RWFRAMEFREELIST (*RWPLUGINOFFSET(RwFreeList *, RwEngineInstance, frameModule.globalsOffset))
#define rwObjectTestPrivateFlags(object, flags) (rwObjectGetPrivateFlags(object) & (flags))
/* RenderWare's rwObjectCopy, which the header here doesn't have: the type, subtype and flag bytes. Unlike
 * baclumpapi.c's, the frame clone clears the parent after the object list's initialisation (0x0033EF74), outside the
 * statement macro's barrier. */
#define rwObjectCopy(d, s) \
    do \
    { \
        ((RwUInt8 *)(d))[0] = ((RwUInt8 *)(s))[0]; \
        ((RwUInt8 *)(d))[1] = ((RwUInt8 *)(s))[1]; \
        ((RwUInt8 *)(d))[2] = ((RwUInt8 *)(s))[2]; \
        ((RwUInt8 *)(d))[3] = ((RwUInt8 *)(s))[3]; \
    } while (0)

void *_rwFrameOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    frameModule.globalsOffset = offset;

    RWFRAMEFREELIST =
        RwFreeListCreateAndPreallocateSpace(frameTKList.sizeOfStruct, _rwFrameFreeListBlockSize, 16,
                                            _rwFrameFreeListPreallocBlocks, &frameFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_FRAMELIST);
    if (!RWFRAMEFREELIST)
    {
        return NULL;
    }

    rwLinkListInitialize(&RWSRCGLOBAL(dirtyFrameList));

    frameModule.numInstances++;

    return instance;
}

void *_rwFrameClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWFRAMEFREELIST)
    {
        RwFreeListDestroy(RWFRAMEFREELIST);
        RWFRAMEFREELIST = NULL;
    }

    frameModule.numInstances--;

    return instance;
}

void RwFrameSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwFrameFreeListBlockSize = blockSize;
    _rwFrameFreeListPreallocBlocks = numBlocksToPrealloc;
}

static inline void rwSetHierarchyRoot(RwFrame *frame, RwFrame *root)
{
    frame->root = root;

    frame = frame->child;
    while (frame)
    {
        rwSetHierarchyRoot(frame, root);
        frame = frame->next;
    }
}

RwBool RwFrameDirty(const RwFrame *frame)
{
    RwBool ret;

    ret = rwObjectTestPrivateFlags(RwFrameGetRootMacro(frame),
                                   rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ);

    return ret;
}

RwFrame *RwFrameCreate(void)
{
    RwFrame *frame;

    frame = (RwFrame *)RWSRCGLOBAL(memoryAlloc)(RWFRAMEFREELIST, rwMEMHINTDUR_EVENT | rwID_FRAMELIST);
    if (!frame)
    {
        return NULL;
    }

    rwFrameInternalInit(frame);

    return frame;
}

RwBool RwFrameInit(RwFrame *frame)
{
    rwFrameInternalInit(frame);
    rwObjectSetPrivateFlags(frame, rwObjectGetPrivateFlags(frame) | rwFRAMEPRIVATESTATIC);

    return TRUE;
}

RwMatrix *RwFrameGetLTM(RwFrame *frame)
{
    if (rwObjectTestPrivateFlags(RwFrameGetRootMacro(frame), rwFRAMEPRIVATEHIERARCHYSYNCLTM))
    {
        _rwFrameSyncHierarchyLTM(RwFrameGetRootMacro(frame));
    }

    return &frame->ltm;
}

inline void _rwFrameInternalDeInit(RwFrame *frame)
{
    RwFrame *child;

    _rwPluginRegistryDeInitObject(&frameTKList, frame);

    if (RwFrameGetParent(frame))
    {
        RwFrameRemoveChild(frame);
    }

    if (rwObjectTestPrivateFlags(frame, rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ))
    {
        rwLinkListRemoveLLLink(&frame->inDirtyListLink);
    }

    child = frame->child;
    while (child)
    {
        rwObjectSetParent(child, NULL);
        child = child->next;
    }
}

RwBool RwFrameDestroy(RwFrame *frame)
{
    _rwFrameInternalDeInit(frame);

    RWSRCGLOBAL(memoryFree)(RWFRAMEFREELIST, frame);

    return TRUE;
}

RwBool RwFrameDeInit(RwFrame *frame)
{
    _rwFrameInternalDeInit(frame);

    return TRUE;
}

/* RenderWare's hierarchy clone (rwFrameCloneRecurse, Android's name): defined before RwFrameDestroyHierarchy, which it
 * calls rather than inlines (0x0033EF38). The old frame's root points at its clone while the hierarchy is cloned
 * (_rwFramePurgeClone restores it). */
RwFrame *rwFrameCloneRecurse(RwFrame *oldFrame, RwFrame *newRoot)
{
    RwFrame *newFrame;

    newFrame = (RwFrame *)RWSRCGLOBAL(memoryAlloc)(RWFRAMEFREELIST, rwMEMHINTDUR_EVENT | rwID_FRAMELIST);
    if (!newFrame)
    {
        return NULL;
    }

    if (!newRoot)
    {
        newRoot = newFrame;
    }

    rwObjectCopy(newFrame, oldFrame);

    rwLinkListInitialize(&newFrame->objectList);
    rwObjectSetParent(newFrame, NULL);

    newFrame->modelling = oldFrame->modelling;

    newFrame->child = NULL;
    newFrame->next = NULL;

    newFrame->root = newRoot;

    oldFrame->root = newFrame;

    {
        RwFrame *child;

        child = oldFrame->child;
        while (child)
        {
            RwFrame *newChild = rwFrameCloneRecurse(child, newRoot);

            if (!newChild)
            {
                RwFrameDestroyHierarchy(newFrame);
                return NULL;
            }

            newChild->next = newFrame->child;
            newFrame->child = newChild;
            rwObjectSetParent(newChild, newFrame);

            child = child->next;
        }
    }

    _rwPluginRegistryInitObject(&frameTKList, newFrame);
    _rwPluginRegistryCopyObject(&frameTKList, newFrame, oldFrame);

    return newFrame;
}

static inline void rwFrameDestroyRecurse(RwFrame *frame)
{
    if (frame)
    {
        RwFrame *child;

        child = frame->child;
        while (child)
        {
            RwFrame *next = child->next;

            rwFrameDestroyRecurse(child);
            child = next;
        }

        _rwPluginRegistryDeInitObject(&frameTKList, frame);

        if (rwObjectTestPrivateFlags(frame, rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ))
        {
            rwLinkListRemoveLLLink(&frame->inDirtyListLink);
        }

        RWSRCGLOBAL(memoryFree)(RWFRAMEFREELIST, frame);
    }
}

RwBool RwFrameDestroyHierarchy(RwFrame *frame)
{
    rwFrameDestroyRecurse(frame);

    return TRUE;
}

RwFrame *(RwFrameGetRoot)(const RwFrame *frame)
{
    return RwFrameGetRootMacro(frame);
}

RwFrame *RwFrameAddChildNoUpdate(RwFrame *parent, RwFrame *child)
{
    RwFrame *next;

    if (RwFrameGetParent(child))
    {
        RwFrameRemoveChild(child);
    }

    next = parent->child;
    rwObjectSetParent(child, parent);
    child->next = next;
    parent->child = child;

    rwSetHierarchyRoot(child, parent->root);

    return parent;
}

RwInt32 RwFrameCount(RwFrame *frame)
{
    RwInt32 count = 1;
    RwFrame *child;

    child = frame->child;
    while (child)
    {
        count += RwFrameCount(child);
        child = child->next;
    }

    return count;
}

RwFrame *RwFrameForAllObjects(RwFrame *frame, RwObjectCallBack callBack, void *data)
{
    RwLLLink *cur, *end, *next;

    end = rwLinkListGetTerminator(&frame->objectList);

    for (cur = rwLinkListGetFirstLLLink(&frame->objectList); cur != end; cur = next)
    {
        RwObjectHasFrame *object = rwLLLinkGetData(cur, RwObjectHasFrame, lFrame);

        next = rwLLLinkGetNext(cur);

        if (!callBack((RwObject *)object, data))
        {
            return frame;
        }
    }

    return frame;
}

RwInt32 _rwFrameSetStaticPluginsSize(RwInt32 size)
{
    const RwUInt32 alignedSize = ((RwUInt32)size + 15U) & ~15U;

    return _rwPluginRegistrySetStaticPluginsSize(&frameTKList, alignedSize);
}

RwInt32 RwFrameRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&frameTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RwFrameGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&frameTKList, pluginID);
}

RwBool RwFrameValidatePlugins(const RwFrame *frame)
{
    return TRUE;
}

/* defined before RwFrameUpdateObjects, which it and RwFrameCloneHierarchy call rather than inline (0x33fda0,
   0x33f4f0) */
inline RwFrame *_rwFrameCloneAndLinkClones(RwFrame *root)
{
    RwFrame *newFrame;

    newFrame = rwFrameCloneRecurse(root, NULL);

    if (newFrame)
    {
        rwObjectSetPrivateFlags(newFrame, rwObjectGetPrivateFlags(newFrame) &
                                              ~(rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ));
        RwFrameUpdateObjects(newFrame);
    }

    return newFrame;
}

inline RwFrame *_rwFramePurgeClone(RwFrame *root)
{
    RwFrame *parent;

    parent = RwFrameGetParent(root);
    if (parent)
    {
        rwSetHierarchyRoot(root, parent->root);
    }
    else
    {
        rwSetHierarchyRoot(root, root);
    }

    return root;
}

RwFrame *RwFrameCloneHierarchy(RwFrame *root)
{
    RwFrame *newFrame;

    newFrame = _rwFrameCloneAndLinkClones(root);

    _rwFramePurgeClone(root);

    return newFrame;
}

static inline RwFrame *FrameUpdateObjects(RwFrame *frame)
{
    RwFrame *root = RwFrameGetRootMacro(frame);
    RwUInt32 oldFlags = rwObjectGetPrivateFlags(root);
    if (!(oldFlags & (rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ)))
    {
        rwLinkListAddLLLink(&RWSRCGLOBAL(dirtyFrameList), &root->inDirtyListLink);
    }

    rwObjectSetPrivateFlags(RwFrameGetRootMacro(frame),
                            oldFlags | (rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ));

    rwObjectSetPrivateFlags(frame, rwObjectGetPrivateFlags(frame) |
                                       (rwFRAMEPRIVATESUBTREESYNCLTM | rwFRAMEPRIVATESUBTREESYNCOBJ));

    return frame;
}

RwFrame *RwFrameUpdateObjects(RwFrame *frame)
{
    return FrameUpdateObjects(frame);
}

RwFrame *RwFrameTranslate(RwFrame *frame, const RwV3d *v, RwOpCombineType combine)
{
    RwMatrixTranslate(&frame->modelling, v, combine);
    FrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameScale(RwFrame *frame, const RwV3d *v, RwOpCombineType combine)
{
    RwMatrixScale(&frame->modelling, v, combine);
    FrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameTransform(RwFrame *frame, const RwMatrix *m, RwOpCombineType combine)
{
    RwMatrixTransform(&frame->modelling, m, combine);
    FrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameRotate(RwFrame *frame, const RwV3d *axis, RwReal angle, RwOpCombineType combine)
{
    RwMatrixRotate(&frame->modelling, axis, angle, combine);
    FrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameOrthoNormalize(RwFrame *frame)
{
    RwMatrixOrthoNormalize(&frame->modelling, &frame->modelling);
    FrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameForAllChildren(RwFrame *frame, RwFrameCallBack callBack, void *data)
{
    RwFrame *child;

    child = frame->child;
    while (child)
    {
        RwFrame *next = child->next;

        if (!callBack(child, data))
        {
            return frame;
        }

        child = next;
    }

    return frame;
}

RwFrame *RwFrameAddChild(RwFrame *parent, RwFrame *child)
{
    RwFrame *next;

    if (RwFrameGetParent(child))
    {
        RwFrameRemoveChild(child);
    }

    next = parent->child;
    rwObjectSetParent(child, parent);
    child->next = next;
    parent->child = child;

    rwSetHierarchyRoot(child, parent->root);

    if (rwObjectTestPrivateFlags(child, rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ))
    {
        rwLinkListRemoveLLLink(&child->inDirtyListLink);
        rwObjectSetPrivateFlags(child, rwObjectGetPrivateFlags(child) & ~(rwFRAMEPRIVATEHIERARCHYSYNCLTM |
                                                                          rwFRAMEPRIVATEHIERARCHYSYNCOBJ));
    }

    FrameUpdateObjects(child);

    return parent;
}

RwFrame *RwFrameRemoveChild(RwFrame *child)
{
    RwFrame *curFrame;

    curFrame = RwFrameGetParent(child)->child;

    if (curFrame == child)
    {
        RwFrameGetParent(child)->child = child->next;
    }
    else
    {
        while (curFrame->next != child)
        {
            curFrame = curFrame->next;
        }

        curFrame->next = child->next;
    }

    rwObjectSetParent(child, NULL);
    child->next = NULL;

    rwSetHierarchyRoot(child, child);

    FrameUpdateObjects(child);

    return child;
}

RwFrame *RwFrameSetIdentity(RwFrame *frame)
{
    RwMatrixSetIdentityMacro(&frame->modelling);
    FrameUpdateObjects(frame);

    return frame;
}

/* RenderWare's frame initialiser (rwFrameInternalInit, name invented): defined after its callers, which call it
 * rather than inline it (RwFrameCreate, RwFrameInit). */
void rwFrameInternalInit(RwFrame *frame)
{
    rwObjectInitialize(frame, rwFRAME, 0);
    rwLinkListInitialize(&frame->objectList);

    rwMatrixInitializeIdentity(&frame->modelling, rwMATRIXTYPEORTHONORMAL);
    rwMatrixInitializeIdentity(&frame->ltm, rwMATRIXTYPEORTHONORMAL);

    frame->child = NULL;
    frame->next = NULL;
    frame->root = frame;

    _rwPluginRegistryInitObject(&frameTKList, frame);
}
