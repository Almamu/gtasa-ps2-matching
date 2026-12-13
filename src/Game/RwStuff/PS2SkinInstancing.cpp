#include "../Pipes/PS2VertexADC.h"
#include <rpskin.h>

// The PS2 skin globals keep the geometry plugin offset at 0x006011C8.
struct PS2SkinGlobals
{
    RwInt32 engineOffset;
    RwInt32 atomicOffset;
    RwInt32 geometryOffset;
};

extern PS2SkinGlobals D_006011C0;
extern "C" RwBool func_00392DF0(RxPS2AllPipeData *pData); // RpAtomicPS2AllInstance
extern "C" void func_003C2D78(RpMesh *pMesh, const RpSkin *pSkin, void *pWeightCluster); // _rpSkinWeightsInstancing

extern "C" RwBool RpPDS_G3_Skin_PS2AllInstanceCallBack(RxPS2AllPipeData *pData,
                                                     void **clusterData, RwUInt32)
{
    RpAtomic *atomic = static_cast<RpAtomic *>(pData->sourceObject);
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);
    if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
    {
        RwUInt8 *skinData = reinterpret_cast<RwUInt8 *>(geometry) + D_006011C0.geometryOffset;
        const RpSkin *skin = *reinterpret_cast<RpSkin *const *>(skinData);
        func_00392DF0(pData);
        func_003C2D78(pData->mesh, skin, clusterData[0]);
    }

    return TRUE;
}
