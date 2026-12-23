#include "PS2PDSPipeline.h"
#include "PS2DefaultMaterialPipeline.h"
#include <rpworld.h>
#include "RenderWare/src/plcore/batkreg.h"

struct PS2PipelineRegistry
{
    PS2PipelineRegistration *entries;
    RwUInt32 count;
    RwUInt32 capacity;
    bool pipelinesBuilt;  // C++ bool (4 bytes in ee-g++), its own alias set: the material ID's store passes its load
    RwUInt32 initialCapacity;
};

extern PS2PipelineRegistry gPDSPipelineRegistry;
extern "C" PS2PipelineRegistry *PS2PipelineRegistryCreate(PS2PipelineRegistry *pRegistry, RwUInt32 capacity);
extern "C" PS2PipelineRegistry *PS2PipelineRegistryAdd(PS2PipelineRegistry *pRegistry,
    PS2PipelineRegistration *pRegistration);
extern "C" PS2PipelineRegistration *FindPS2PipelineRegistration(PS2PipelineRegistry *pRegistry, RwUInt32 pipelineId);

struct PS2PDSPluginGlobals
{
    RwInt32 pluginOffset;
    RwInt32 reserved;  // Unused by the engine open and close callbacks.
    RwInt32 numInstances;
    PS2PipelineRegistry registry;
};

// the plug-in's globals, in .data (name invented); the code reaches the registry in them as gPDSPipelineRegistry as
// well, a symbol of its own (RpPDSPluginAttach loads both addresses, 0x003C1758)
PS2PDSPluginGlobals gPDSPluginGlobals = {0};
extern "C" PS2PipelineRegistry *PS2PipelineRegistryBuildPipelines(PS2PipelineRegistry *pRegistry);
extern "C" void PS2PipelineRegistryDestroy(PS2PipelineRegistry *pRegistry);

static const RwUInt32 PDS_DEFAULT_CAPACITY = 9;
static const RwUInt32 rwMEMHINTDUR_GLOBAL = 0x40000;
static const RwUInt32 rwMEMHINTFLAG_RESIZABLE = 0x1000000;

extern "C" RwInt32 RpWorldSectorRegisterPlugin(RwInt32 size, RwUInt32 pluginId, RwPluginObjectConstructor constructor,
    RwPluginObjectDestructor destructor, RwPluginObjectCopy copy);
extern "C" RwInt32 RpMaterialSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);
extern "C" RwInt32 RpAtomicSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);
extern "C" RwInt32 RpWorldSectorSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);

extern "C" RxPipeline *RpPDSSkyObjPipeCreate(PS2AtomicPipelineDefinition *pDefinition);

#define PDSERROR(code) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_PDSPLUGIN; \
        error.errorCode = _rwerror(code); \
        RwErrorSet(&error); \
    } while (0)

// Build a registration's pipeline (name invented). An inline function: the default case's RwError lives in the
// inlined frame, whose address integrate.c keeps in a pseudo set where the inlined body starts, so the game stores the
// pluginID through $a2 = sp+0x10, set in the switch's first test's delay slot (0x003C1B10), as _rwStreamInitialize
// does for its inlined StreamMemoryInitialize's error (0x00337A28)
static inline void BuildPipeline(PS2PipelineRegistry *pRegistry, PS2PipelineRegistration *pEntry)
{
    switch (pEntry->definitionType)
    {
    case 1:
        pEntry->pPipeline = RpPDSSkyMatPipeCreate((PS2DefaultMaterialPipelineDefinition *)pEntry->pDefinition);
        pEntry->pPipeline->pluginData = pEntry->pipelineId;
        break;
    case 2:
    {
        PS2AtomicPipelineDefinition *pDefinition = (PS2AtomicPipelineDefinition *)pEntry->pDefinition;
        if (pEntry->materialPipelineId)
        {
            for (RwUInt32 j = 0; j < pRegistry->count; ++j)
            {
                if (pEntry->materialPipelineId == pRegistry->entries[j].pipelineId)
                {
                    pDefinition->pMaterialPipeline = pRegistry->entries[j].pPipeline;
                    break;
                }
            }
        }
        else
            pDefinition->pMaterialPipeline = NULL;
        pEntry->pPipeline = RpPDSSkyObjPipeCreate(pDefinition);
        pEntry->pPipeline->pluginData = pEntry->pipelineId;
        break;
    }
    default:
        PDSERROR(1);
        break;
    }
}

