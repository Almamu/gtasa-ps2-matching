#include "PS2PDSPipeline.h"
#include "PS2DefaultMaterialPipeline.h"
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

// the plug-in's globals, in .data (name unknown); the code reaches the registry in them as D_00604A7C as well, a
// symbol of its own (RpPDSPluginAttach loads both addresses, 0x003C1758)
PS2PDSPluginGlobals D_00604A70 = {0};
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

extern "C" RxPipeline *func_003C2160(PS2AtomicPipelineDefinition *pDefinition);

#define PDSERROR(code) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_PDSPLUGIN; \
        error.errorCode = func_003331D8(code); \
        func_003332A0(&error); \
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
        pEntry->pPipeline = func_003C1F30((PS2DefaultMaterialPipelineDefinition *)pEntry->pDefinition);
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
        pEntry->pPipeline = func_003C2160(pDefinition);
        pEntry->pPipeline->pluginData = pEntry->pipelineId;
        break;
    }
    default:
        PDSERROR(1);
        break;
    }
}

// Add a registration, building its pipeline at once when the registry's are built already (0x003C19E8).
// The duplicate's RwError takes sp+0x00, the default case's BuildPipeline's frame (sp+0x10).
// The new entry takes the registration's ID and type first (both loads before either store, 0x003C1ADC: without
// -fstrict-aliasing a load can't pass a store through another pointer), then its definition, no pipeline yet and the
// material pipeline's ID.
// Not matched yet (129 instructions, 12 lines differ): the game stores the doubled capacity in the realloc's delay
// slot, after the hook's load, so its value ($a3) lives across the arguments' setup; here the store precedes that load
// in the RTL and may alias it (the hook's load depends on it in the .sched), so sched1 keeps it first and the doubled
// capacity takes the size's $a1. The material pipeline ID's store is likewise in the pipelinesBuilt test's delay slot in
// the game (0x003C1B04), after that load. -fstrict-aliasing gives the realloc's order but changes the duplicate
// search's registers (48 lines); the doubled capacity inside the size argument, a scalar (non-struct) load of the hook
// and a pipelineId local for the search change nothing or more.
extern "C" PS2PipelineRegistry *func_003C19E8(PS2PipelineRegistry *pRegistry, PS2PipelineRegistration *pRegistration)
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
extern "C" PS2PipelineRegistry *func_003C1BF0(PS2PipelineRegistry *pRegistry)
{
    PS2PipelineRegistration *pEntry;
    RwUInt32 i, j;

    for (i = 0; i < pRegistry->count; ++i)
    {
        if (pRegistry->entries[i].definitionType == 1)
        {
            pEntry = &pRegistry->entries[i];
            pEntry->pPipeline = func_003C1F30((PS2DefaultMaterialPipelineDefinition *)pEntry->pDefinition);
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
            pEntry->pPipeline = func_003C2160(pDefinition);
            pEntry->pPipeline->pluginData = pEntry->pipelineId;
        }
    }

    pRegistry->pipelinesBuilt = TRUE;
    return pRegistry;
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

// RenderWare's built-in PDS pipelines, which PluginAttach (Main.cpp) registers: the generic world's (its material,
// atomic and world sector pipelines), the immediate mode's and the skin's, after the plugin's globals
// (0x604A90-0x604D70). Names invented
extern "C" const RwUInt32 vu_00604D70[], vu_00607C20[], vu_0060B5E0[], vu_0060D070[], vu_0060EDC0[], vu_00611820[],
    vu_00614310[], vu_006174A0[], vu_0061B130[], vu_0061CE90[], vu_0061EEB0[], vu_00621BE0[];
extern const PS2MaterialCluster D_00601530;
extern const PS2MaterialCluster D_00601550;
extern const PS2MaterialCluster D_00601570;
extern const PS2MaterialCluster D_00601580;
extern const PS2MaterialCluster D_00601590;
extern "C" RwUInt32 D_00667D20[];
extern "C" RwUInt32 D_00667D30[];
extern "C" RwBool func_00393E18();
extern "C" RwBool func_00392658();
extern "C" RwBool SkyMaterialInstance();
extern "C" RwBool func_00392750();
extern "C" RwBool func_00394E38();
extern "C" RwBool SkyIm3DMaterialInstance();
extern "C" RwBool func_00394530();
extern "C" RwBool SkyIm3DMaterialPostMesh();
extern "C" RwBool RpPDS_G3_Skin_PS2AllInstanceCallBack();
extern "C" RwBool RxPS2AllDefaultAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern "C" RwBool RpWorldSectorPS2AllObjectSetupCallBack(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern "C" RwBool SkyIm3DObjectSetupCallBack(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern "C" RwBool func_003C2ED8(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

// the generic material pipelines' VU programs, by transform type (D_00667D20 gives them)
const RwUInt32 *gPDSGenericVU1Transforms[8] = {
    vu_00611820, vu_00607C20, vu_0060EDC0, vu_00604D70, vu_0060D070, vu_0060D070, vu_0060B5E0, vu_0060B5E0
};
// the table and its number of entries, as the pipeline definitions take them (main's small data)
RwUInt32 D_00667D20[2] = { (RwUInt32)gPDSGenericVU1Transforms, 8 };

PS2DefaultMaterialPipelineDefinition gPDSGenericMatPipeDefinition = {
    rwID_PDSPLUGIN, 1,
    {{&D_00601530, 0}, {&D_00601550, 2}, {&D_00601570, 4}, {&D_00601580, 5}, {NULL, 10}, {NULL, 10}, {NULL, 10},
     {NULL, 10}, {NULL, 10}, {NULL, 10}},
    {4, 4, 0x45, 0x17, 0x114},
    D_00667D20,
    {(void (*)())func_00393E18, (void (*)())func_00392658, (void (*)())SkyMaterialInstance,
     (void (*)())func_00392750, NULL}
};

PS2AtomicPipelineDefinition gPDSGenericAtomicPipeDefinition = {
    rwID_PDSPLUGIN, 2, RxPS2AllDefaultAtomicSetup, NULL, NULL
};

PS2AtomicPipelineDefinition gPDSGenericSectorPipeDefinition = {
    rwID_PDSPLUGIN, 3, RpWorldSectorPS2AllObjectSetupCallBack, NULL, NULL
};

PS2DefaultMaterialPipelineDefinition gPDSIm3DMatPipeDefinition = {
    rwID_PDSPLUGIN, 4,
    {{&D_00601530, 0}, {&D_00601550, 2}, {&D_00601570, 4}, {&D_00601580, 5}, {NULL, 10}, {NULL, 10}, {NULL, 10},
     {NULL, 10}, {NULL, 10}, {NULL, 10}},
    {4, 4, 0x45, 0x17, 0x114},
    D_00667D20,
    {NULL, (void (*)())func_00394E38, (void (*)())SkyIm3DMaterialInstance,
     (void (*)())func_00394530, (void (*)())SkyIm3DMaterialPostMesh}
};

PS2DefaultMaterialPipelineDefinition gPDSIm3DMatPipe2Definition = {
    rwID_PDSPLUGIN, 5,
    {{&D_00601530, 0}, {&D_00601550, 2}, {&D_00601570, 4}, {&D_00601580, 5}, {NULL, 10}, {NULL, 10}, {NULL, 10},
     {NULL, 10}, {NULL, 10}, {NULL, 10}},
    {1, 4, 0x45, 0x22, 0x114},
    D_00667D20,
    {NULL, (void (*)())func_00394E38, (void (*)())SkyIm3DMaterialInstance,
     (void (*)())func_00394530, (void (*)())SkyIm3DMaterialPostMesh}
};

PS2AtomicPipelineDefinition gPDSIm3DObjPipeDefinition = {
    rwID_PDSPLUGIN, 6, SkyIm3DObjectSetupCallBack, NULL, NULL
};

PS2AtomicPipelineDefinition gPDSIm3DObjPipe2Definition = {
    rwID_PDSPLUGIN, 7, SkyIm3DObjectSetupCallBack, NULL, NULL
};

// the skin material pipeline's VU programs (D_00667D30 gives them)
const RwUInt32 *gPDSSkinVU1Transforms[8] = {
    vu_00621BE0, vu_006174A0, vu_0061EEB0, vu_00614310, vu_0061CE90, vu_0061CE90, vu_0061B130, vu_0061B130
};
RwUInt32 D_00667D30[2] = { (RwUInt32)gPDSSkinVU1Transforms, 8 };

PS2DefaultMaterialPipelineDefinition gPDSSkinMatPipeDefinition = {
    rwID_PDSPLUGIN, 0x10001,
    {{&D_00601530, 0}, {&D_00601550, 2}, {&D_00601570, 4}, {&D_00601580, 5}, {&D_00601590, 6}, {NULL, 10},
     {NULL, 10}, {NULL, 10}, {NULL, 10}, {NULL, 10}},
    {4, 5, 0x2B, 0x0E, 0xD7},
    D_00667D30,
    {(void (*)())func_00393E18, (void (*)())func_00392658, (void (*)())RpPDS_G3_Skin_PS2AllInstanceCallBack,
     (void (*)())func_00392750, NULL}
};

PS2AtomicPipelineDefinition gPDSSkinAtomicPipeDefinition = {
    rwID_PDSPLUGIN, 0x10002, func_003C2ED8, NULL, NULL
};
