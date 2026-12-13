#include "../../src/pipe/p2/p2nodetypes.h"

typedef struct SkyMaterialPipeData
{
    RwUInt32 reserved[2];
    void *sourceObject;
} SkyMaterialPipeData;

extern RwBool func_00392DF0(SkyMaterialPipeData *data);
extern RwBool func_00396018(SkyMaterialPipeData *data);

/* The node uses the low byte of RpWorldSector::type (-1) to distinguish sectors from atomics (0x00393EBC). */
RwBool SkyMaterialInstance(SkyMaterialPipeData *data)
{
    if (*(const RwUInt8 *)data->sourceObject == (RwUInt8)-1)
        return func_00396018(data);
    return func_00392DF0(data);
}

typedef const RwUInt32 *SkyVifProgram;

/* Private data for the PS2AllMat.csl node at 0x006013C0. */
typedef struct SkyMaterialNodeData
{
    void *preInstance;
    void *allocate;
    void *instance;
    void *bridge;
    void *postMesh;
    RwUInt32 vuDataSize;
    const SkyVifProgram *vifPrograms;
    RwUInt32 numVifPrograms;
} SkyMaterialNodeData;

extern RxNodeDefinition D_006013C0;
extern const SkyVifProgram D_00600EC0[32];

RxNodeDefinition *func_00395758(void)
{
    return &D_006013C0;
}

RxPipelineNode *func_00395AE0(RxPipelineNode *node, RwUInt32 vuDataSize)
{
    SkyMaterialNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    data->vuDataSize = vuDataSize;
    return node;
}

RxPipelineNode *func_00395B10(RxPipelineNode *node, const SkyVifProgram *programs, RwUInt32 numPrograms)
{
    SkyMaterialNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    if (programs)
    {
        if (!numPrograms)
            return NULL;
        data->vifPrograms = programs;
        data->numVifPrograms = numPrograms;
    }
    else
    {
        data->numVifPrograms = sizeof(D_00600EC0) / sizeof(D_00600EC0[0]);
        data->vifPrograms = D_00600EC0;
    }

    return node;
}

/* Name inferred from the VU program table and count at 0x00395B60. */
const SkyVifProgram *GetSkyMaterialVifPrograms(RxPipelineNode *node, RwUInt32 *numPrograms)
{
    const SkyMaterialNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    if (numPrograms)
        *numPrograms = data->numVifPrograms;
    return data->vifPrograms;
}

enum SkyMaterialCallbackType
{
    SKY_MATERIAL_PRE_INSTANCE = 1,
    SKY_MATERIAL_ALLOCATE,
    SKY_MATERIAL_INSTANCE,
    SKY_MATERIAL_BRIDGE,
    SKY_MATERIAL_POST_MESH
};

RxPipelineNode *func_00395B90(RxPipelineNode *node, RwUInt32 callbackType, void *callback)
{
    SkyMaterialNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    switch (callbackType)
    {
        case SKY_MATERIAL_PRE_INSTANCE:
            data->preInstance = callback;
            return node;
        case SKY_MATERIAL_ALLOCATE:
            if (!callback)
                return NULL;
            data->allocate = callback;
            return node;
        case SKY_MATERIAL_INSTANCE:
            if (!callback)
                return NULL;
            data->instance = callback;
            return node;
        case SKY_MATERIAL_BRIDGE:
            if (!callback)
                return NULL;
            data->bridge = callback;
            return node;
        case SKY_MATERIAL_POST_MESH:
            data->postMesh = callback;
            return node;
        default:
            return NULL;
    }
}
