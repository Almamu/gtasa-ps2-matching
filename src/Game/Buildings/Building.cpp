#include "Building.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../Renderer/Streaming.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (848f10-848fb0, PC #383)
#include "../Vehicles/handlingMgr.h"
// the PC's windows.h, <initguid.h>, WinIoCtl.h, dplay.h and <ios> (for the PC .rdata's GUIDs) are gone: the PS2 has none
// Pools.h after <ios>, as the original's layout has it: Building.obj's CPools::GetBuildingPool copy (403df0) comes after
// LOCALE.H's ___dummy (403de0), so the unit read Pools.h after the C++ header (PC #4885)
#include "../Core/Pools.h"

CBuilding::CBuilding()
{
    SetTypeBuilding();
    SetUsesCollision(true);
}

void *CBuilding::operator new(size_t nSize)
{
    return CPools::GetBuildingPool().New();
}

// Inline on the PS2: ~CBuilding's deleting destructor (2018c0) calls CPool::Delete itself, and there's no copy of its own
inline void CBuilding::operator delete(void *pVoid)
{
    CPools::GetBuildingPool().Delete((CBuilding *)pVoid);
}

void CBuilding::ReplaceWithNewModel(int32 index)
{
    DeleteRwObject();

    if (CModelInfo::GetModelInfo(m_nModelIndex)->GetNumRefs() == 0)
        CStreaming::RemoveModel(m_nModelIndex);

    m_nModelIndex = index;
}

// Android nests the test of the pool in an if (pBuilding) and returns false when IsValidPtr is false. Here the null test
// returns on its own, before the push of esi, and the pool test jumps to false with true falling through: only an early
// return for NULL and an if returning true give both
bool IsBuildingPointerValid(CBuilding *pBuilding)
{
    if (pBuilding == NULL)
        return false;
    if (CPools::GetBuildingPool().IsValidPtr(pBuilding))
        return true;
    return false;
}

void CAnimatedBuilding::PreRender()
{
    if (m_pRwObject)
    {
        CEntity::PreRender();

        UpdateRwFrame();
        UpdateRpHAnim();
    }
}
