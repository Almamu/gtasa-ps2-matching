#include <string.h>

#include "skin.h"
#include "bsplit.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/plugin/skin2/bsplit.c#1 $";

RpSkin *_rpSkinSplitDataCreate(RpSkin *skin, RwUInt32 boneLimit, RwUInt32 numMatrices, RwUInt32 numMeshes,
                               RwUInt32 numRLE)
{
    SkinSplitData *skinSplitData;
    RwUInt32 size;

    skinSplitData = &skin->skinSplitData;

    _rpSkinSplitDataDestroy(skin);

    /* one buffer: the matrix remap indices, then two bytes per mesh (the RLE counts) and two per RLE entry */
    size = sizeof(RwUInt8) * (numMatrices + (numMeshes + numRLE) * 2);
    skinSplitData->matrixRemapIndices = (RwUInt8 *)RwMalloc(size, rwID_SKINPLUGIN | rwMEMHINTDUR_EVENT);
    if (skinSplitData->matrixRemapIndices == NULL)
        return NULL;

    memset(skinSplitData->matrixRemapIndices, 0, size);

    skinSplitData->boneLimit = boneLimit;
    skinSplitData->numMeshes = numMeshes;
    skinSplitData->numRLE = numRLE;
    skinSplitData->meshRLECount = &skinSplitData->matrixRemapIndices[numMatrices];
    skinSplitData->meshRLE = &skinSplitData->meshRLECount[numMeshes * 2];

    return skin;
}

RwStream *_rpSkinSplitDataStreamRead(RwStream *stream, RpSkin *skin)
{
    RwInt32 streamSize, numMeshes, numRLE, boneLimit;
    SkinSplitData *skinSplitData;

    skinSplitData = &skin->skinSplitData;

    if (!RwStreamReadInt32(stream, &boneLimit, sizeof(RwInt32)))
        return NULL;

    if (!RwStreamReadInt32(stream, &numMeshes, sizeof(RwInt32)))
        return NULL;

    if (!RwStreamReadInt32(stream, &numRLE, sizeof(RwInt32)))
        return NULL;

    if (numMeshes > 0)
    {
        if (!_rpSkinSplitDataCreate(skin, boneLimit, skin->boneData.numBones, numMeshes, numRLE))
            return NULL;

        streamSize = skin->boneData.numBones + (skinSplitData->numMeshes + skinSplitData->numRLE) * 2;
        if (!RwStreamRead(stream, skinSplitData->matrixRemapIndices, streamSize))
        {
            /* the original frees the split data's address, inside the skin, rather than its buffer */
            RwFree(skinSplitData);
            return NULL;
        }
    }

    return stream;
}
