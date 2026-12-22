// INIT.PM's part of the PS2's other vehicle renderer (VehicleRendererPS2.cpp): what CGame's initialisation runs once
#include "CarFXRenderer.h"
#include "MBR/CustomCarEnvMapPipeline.h"

RwBool CreateVehicleEnvMapPipeline();  // 0x0089D430, name invented

RwBool CVehicleRendererPS2::Initialise()
{
    if (!CreateVehicleEnvMapPipeline())
        return FALSE;

    if (!CVehiclePipelinePS2::CreatePipe())
        return FALSE;

    return TRUE;
}
