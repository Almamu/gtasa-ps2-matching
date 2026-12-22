#include "baimage.h"
#include "plcore/baerr.h"

#include <math.h>
#include <string.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/baimage.c#1 $";

/* defined in the OS layer */
#include "os/win/osintf.h"

#define RWIMAGEGLOBAL(var) (RWPLUGINOFFSET(rwImageGlobals, RwEngineInstance, imageModule.globalsOffset)->var)

/* The file's own types (libGTASA's DWARF declares them in baimage.cpp; Android's baimage.h has them) */

typedef struct __rwImage _rwImage;

struct __rwImage
{
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwInt32 stride;
};

extern RwPluginRegistry imageTKList;

extern RwInt32 _rwImageFreeListBlockSize;
extern RwInt32 _rwImageFreeListPreallocBlocks;

/* _rwImageFormatFreeListBlockSize isn't in Android, which drops the block size: its name and value are the SDK's
   baimage.obj's (and the asm's) */
extern RwInt32 _rwImageFormatFreeListBlockSize;
extern RwInt32 _rwImageFormatFreeListPreallocBlocks;

extern RwModuleInfo imageModule;

/* Depths here are bits a pixel (4 and 8 palettised, 32 RGBA): a row is ((depth + 7) >> 3) bytes a pixel, padded to 4
   bytes (`+ 3) & ~3`), and the gamma tables map 0-255. The free lists' 128 and 3 are their block sizes, as their
   variables say (PC #4452) */
