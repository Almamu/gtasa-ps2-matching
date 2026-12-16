#ifndef BSPLIT_H
#define BSPLIT_H

#include "skin.h"

extern RpSkin *_rpSkinSplitDataCreate(RpSkin *skin, RwUInt32 boneLimit, RwUInt32 numMatrices, RwUInt32 numMeshes,
                                      RwUInt32 numRLE);
extern RwBool _rpSkinSplitDataDestroy(RpSkin *skin);
extern RwUInt8 *_rpSkinGetMeshBoneRemapIndices(RpSkin *skin);
extern RwUInt8 *_rpSkinGetMeshBoneRLECount(RpSkin *skin);
extern RwUInt8 *_rpSkinGetMeshBoneRLE(RpSkin *skin);

extern RwStream *_rpSkinSplitDataStreamWrite(RwStream *stream, const RpSkin *skin);

extern RwStream *_rpSkinSplitDataStreamRead(RwStream *stream, RpSkin *skin);

extern RwInt32 _rpSkinSplitDataStreamGetSize(const RpSkin *skin);

#endif /* BSPLIT_H */
