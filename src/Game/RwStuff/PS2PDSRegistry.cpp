#include "PS2PDSPipeline.h"
#include <rpworld.h>
#include "RenderWare/src/plcore/batkreg.h"

struct PS2PipelineRegistry
{
    PS2PipelineRegistration *entries;
    RwUInt32 count;
    RwUInt32 capacity;
    RwBool pipelinesBuilt;
    RwUInt32 initialCapacity;
};

extern PS2PipelineRegistry D_00604A7C;
extern "C" PS2PipelineRegistry *func_003C1D48(PS2PipelineRegistry *pRegistry, RwUInt32 capacity);
extern "C" PS2PipelineRegistry *func_003C19E8(PS2PipelineRegistry *pRegistry, PS2PipelineRegistration *pRegistration);
extern "C" PS2PipelineRegistration *FindPS2PipelineRegistration(PS2PipelineRegistry *pRegistry, RwUInt32 pipelineId);

extern "C" PS2PipelineRegistration *RegisterPS2Pipeline(PS2PipelineRegistration *pRegistration)
{
    PS2PipelineRegistry *pRegistry = &D_00604A7C;
    if (!pRegistry->entries)
        pRegistry = func_003C1D48(pRegistry, pRegistry->initialCapacity);

    func_003C19E8(pRegistry, pRegistration);
    return pRegistration;
}

extern "C" RxPipeline *GetPS2Pipeline(RwUInt32 pipelineId)
{
    PS2PipelineRegistration *pRegistration = FindPS2PipelineRegistration(&D_00604A7C, pipelineId);
    return pRegistration ? pRegistration->pPipeline : NULL;
}

// The plugin assigns the registered material pipeline when streaming material rights (0x003C17F8).
extern "C" RwBool func_003C1958(void *object, RwInt32 offset, RwInt32 size, RwUInt32 pipelineId)
{
    RpMaterial *pMaterial = static_cast<RpMaterial *>(object);
    pMaterial->pipeline = GetPS2Pipeline(pipelineId);
    return TRUE;
}

// Atomic stream rights use the pipeline ID as well (0x003C1808).
extern "C" RwBool func_003C1988(void *object, RwInt32 offset, RwInt32 size, RwUInt32 pipelineId)
{
    RpAtomic *pAtomic = static_cast<RpAtomic *>(object);
    pAtomic->pipeline = GetPS2Pipeline(pipelineId);
    return TRUE;
}

struct PS2PDSPluginGlobals
{
    RwInt32 pluginOffset;
    RwInt32 reserved;  // Unused by the engine open and close callbacks.
    RwInt32 numInstances;
    PS2PipelineRegistry registry;
};

extern PS2PDSPluginGlobals D_00604A70;
extern "C" PS2PipelineRegistry *func_003C1BF0(PS2PipelineRegistry *pRegistry);
extern "C" void func_003C1DB0(PS2PipelineRegistry *pRegistry);

// Construct the registered pipelines when the first engine instance opens (0x003C18C0).
extern "C" void *func_003C18C0(void *instance, RwInt32 offset, RwInt32 size)
{
    if (!D_00604A70.numInstances)
        func_003C1BF0(&D_00604A70.registry);
    ++D_00604A70.numInstances;
    return instance;
}

// Tear down the registry after the last engine instance closes (0x003C1910).
extern "C" void *func_003C1910(void *instance, RwInt32 offset, RwInt32 size)
{
    if (!--D_00604A70.numInstances)
        func_003C1DB0(&D_00604A70.registry);
    return instance;
}

static const RwUInt32 PDS_DEFAULT_CAPACITY = 9;
static const RwUInt32 rwMEMHINTDUR_GLOBAL = 0x40000;
static const RwUInt32 rwMEMHINTFLAG_RESIZABLE = 0x1000000;

extern "C" PS2PipelineRegistry *func_003C1D48(PS2PipelineRegistry *pRegistry, RwUInt32 capacity)
{
    if (!capacity)
        capacity = PDS_DEFAULT_CAPACITY;

    pRegistry->entries = static_cast<PS2PipelineRegistration *>(RwMalloc(capacity * sizeof(PS2PipelineRegistration),
        rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_GLOBAL | rwID_PDSPLUGIN));
    pRegistry->count = 0;
    pRegistry->capacity = capacity;
    pRegistry->pipelinesBuilt = FALSE;
    return pRegistry;
}

extern "C" void func_003C1DB0(PS2PipelineRegistry *pRegistry)
{
    for (RwUInt32 i = 0; i < pRegistry->count; ++i)
    {
        if (pRegistry->entries[i].pPipeline)
            RxPipelineDestroy(pRegistry->entries[i].pPipeline);
    }
    RwFree(pRegistry->entries);
    pRegistry->count = pRegistry->capacity = 0;
    pRegistry->entries = NULL;
    pRegistry->pipelinesBuilt = FALSE;
}

extern "C" RwInt32 RpWorldSectorRegisterPlugin(RwInt32 size, RwUInt32 pluginId, RwPluginObjectConstructor constructor,
    RwPluginObjectDestructor destructor, RwPluginObjectCopy copy);
extern "C" RwInt32 RpMaterialSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);
extern "C" RwInt32 RpAtomicSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);
extern "C" RwInt32 RpWorldSectorSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);

// World sector stream rights resolve the pipeline from the stored ID (0x003C19B8).
extern "C" RwBool func_003C19B8(void *object, RwInt32 offset, RwInt32 size, RwUInt32 pipelineId)
{
    RpWorldSector *pSector = static_cast<RpWorldSector *>(object);
    pSector->pipeline = GetPS2Pipeline(pipelineId);
    return TRUE;
}

extern "C" RwBool RpPDSPluginAttach(RwInt32 initialCapacity)
{
    func_003C1D48(&D_00604A7C, initialCapacity);
    D_00604A70.registry.initialCapacity = initialCapacity;
    D_00604A70.pluginOffset = RwEngineRegisterPlugin(0, rwID_PDSPLUGIN, func_003C18C0, func_003C1910);
    RpMaterialRegisterPlugin(0, rwID_PDSPLUGIN, NULL, NULL, NULL);
    RpAtomicRegisterPlugin(0, rwID_PDSPLUGIN, NULL, NULL, NULL);
    RpWorldSectorRegisterPlugin(0, rwID_PDSPLUGIN, NULL, NULL, NULL);
    RpMaterialSetStreamRightsCallBack(rwID_PDSPLUGIN, func_003C1958);
    RpAtomicSetStreamRightsCallBack(rwID_PDSPLUGIN, func_003C1988);
    RpWorldSectorSetStreamRightsCallBack(rwID_PDSPLUGIN, func_003C19B8);
    return TRUE;
}

extern "C" PS2PipelineRegistration *FindPS2PipelineRegistration(PS2PipelineRegistry *pRegistry, RwUInt32 pipelineId)
{
    for (RwUInt32 i = 0; i < pRegistry->count; ++i)
    {
        if (pipelineId == pRegistry->entries[i].pipelineId)
            return &pRegistry->entries[i];
    }
    return NULL;
}