extern "C" void *PDSEngineOpen(void *instance, RwInt32 offset, RwInt32 size);
extern "C" void *PDSEngineClose(void *instance, RwInt32 offset, RwInt32 size);
extern "C" RwBool PDSMaterialRightsCallBack(void *object, RwInt32 offset, RwInt32 size, RwUInt32 pipelineId);
extern "C" RwBool PDSAtomicRightsCallBack(void *object, RwInt32 offset, RwInt32 size, RwUInt32 pipelineId);
extern "C" RwBool PDSWorldSectorRightsCallBack(void *object, RwInt32 offset, RwInt32 size, RwUInt32 pipelineId);

extern "C" RwBool RpPDSPluginAttach(RwInt32 initialCapacity)
{
    PS2PipelineRegistryCreate(&gPDSPipelineRegistry, initialCapacity);
    gPDSPluginGlobals.registry.initialCapacity = initialCapacity;
    gPDSPluginGlobals.pluginOffset = RwEngineRegisterPlugin(0, rwID_PDSPLUGIN, PDSEngineOpen, PDSEngineClose);
    RpMaterialRegisterPlugin(0, rwID_PDSPLUGIN, NULL, NULL, NULL);
    RpAtomicRegisterPlugin(0, rwID_PDSPLUGIN, NULL, NULL, NULL);
    RpWorldSectorRegisterPlugin(0, rwID_PDSPLUGIN, NULL, NULL, NULL);
    RpMaterialSetStreamRightsCallBack(rwID_PDSPLUGIN, PDSMaterialRightsCallBack);
    RpAtomicSetStreamRightsCallBack(rwID_PDSPLUGIN, PDSAtomicRightsCallBack);
    RpWorldSectorSetStreamRightsCallBack(rwID_PDSPLUGIN, PDSWorldSectorRightsCallBack);
    return TRUE;
}

extern "C" PS2PipelineRegistration *RegisterPS2Pipeline(PS2PipelineRegistration *pRegistration)
{
    PS2PipelineRegistry *pRegistry = &gPDSPipelineRegistry;
    if (!pRegistry->entries)
        pRegistry = PS2PipelineRegistryCreate(pRegistry, pRegistry->initialCapacity);

    PS2PipelineRegistryAdd(pRegistry, pRegistration);
    return pRegistration;
}

extern "C" RxPipeline *GetPS2Pipeline(RwUInt32 pipelineId)
{
    PS2PipelineRegistration *pRegistration = FindPS2PipelineRegistration(&gPDSPipelineRegistry, pipelineId);
    return pRegistration ? pRegistration->pPipeline : NULL;
}

// Construct the registered pipelines when the first engine instance opens (0x003C18C0).
extern "C" void *PDSEngineOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    if (!gPDSPluginGlobals.numInstances)
        PS2PipelineRegistryBuildPipelines(&gPDSPluginGlobals.registry);
    ++gPDSPluginGlobals.numInstances;
    return instance;
}

// Tear down the registry after the last engine instance closes (0x003C1910).
extern "C" void *PDSEngineClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (!--gPDSPluginGlobals.numInstances)
        PS2PipelineRegistryDestroy(&gPDSPluginGlobals.registry);
    return instance;
}

// The plugin assigns the registered material pipeline when streaming material rights (0x003C17F8).
extern "C" RwBool PDSMaterialRightsCallBack(void *object, RwInt32 offset, RwInt32 size, RwUInt32 pipelineId)
{
    RpMaterial *pMaterial = static_cast<RpMaterial *>(object);
    pMaterial->pipeline = GetPS2Pipeline(pipelineId);
    return TRUE;
}

// Atomic stream rights use the pipeline ID as well (0x003C1808).
extern "C" RwBool PDSAtomicRightsCallBack(void *object, RwInt32 offset, RwInt32 size, RwUInt32 pipelineId)
{
    RpAtomic *pAtomic = static_cast<RpAtomic *>(object);
    pAtomic->pipeline = GetPS2Pipeline(pipelineId);
    return TRUE;
}

// World sector stream rights resolve the pipeline from the stored ID (0x003C19B8).
extern "C" RwBool PDSWorldSectorRightsCallBack(void *object, RwInt32 offset, RwInt32 size, RwUInt32 pipelineId)
{
    RpWorldSector *pSector = static_cast<RpWorldSector *>(object);
    pSector->pipeline = GetPS2Pipeline(pipelineId);
    return TRUE;
}

