#include "MBR/CustomBuildingPipeline.h"
#include "MBR/CustomBuildingDNPipeline.h"
#include "../RwStuff/PS2PDSPipeline.h"
#include "../RwStuff/PS2MaterialPipeline.h"
#include <string.h>

static const RwUInt32 BUILDING_PDS_PIPELINE_ID = 0x53F20080;
static const RwUInt32 BUILDING_DAY_NIGHT_PDS_PIPELINE_ID = 0x53F20082;
static const RwUInt32 PS2_ATOMIC_PIPELINE_DEFINITION = 2;

RwBool BuildingAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern PS2MaterialCluster D_008566B0;
extern PS2MaterialCluster D_008566C0;
extern PS2MaterialCluster D_008566D0;
extern const RwUInt32 D_008A2F70[];
extern const RwUInt32 vu_005D5AA0[];
extern const RwUInt32 *D_00626130[];
extern PS2MaterialCluster D_00857C80;
extern PS2MaterialCluster D_00857C90;
extern PS2MaterialCluster D_00857CA0;
extern const RwUInt32 D_008A3020[];
extern const RwUInt32 vu_005D8150[];
extern const RwUInt32 *D_0062638C[];

static const RwUInt32 BUILDING_MATERIAL_PIPELINE_ID = 0x53F20081;
static const RwUInt32 BUILDING_DAY_NIGHT_MATERIAL_PIPELINE_ID = 0x53F20083;
static const RwUInt32 PS2_MATERIAL_PIPELINE_DEFINITION = 1;

