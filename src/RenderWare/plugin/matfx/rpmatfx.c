/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/plugin/matfx/rpmatfx.c#1 $";

/* The PS2 build's rpmatfx.c is in sky2/ (#1086): the material callbacks, the stream callbacks, the bump map setter,
   GenBumpedTextureName and _rpMatFXTextureMaskCreate are in matfxattach.cpp, matfxmaterial.cpp and matfxstream.cpp,
   which the game built as C++. Nothing of the PC file is left that they don't define. */

/* So it includes nothing: ee-gcc 2.95 drops an unreferenced static once a header with #pragma once is read (matfx.h,
   effectPipes.h), and the exe has the id, right before matfxmaterial.cpp's read-only data. */