// Add a registration, building its pipeline at once when the registry's are built already (0x003C19E8).
// The duplicate's RwError takes sp+0x00, the default case's BuildPipeline's frame (sp+0x10).
// The unit is built with -fstrict-aliasing: the realloc hook's load (a function pointer) doesn't depend on the doubled
// capacity's store, which the game makes in the call's delay slot (0x003C1AB8). The new entry takes the registration's
// ID and type first (both loads before either store, 0x003C1ADC: both RwUInt32, one alias set, so the locals), then
// its definition, no pipeline yet and the material pipeline's ID, whose store passes the pipelinesBuilt flag's load
// (a bool, 0x003C1B04). The definition's store is a union member's (alias set 0), which keeps the entries' and the
// flag's loads after it.
extern "C" PS2PipelineRegistry *PS2PipelineRegistryAdd(PS2PipelineRegistry *pRegistry,
    PS2PipelineRegistration *pRegistration)
{
    PS2PipelineRegistration *pEntry;
    RwUInt32 i;

    for (i = 0; i < pRegistry->count; ++i)
    {
        if (pRegistry->entries[i].pipelineId == pRegistration->pipelineId)
            break;
    }
    if (i < pRegistry->count)
    {
        PDSERROR(2);
        pRegistry = NULL;
    }
    else
    {
        if (pRegistry->count == pRegistry->capacity)
        {
            pRegistry->capacity *= 2;
            pRegistry->entries = static_cast<PS2PipelineRegistration *>(RwRealloc(pRegistry->entries,
                pRegistry->capacity * sizeof(PS2PipelineRegistration),
                rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_GLOBAL | rwID_PDSPLUGIN));
        }

        pEntry = &pRegistry->entries[pRegistry->count++];
        RwUInt32 pipelineId = pRegistration->pipelineId;
        RwUInt32 definitionType = pRegistration->definitionType;
        pEntry->pipelineId = pipelineId;
        pEntry->definitionType = definitionType;
        pEntry->pDefinition = pRegistration->pDefinition;
        pEntry->pPipeline = NULL;
        pEntry->materialPipelineId = pRegistration->materialPipelineId;

        if (pRegistry->pipelinesBuilt)
            BuildPipeline(pRegistry, pEntry);
    }
    return pRegistry;
}

// Build every registered pipeline, the material ones first, as the first engine instance opens (0x003C1BF0).
// Each loop tests the entry in place before taking its address: indexed in a load, the entry's offset comes first in
// the add (addu s0, s3, v0 at 0x003C1C2C), where an address taken up front adds it to the entries.
extern "C" PS2PipelineRegistry *PS2PipelineRegistryBuildPipelines(PS2PipelineRegistry *pRegistry)
{
    PS2PipelineRegistration *pEntry;
    RwUInt32 i, j;

    for (i = 0; i < pRegistry->count; ++i)
    {
        if (pRegistry->entries[i].definitionType == 1)
        {
            pEntry = &pRegistry->entries[i];
            pEntry->pPipeline = RpPDSSkyMatPipeCreate((PS2DefaultMaterialPipelineDefinition *)pEntry->pDefinition);
            pEntry->pPipeline->pluginData = pEntry->pipelineId;
        }
    }

    for (i = 0; i < pRegistry->count; ++i)
    {
        if (pRegistry->entries[i].definitionType == 2)
        {
            pEntry = &pRegistry->entries[i];
            PS2AtomicPipelineDefinition *pDefinition = (PS2AtomicPipelineDefinition *)pEntry->pDefinition;
            RwUInt32 materialPipelineId = pEntry->materialPipelineId;
            if (materialPipelineId)
            {
                for (j = 0; j < pRegistry->count; ++j)
                {
                    if (materialPipelineId == pRegistry->entries[j].pipelineId)
                    {
                        pDefinition->pMaterialPipeline = pRegistry->entries[j].pPipeline;
                        break;
                    }
                }
            }
            else
                pDefinition->pMaterialPipeline = NULL;
            pEntry->pPipeline = RpPDSSkyObjPipeCreate(pDefinition);
            pEntry->pPipeline->pluginData = pEntry->pipelineId;
        }
    }

    pRegistry->pipelinesBuilt = true;
    return pRegistry;
}

extern "C" PS2PipelineRegistry *PS2PipelineRegistryCreate(PS2PipelineRegistry *pRegistry, RwUInt32 capacity)
{
    if (!capacity)
        capacity = PDS_DEFAULT_CAPACITY;

    pRegistry->entries = static_cast<PS2PipelineRegistration *>(RwMalloc(capacity * sizeof(PS2PipelineRegistration),
        rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_GLOBAL | rwID_PDSPLUGIN));
    pRegistry->count = 0;
    pRegistry->capacity = capacity;
    pRegistry->pipelinesBuilt = false;
    return pRegistry;
}

extern "C" void PS2PipelineRegistryDestroy(PS2PipelineRegistry *pRegistry)
{
    for (RwUInt32 i = 0; i < pRegistry->count; ++i)
    {
        if (pRegistry->entries[i].pPipeline)
            RxPipelineDestroy(pRegistry->entries[i].pPipeline);
    }
    RwFree(pRegistry->entries);
    pRegistry->count = pRegistry->capacity = 0;
    pRegistry->entries = NULL;
    pRegistry->pipelinesBuilt = false;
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
