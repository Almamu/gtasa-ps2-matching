#include "effectPipes.h"
#include "d3d9/effectPipesD3D9.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/plugin/matfx/rpmatfx.c#1 $";

/* The PS2 build's rpmatfx.c is in sky2/ (#1086): the material callbacks, the stream callbacks, the bump map setter,
   GenBumpedTextureName and _rpMatFXTextureMaskCreate are in matfxattach.cpp, matfxmaterial.cpp and matfxstream.cpp,
   which the game built as C++. Nothing of the PC file is left that they don't define. */
