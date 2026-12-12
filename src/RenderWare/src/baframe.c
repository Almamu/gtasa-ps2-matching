#include "baframe.h"

/* The numbers left in this file: the free list's block size and the static plugins' size rounded up to 4 bytes (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/baframe.c#1 $";

/* The SDK's own baframe.obj (rwcore.lib) has the game's bytes for every function here. config/functions.csv lists
 * RwFrameSetFreeListCreateParams to _rwFrameInit (7efed0-7f040f) under baim3d.cpp (#360), but they're this file's, in
 * this order, in the SDK's object as in Android. The rest of the file is #361's */

#define RWFRAMEGLOBAL(var) (RWPLUGINOFFSET(rwFrameGlobals, RwEngineInstance, frameModule.globalsOffset)->var)

/* Android's (sizeof(RwFrame) is the original's 0xa4): the first of the file's .data (8e2270) */
RwPluginRegistry frameTKList = {sizeof(RwFrame), sizeof(RwFrame), 0, 0, NULL, NULL};

extern RwInt32 _rwFrameFreeListBlockSize;
extern RwInt32 _rwFrameFreeListPreallocBlocks;

extern RwModuleInfo frameModule;

extern void func_0033FF40(RwFrame *frame, RwFrame *root);

static RwFrame *rwFrameCloneRecurse(RwFrame *oldFrame, RwFrame *newRoot)
{
    RwFrame *newFrame;

    newFrame = (RwFrame *)RwFreeListAlloc(RWFRAMEGLOBAL(frames), rwMEMHINTDUR_EVENT | rwID_FRAMELIST);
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

    newFrame->modelling = oldFrame->modelling;

    newFrame->child = NULL;
    newFrame->next = NULL;

    newFrame->root = newRoot;

    /* the old frame's root points at its clone while the hierarchy is cloned (_rwFramePurgeClone restores it) */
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

RwFrame *_rwFrameCloneAndLinkClones(RwFrame *root)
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

RwFrame *_rwFramePurgeClone(RwFrame *root)
{
    RwFrame *parent;

    parent = RwFrameGetParent(root);
    if (parent)
    {
        func_0033FF40(root, parent->root);
    }
    else
    {
        func_0033FF40(root, root);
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

void _rwFrameInit(RwFrame *frame)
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

void _rwFrameInternalDeInit(RwFrame *frame)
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

    RwFreeListFree(RWFRAMEGLOBAL(frames), frame);

    return TRUE;
}

RwBool RwFrameDeInit(RwFrame *frame)
{
    _rwFrameInternalDeInit(frame);

    return TRUE;
}

static void rwFrameDestroyRecurse(RwFrame *frame)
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

        RwFreeListFree(RWFRAMEGLOBAL(frames), frame);
    }
}

RwBool RwFrameDestroyHierarchy(RwFrame *frame)
{
    rwFrameDestroyRecurse(frame);

    return TRUE;
}

RwFrame *RwFrameUpdateObjects(RwFrame *frame)
{
    RwUInt32 oldFlags;

    oldFlags = rwObjectGetPrivateFlags(RwFrameGetRootMacro(frame));
    if (!(oldFlags & (rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ)))
    {
        rwLinkListAddLLLink(&RWSRCGLOBAL(dirtyFrameList), &RwFrameGetRootMacro(frame)->inDirtyListLink);
    }

    rwObjectSetPrivateFlags(RwFrameGetRootMacro(frame),
                            oldFlags | (rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ));

    rwObjectSetPrivateFlags(frame, rwObjectGetPrivateFlags(frame) |
                                       (rwFRAMEPRIVATESUBTREESYNCLTM | rwFRAMEPRIVATESUBTREESYNCOBJ));

    return frame;
}

RwFrame *RwFrameAddChild(RwFrame *parent, RwFrame *child)
{
    if (RwFrameGetParent(child))
    {
        RwFrameRemoveChild(child);
    }

    child->next = parent->child;
    parent->child = child;
    rwObjectSetParent(child, parent);

    func_0033FF40(child, parent->root);

    if (rwObjectTestPrivateFlags(child, rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ))
    {
        rwLinkListRemoveLLLink(&child->inDirtyListLink);
        rwObjectSetPrivateFlags(child, rwObjectGetPrivateFlags(child) & ~(rwFRAMEPRIVATEHIERARCHYSYNCLTM |
                                                                          rwFRAMEPRIVATEHIERARCHYSYNCOBJ));
    }

    RwFrameUpdateObjects(child);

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

    func_0033FF40(child, child);

    RwFrameUpdateObjects(child);

    return child;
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
            break;
        }

        child = next;
    }

    return frame;
}

RwFrame *RwFrameTranslate(RwFrame *frame, const RwV3d *v, RwOpCombineType combine)
{
    RwMatrixTranslate(&frame->modelling, v, combine);
    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameScale(RwFrame *frame, const RwV3d *v, RwOpCombineType combine)
{
    RwMatrixScale(&frame->modelling, v, combine);
    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameTransform(RwFrame *frame, const RwMatrix *m, RwOpCombineType combine)
{
    RwMatrixTransform(&frame->modelling, m, combine);
    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameRotate(RwFrame *frame, const RwV3d *axis, RwReal angle, RwOpCombineType combine)
{
    RwMatrixRotate(&frame->modelling, axis, angle, combine);
    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameSetIdentity(RwFrame *frame)
{
    RwMatrixSetIdentityMacro(&frame->modelling);
    RwFrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameOrthoNormalize(RwFrame *frame)
{
    RwMatrixOrthoNormalize(&frame->modelling, &frame->modelling);
    RwFrameUpdateObjects(frame);

    return frame;
}
