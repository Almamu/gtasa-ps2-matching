#ifndef RW_BAPIPE_H
#define RW_BAPIPE_H

#include <rwcore.h>

/* Partial: declarations are added as decompiled units need them (Android's bapipe.h). _rxPipelineGlobalsOffset and
 * RXPIPELINEGLOBAL come from rwcore.h */

/* functions (defined in bapipe.c) */
void *_rwRenderPipelineOpen(void *instance, RwInt32 offset, RwInt32 size);
void *_rwRenderPipelineClose(void *instance, RwInt32 offset, RwInt32 size);
RwBool _rwPipeAttach(void);
void _rwPipeInitForCamera(const RwCamera *camera);

#endif /* RW_BAPIPE_H */
