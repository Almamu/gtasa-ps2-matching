#pragma once

#include <rpworld.h>

#include "RenderWare/src/pipe/p2/baim3d.h"

extern "C" RwBool RpSkyGetTrueTLClipper();
extern "C" RwBool RpSkySelectTrueTLClipper(RwBool clip);
extern "C" RxPipeline *RxPipelineExecute(RxPipeline *pipe, void *data, RwBool heapReset);
