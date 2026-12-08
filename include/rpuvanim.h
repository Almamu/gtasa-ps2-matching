/* RenderWare Graphics 3.6: our own header for the PS2 build, filled in as the game needs it. */
#ifndef RPUVANIM_H
#define RPUVANIM_H

#include "rpworld.h"

extern RwBool RpUVAnimPluginAttach(void);
extern RwBool RpMaterialUVAnimExists(const RpMaterial *material);
extern RpMaterial *RpMaterialUVAnimAddAnimTime(RpMaterial *material, RwReal deltaTime);
extern RpMaterial *RpMaterialUVAnimApplyUpdate(RpMaterial *material);
#include "rtdict.h"
extern RtDictSchema _rpUVAnimDictSchema;

#endif
