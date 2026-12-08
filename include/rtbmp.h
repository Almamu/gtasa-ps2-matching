/* RenderWare Graphics 3.6: our own header for the PS2 build, filled in as the game needs it. */
#ifndef RTBMP_H
#define RTBMP_H

#include "rpworld.h"

extern RwImage *RtBMPImageWrite(RwImage *image, const RwChar *imageName);
extern RwImage *RtBMPImageRead(const RwChar *imageName);

#endif
