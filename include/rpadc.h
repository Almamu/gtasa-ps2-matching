/* RenderWare Graphics 3.6's ADC plugin (rpadc): our own header for the PS2 build, filled in as the game needs it. */
#ifndef RPADC_H
#define RPADC_H

#include "rpworld.h"

/* The plugin's code (0x48CC40-0x48DC30) is gcc-built and its names are invented: a geometry's ADC flags, NULL until
   they're made (0x48D6A0), and making them for its tristrips (0x48D520, TRUE when done). The pipelines' atomic setups
   call them for a tristripped geometry first */
extern "C" RwInt8 *ADCGeometryGetFlags(RpGeometry *pGeometry);
extern "C" RwBool ADCGeometryConvertStrips(RpGeometry *pGeometry);

#endif /* RPADC_H */
