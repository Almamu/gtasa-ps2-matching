/* RenderWare Graphics 3.6: our own header for the PS2 build, filled in as the game needs it. */
#ifndef RPMATFX_H
#define RPMATFX_H

#include "rpworld.h"

typedef enum RpMatFXMaterialFlags
{
    rpMATFXEFFECTNULL = 0,
    rpMATFXEFFECTBUMPMAP = 1,
    rpMATFXEFFECTENVMAP = 2,
    rpMATFXEFFECTBUMPENVMAP = 3,
    rpMATFXEFFECTDUAL = 4,
    rpMATFXEFFECTUVTRANSFORM = 5,
    rpMATFXEFFECTDUALUVTRANSFORM = 6,
    rpMATFXNUMEFFECTS,
    rpMATFXEFFECTSFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RpMatFXMaterialFlags;

extern RwBool RpMatFXPluginAttach(void);
extern RpMaterial *RpMatFXMaterialSetEffects(RpMaterial *material, RpMatFXMaterialFlags flags);
extern RpMatFXMaterialFlags RpMatFXMaterialGetEffects(const RpMaterial *material);
extern RpAtomic *RpMatFXAtomicEnableEffects(RpAtomic *atomic);
extern RwBool RpMatFXAtomicQueryEffects(RpAtomic *atomic);
extern RpMaterial *RpMatFXMaterialSetEnvMapTexture(RpMaterial *material, RwTexture *texture);
extern RpMaterial *RpMatFXMaterialSetEnvMapCoefficient(RpMaterial *material, RwReal coef);
extern RwTexture *RpMatFXMaterialGetEnvMapTexture(const RpMaterial *material);
extern RwReal RpMatFXMaterialGetEnvMapCoefficient(const RpMaterial *material);
extern RpMaterial *RpMatFXMaterialSetEnvMapFrame(RpMaterial *material, RwFrame *frame);
extern RwFrame *RpMatFXMaterialGetEnvMapFrame(const RpMaterial *material);

#endif
