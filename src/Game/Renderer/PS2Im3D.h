#pragma once

#include <rpworld.h>

#include "RenderWare/src/pipe/p2/baim3d.h"

extern "C" RwBool func_0035AF60();
extern "C" RwBool SetPipelineClippingEnabled(RwBool clip);
extern "C" RxPipeline *RxPipelineExecute(RxPipeline *pipe, void *data, RwBool heapReset);
