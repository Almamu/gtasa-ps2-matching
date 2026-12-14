#include <rwcore.h>
#include "plcore/batkreg.h"
#include "plcore/baerr.h"

#define _rwerror func_003331D8
#define RwErrorSet func_003332A0

enum { rwMEMHINTDUR_GLOBAL = 0x40000, rwID_COREPLUGIN = 1, E_RW_NOMEM = 0x80000013 };

extern RwBool _rwFrameListDirtyListUpdate;
extern RwPluginRegistry frameTKList;
extern RwInt32 _rwPluginRegistryAddPlgnStrmlwysCB(RwPluginRegistry *registry, RwUInt32 pluginID,
                                                 RwPluginDataChunkAlwaysCallBack callback);

void RwFrameListSetAutoUpdate(RwBool flag)
{
    _rwFrameListDirtyListUpdate = flag;
}

RwInt32 RwFrameRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                    RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&frameTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RwFrameSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&frameTKList, pluginID, alwaysCB);

    return plug;
}

RwBool _rwFrameListFindFrame(const rwFrameList *frameList, const RwFrame *frame, RwInt32 *npIndex)
{
    RwInt32 i = 0;
    RwFrame **current;

    if (i < frameList->numFrames)
    {
        current = frameList->frames;
        do
        {
            if (*current == frame)
            {
                *npIndex = i;
                return TRUE;
            }
            ++i;
            ++current;
        } while (i < frameList->numFrames);
    }

    return FALSE;
}

rwFrameList *_rwFrameListDeinitialize(rwFrameList *frameList)
{
    if (frameList->numFrames)
    {
        RwFree(frameList->frames);
    }

    return frameList;
}

static inline RwBool breadthFirst(RwFrame ***frameListPos, RwFrame *frame)
{
    if (frame)
    {
        **frameListPos = frame;
        (*frameListPos)++;

        breadthFirst(frameListPos, frame->next);

        breadthFirst(frameListPos, frame->child);
    }

    return TRUE;
}

rwFrameList *_rwFrameListInitialize(rwFrameList *frameList, RwFrame *frame)
{
    RwInt32 numFrames;
    RwFrame **fppFrames;
    RwFrame **fppCur;
    RwFrame ***cursor;

    numFrames = RwFrameCount(frame);

    fppFrames = (RwFrame **)RwMalloc(sizeof(RwFrame *) * numFrames, rwMEMHINTDUR_GLOBAL | rwID_FRAMELIST);
    if (!fppFrames)
    {
        RWERRORCORE((E_RW_NOMEM, sizeof(RwFrame *) * numFrames));
        return NULL;
    }

    /* Write the root followed by its child hierarchy (0x0033B720–0x0033B754). */
    fppCur = fppFrames;
    cursor = &fppCur;
    if (frame)
    {
        *fppCur = frame;
        fppCur++;

        breadthFirst(cursor, frame->child);
    }

    frameList->numFrames = numFrames;
    frameList->frames = fppFrames;

    return frameList;
}
