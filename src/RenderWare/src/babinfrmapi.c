#include <rwcore.h>
#include "plcore/batkreg.h"
#include "plcore/baerr.h"

#define _rwerror func_003331D8
#define RwErrorSet func_003332A0

enum
{
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwID_COREPLUGIN = 1,
    E_RW_NOMEM = 0x80000013,
    rwCHUNKHEADERSIZE = 12,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwLIBRARYBUILD = 0xFFFF
};

extern RwInt32 _rwPluginRegistryGetSize(const RwPluginRegistry *registry, const void *object);
extern RwStream *func_00332E50(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern const RwPluginRegistry *_rwPluginRegistryWriteDataChunks(const RwPluginRegistry *registry, RwStream *stream,
                                                               const void *object);

#define RwStreamWriteChunkHeader(stream, type, size) \
    func_00332E50(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)

typedef struct _rwStreamFrame rwStreamFrame;

struct _rwStreamFrame
{
    RwV3d right;
    RwV3d up;
    RwV3d at;
    RwV3d pos;
    RwInt32 parentIndex;
    RwUInt32 data;
};

typedef struct _rwStreamFrameList rwStreamFrameList;

struct _rwStreamFrameList
{
    RwInt32 numFrames;
};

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

inline RwBool _rwFrameListFindFrame(const rwFrameList *frameList, const RwFrame *frame, RwInt32 *npIndex)
{
    RwInt32 i;

    for (i = 0; i < frameList->numFrames; ++i)
    {
        if (frameList->frames[i] == frame)
        {
            *npIndex = i;
            return TRUE;
        }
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

static inline RwUInt32 FrameListStreamGetSizeActual(const rwFrameList *frameList)
{
    RwUInt32 size;

    size = sizeof(rwStreamFrameList);
    size += frameList->numFrames * sizeof(rwStreamFrame);

    return size;
}

inline RwUInt32 _rwFrameListStreamGetSize(const rwFrameList *frameList)
{
    RwUInt32 size;
    RwInt32 i;

    size = FrameListStreamGetSizeActual(frameList) + rwCHUNKHEADERSIZE;

    for (i = 0; i < frameList->numFrames; i++)
    {
        RwFrame *frame = frameList->frames[i];

        size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&frameTKList, frame);
    }

    return size;
}

const rwFrameList *_rwFrameListStreamWrite(const rwFrameList *frameList, RwStream *stream)
{
    rwStreamFrameList fl;
    RwInt32 i;

    if (!RwStreamWriteChunkHeader(stream, rwID_FRAMELIST, _rwFrameListStreamGetSize(frameList)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, FrameListStreamGetSizeActual(frameList)))
    {
        return NULL;
    }

    fl.numFrames = frameList->numFrames;

    if (!RwStreamWrite(stream, &fl, sizeof(fl)))
    {
        return NULL;
    }

    for (i = 0; i < frameList->numFrames; i++)
    {
        rwStreamFrame f;
        RwFrame *frame = frameList->frames[i];
        RwFrame *parent;
        RwMatrix *mat;

        mat = &frame->modelling;

        f.right = mat->right;
        f.up = mat->up;
        f.at = mat->at;
        f.pos = mat->pos;

        /* A root or a parent outside the list serializes with index -1 (0x0033B17C–0x0033B260). */
        parent = RwFrameGetParent(frame);
        if (parent)
        {
            if (!_rwFrameListFindFrame(frameList, parent, &f.parentIndex))
            {
                f.parentIndex = -1;
            }
        }
        else
        {
            f.parentIndex = -1;
        }

        f.data = rwMatrixGetFlags(mat);

        if (!RwStreamWrite(stream, &f, sizeof(f)))
        {
            return NULL;
        }
    }

    for (i = 0; i < frameList->numFrames; i++)
    {
        RwFrame *frame = frameList->frames[i];

        if (!_rwPluginRegistryWriteDataChunks(&frameTKList, stream, frame))
        {
            return NULL;
        }
    }

    return frameList;
}