static inline RxPipeline *CreateBuildingMaterialPipeline(PS2MaterialCluster &position, PS2MaterialCluster &texCoords,
    PS2MaterialCluster &colour, RwUInt32 colourFormat, const RwUInt32 *definition, RwUInt32 pipelineId)
{
    memcpy(&position, &D_00601590, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(position, VifUnpackCommand(VIF_UNPACK_V4_16));

    memcpy(&texCoords, &D_006015A0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(texCoords, VifUnpackCommand(VIF_UNPACK_V2_16));

    memcpy(&colour, &D_006015B0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(colour, VifUnpackCommand(colourFormat, VIF_UNPACK_UNSIGNED));

    PS2PipelineRegistration registration;
    registration.pDefinition = definition;
    registration.materialPipelineId = 0;
    registration.pipelineId = pipelineId;
    registration.definitionType = PS2_MATERIAL_PIPELINE_DEFINITION;
    registration.pPipeline = NULL;
    RegisterPS2Pipeline(&registration);
    return GetPS2Pipeline(pipelineId);
}


extern "C" RxPipeline *func_0089E550()
{
    D_00626130[0] = vu_005D5AA0;
    return CreateBuildingMaterialPipeline(D_008566B0, D_008566C0, D_008566D0,
        VIF_UNPACK_V4_8, D_008A2F70, BUILDING_MATERIAL_PIPELINE_ID);
}

extern "C" RxPipeline *func_0089E7A0()
{
    D_0062638C[1] = vu_005D8150;
    return CreateBuildingMaterialPipeline(D_00857C80, D_00857C90, D_00857CA0,
        VIF_UNPACK_V4_16, D_008A3020, BUILDING_DAY_NIGHT_MATERIAL_PIPELINE_ID);
}

RwBool BuildingDayNightAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

template <RwUInt32 PipelineId, PS2AtomicSetupCallback Setup>
static inline RxPipeline *CreateBuildingAtomicPipeline(RxPipeline *pMaterialPipeline)
{
    if (pMaterialPipeline == NULL)
        return NULL;

    static PS2AtomicPipelineDefinition definition = {
        rwID_PDSPLUGIN, PipelineId, Setup, NULL, pMaterialPipeline
    };
    PS2PipelineRegistration registration;
    registration.pDefinition = &definition;
    registration.materialPipelineId = 0;
    registration.pipelineId = PipelineId;
    registration.definitionType = PS2_ATOMIC_PIPELINE_DEFINITION;
    registration.pPipeline = NULL;
    RegisterPS2Pipeline(&registration);
    return GetPS2Pipeline(PipelineId);
}

RwBool CCustomBuildingPipeline::CreatePipe()
{
    MatPipeline = func_0089E550();
    if (MatPipeline == NULL)
        return FALSE;

    ObjPipeline = CreateBuildingAtomicPipeline<BUILDING_PDS_PIPELINE_ID, BuildingAtomicPipelineSetup>(MatPipeline);
    if (ObjPipeline == NULL)
        return FALSE;

    return TRUE;
}

RwBool CCustomBuildingDNPipeline::CreatePipe()
{
    MatPipeline = func_0089E7A0();
    if (MatPipeline == NULL)
        return FALSE;

    ObjPipeline = CreateBuildingAtomicPipeline<BUILDING_DAY_NIGHT_PDS_PIPELINE_ID, BuildingDayNightAtomicPipelineSetup>(MatPipeline);
    if (ObjPipeline == NULL)
        return FALSE;

    return TRUE;
}

static inline RxPipeline *CreateBuildingEnvMapMaterialPipeline(PS2MaterialCluster &position, PS2MaterialCluster &texCoords,
    PS2MaterialCluster &colour, PS2MaterialCluster &envMapColour, RwUInt32 colourFormat,
    const RwUInt32 *definition, RwUInt32 pipelineId)
{
    memcpy(&position, &D_00601590, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(position, VifUnpackCommand(VIF_UNPACK_V4_16));

    memcpy(&texCoords, &D_006015A0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(texCoords, VifUnpackCommand(VIF_UNPACK_V2_16));

    memcpy(&colour, &D_006015B0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(colour, VifUnpackCommand(colourFormat, VIF_UNPACK_UNSIGNED));

    memcpy(&envMapColour, &D_006015C0, sizeof(PS2MaterialCluster));
    SetPS2MaterialClusterUnpack(envMapColour, VifUnpackCommand(VIF_UNPACK_V4_8));

    PS2PipelineRegistration registration;
    registration.pDefinition = definition;
    registration.materialPipelineId = 0;
    registration.pipelineId = pipelineId;
    registration.definitionType = PS2_MATERIAL_PIPELINE_DEFINITION;
    registration.pPipeline = NULL;
    RegisterPS2Pipeline(&registration);
    return GetPS2Pipeline(pipelineId);
}

extern PS2MaterialCluster D_0086BE40;
extern PS2MaterialCluster D_0086BE50;
extern PS2MaterialCluster D_0086BE60;
extern PS2MaterialCluster D_0086BE70;

extern const RwUInt32 D_008A30D0[];
extern const RwUInt32 vu_005E0710[];
extern const RwUInt32 *D_006293E0[];

extern "C" RxPipeline *func_0089E9F0()
{
    // TODO(#672) Recover the original VU program table initializer.
    D_006293E0[4] = vu_005E0710;
    D_006293E0[5] = vu_005E0710;
    D_006293E0[1] = vu_005E0710;
    D_006293E0[6] = vu_005E0710;
    D_006293E0[7] = vu_005E0710;
    D_006293E0[2] = vu_005E0710;
    D_006293E0[3] = vu_005E0710;
    D_006293E0[12] = vu_005E0710;
    D_006293E0[13] = vu_005E0710;
    D_006293E0[8] = vu_005E0710;
    D_006293E0[9] = vu_005E0710;
    D_006293E0[14] = vu_005E0710;
    D_006293E0[15] = vu_005E0710;
    D_006293E0[10] = vu_005E0710;
    D_006293E0[11] = vu_005E0710;
    D_006293E0[0] = vu_005E0710;

    return CreateBuildingEnvMapMaterialPipeline(D_0086BE40, D_0086BE50, D_0086BE60, D_0086BE70,
        VIF_UNPACK_V4_8, D_008A30D0, 0x53F2008D);
}

RwBool BuildingEnvMapAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern RxPipeline *D_0066C91C;
extern RxPipeline *D_0066C920;

extern "C" RwBool func_0089EC50()
{
    D_0066C91C = func_0089E9F0();
    if (D_0066C91C == NULL)
        return FALSE;

    D_0066C920 = CreateBuildingAtomicPipeline<0x53F2008C, BuildingEnvMapAtomicPipelineSetup>(D_0066C91C);
    if (D_0066C920 == NULL)
        return FALSE;

    return TRUE;
}

extern PS2MaterialCluster D_0086BDC0;
extern PS2MaterialCluster D_0086BDD0;
extern PS2MaterialCluster D_0086BDE0;
extern PS2MaterialCluster D_0086BDF0;

extern const RwUInt32 D_008A3180[];
extern const RwUInt32 vu_005E1FD0[];
extern const RwUInt32 *D_00629340[];

extern "C" RxPipeline *func_0089ED10()
{
    // TODO(#672) Recover the original VU program table initializer.
    D_00629340[4] = vu_005E1FD0;
    D_00629340[5] = vu_005E1FD0;
    D_00629340[0] = vu_005E1FD0;
    D_00629340[1] = vu_005E1FD0;
    D_00629340[6] = vu_005E1FD0;
    D_00629340[7] = vu_005E1FD0;
    D_00629340[2] = vu_005E1FD0;
    D_00629340[3] = vu_005E1FD0;
    D_00629340[12] = vu_005E1FD0;
    D_00629340[13] = vu_005E1FD0;
    D_00629340[8] = vu_005E1FD0;
    D_00629340[9] = vu_005E1FD0;
    D_00629340[14] = vu_005E1FD0;
    D_00629340[15] = vu_005E1FD0;
    D_00629340[10] = vu_005E1FD0;
    D_00629340[11] = vu_005E1FD0;

    return CreateBuildingEnvMapMaterialPipeline(D_0086BDC0, D_0086BDD0, D_0086BDE0, D_0086BDF0,
        VIF_UNPACK_V4_16, D_008A3180, 0x53F2008F);
}

RwBool BuildingDayNightEnvMapAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern RxPipeline *D_0066C900;
extern RxPipeline *D_0066C904;

extern "C" RwBool func_0089EF70()
{
    D_0066C900 = func_0089ED10();
    if (D_0066C900 == NULL)
        return FALSE;

    D_0066C904 = CreateBuildingAtomicPipeline<0x53F2008E, BuildingDayNightEnvMapAtomicPipelineSetup>(D_0066C900);
    if (D_0066C904 == NULL)
        return FALSE;

    return TRUE;
}

extern PS2MaterialCluster D_0088D0A0;
extern PS2MaterialCluster D_0088D0B0;
extern PS2MaterialCluster D_0088D0C0;
extern const RwUInt32 D_008A3230[];
extern const RwUInt32 vu_005E62D0[];
extern const RwUInt32 *D_0064A350[];

extern "C" RxPipeline *func_0089F030()
{
    D_0064A350[0] = vu_005E62D0;
    return CreateBuildingMaterialPipeline(D_0088D0A0, D_0088D0B0, D_0088D0C0,
        VIF_UNPACK_V4_8, D_008A3230, 0x53F20091);
}

RwBool BuildingUVAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern RxPipeline *D_0066CB48;
extern RxPipeline *D_0066CB4C;

extern "C" RwBool func_0089F1C0()
{
    D_0066CB48 = func_0089F030();
    if (D_0066CB48 == NULL)
        return FALSE;

    D_0066CB4C = CreateBuildingAtomicPipeline<0x53F20090, BuildingUVAtomicPipelineSetup>(D_0066CB48);
    if (D_0066CB4C == NULL)
        return FALSE;

    return TRUE;
}

extern PS2MaterialCluster D_0088D070;
extern PS2MaterialCluster D_0088D080;
extern PS2MaterialCluster D_0088D090;
extern const RwUInt32 D_008A32E0[];
extern const RwUInt32 vu_005E89D0[];
extern const RwUInt32 *D_0064A2B0[];

extern "C" RxPipeline *func_0089F280()
{
    D_0064A2B0[0] = vu_005E89D0;
    return CreateBuildingMaterialPipeline(D_0088D070, D_0088D080, D_0088D090,
        VIF_UNPACK_V4_16, D_008A32E0, 0x53F20093);
}

RwBool BuildingDayNightUVAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern RxPipeline *D_0066CB40;
extern RxPipeline *D_0066CB44;

extern "C" RwBool func_0089F410()
{
    D_0066CB40 = func_0089F280();
    if (D_0066CB40 == NULL)
        return FALSE;

    D_0066CB44 = CreateBuildingAtomicPipeline<0x53F20092, BuildingDayNightUVAtomicPipelineSetup>(D_0066CB40);
    if (D_0066CB44 == NULL)
        return FALSE;

    return TRUE;
}


bool RegisterBuildingPipelines()
{
    if (!CCustomBuildingPipeline::CreatePipe())
        return false;

    if (!CCustomBuildingDNPipeline::CreatePipe())
        return false;

    if (!func_0089EC50())
        return false;

    if (!func_0089EF70())
        return false;

    if (!func_0089F1C0())
        return false;

    if (!func_0089F410())
        return false;

    return true;
}
