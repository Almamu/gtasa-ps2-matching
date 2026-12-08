/* RenderWare Graphics 3.6: our own header for the PS2 build, filled in as the game needs it. */
#ifndef RTPNG_H
#define RTPNG_H

#include "rpworld.h"

extern RwImage *RtPNGImageWrite(RwImage *image, const RwChar *imageName);
extern RwImage *RtPNGImageRead(const RwChar *imageName);

#endif
