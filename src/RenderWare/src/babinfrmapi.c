#include <rwcore.h>
#include "plcore/batkreg.h"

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
