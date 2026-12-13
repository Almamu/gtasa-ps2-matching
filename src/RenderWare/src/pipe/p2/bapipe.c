#include "pipelineglobals.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/pipe/p2/bapipe.c#1 $";

/* config/functions.csv files these four (807c40-807c8f) under babinfrm.cpp (#374), but the SDK's bapipe.obj
 * (rwcore.lib) has them, as Android's bapipe.cpp does */

extern RwBool _rxPipelineOpen(void);
extern RwBool _rxPipelineClose(void);

void *_rwRenderPipelineOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    D_0066C370 = offset;

    if (!_rxPipelineOpen())
    {
        return NULL;
    }

    return instance;
}

void *_rwRenderPipelineClose(void *instance, RwInt32 offset, RwInt32 size)
{
    _rxPipelineClose();

    return instance;
}

RwBool _rwPipeAttach(void)
{
    return TRUE;
}

void _rwPipeInitForCamera(const RwCamera *camera)
{
}
