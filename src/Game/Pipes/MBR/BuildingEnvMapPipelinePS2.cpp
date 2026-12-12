#include <rwcore.h>

struct RxPS2AllPipeData;

extern "C" RwBool func_00393E18(RxPS2AllPipeData *pData);
extern "C" void func_005090C0(RxPS2AllPipeData *pData, const RwChar *pPipelineName);
extern "C" void func_00508F00();
extern const RwChar D_006293C0[]; // "CVBuildingDNEnvMapPipe"

// The day/night environment-map material pipeline registers these callbacks at 0x008A31F0, 0x008A31F8 and 0x008A3200.
// Callback names are invented.
RwBool BuildingDNEnvMapInstanceTest(RxPS2AllPipeData *pData)
{
    return func_00393E18(pData);
}

RwBool BuildingDNEnvMapInstance(RxPS2AllPipeData *pData)
{
    func_005090C0(pData, D_006293C0);
    return FALSE;
}

RwBool BuildingDNEnvMapPostMesh(RxPS2AllPipeData *)
{
    func_00508F00();
    return TRUE;
}
