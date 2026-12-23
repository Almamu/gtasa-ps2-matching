// The PS2 inlines nothing in this file (CheckPoolsEmpty at 0x266250 calls GetSlot, GetSize and GetPosition, GetPedRef
// at 0x266440 GetIndex): Metrowerks takes the depth in force at the file's end
#pragma inline_depth(0)
#include <new>
#include <stdio.h>
#include <string.h>
#include "Pools.h"
#include "Dummy.h"
#include "EntryInfoNode.h"
#include "PtrList.h"
#include "World.h"
#include "../Collision/ColModel.h"
#include "../Control/Route.h"
#include "../Objects/CutsceneObject.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/copped.h"
#include "../RwStuff/MemoryMgr.h"
#include "../Task/Task.h"
#include "../Vehicles/Heli.h"

#include "../Buildings/Building.h"
#include "../Task/TaskAllocator/taskallocator.h"
#include "../Weapons/ProjectileInfo.h"

// The original's .bss (b74484-b744c8) has these in this order, Android's: cl lays out globals with an initialiser
// after the others, in definition order (docs/decompiling.md, "The order of a file's .bss"), where without one
// Pools.h's inlines, which read them all, would decide it. Android has none on them; the `= NULL`s stand for what the
// PC binary shows and neither binary can spell out.
CPtrNodeSingleLinkPool *CPools::ms_pPtrNodeSingleLinkPool = NULL;
CPtrNodeDoubleLinkPool *CPools::ms_pPtrNodeDoubleLinkPool = NULL;
CEntryInfoNodePool *CPools::ms_pEntryInfoNodePool = NULL;
CPedPool *CPools::ms_pPedPool = NULL;
CVehiclePool *CPools::ms_pVehiclePool = NULL;
CBuildingPool *CPools::ms_pBuildingPool = NULL;
CObjectPool *CPools::ms_pObjectPool = NULL;
CDummyPool *CPools::ms_pDummyPool = NULL;
CColModelPool *CPools::ms_pColModelPool = NULL;
CTaskPool *CPools::ms_pTaskPool = NULL;
CEventPool *CPools::ms_pEventPool = NULL;
CPointRoutePool *CPools::ms_pPointRoutePool = NULL;
CPatrolRoutePool *CPools::ms_pPatrolRoutePool = NULL;
CNodeRoutePool *CPools::ms_pNodeRoutePool = NULL;
CTaskAllocatorPool *CPools::ms_pTaskAllocatorPool = NULL;
CPedIntelligencePool *CPools::ms_pPedIntelligencePool = NULL;
CPedAttractorPool *CPools::ms_pPedAttractorPool = NULL;

inline void PushMemId(int32 id)
{
    CMemoryMgr::PushMemId(id);
}

inline void PopMemId()
{
    CMemoryMgr::PopMemId();
}

// Pool allocations use memory ID 5 (0x266008).
#pragma push
#pragma optimize_for_size on
void CPools::Initialise()
{
    PushMemId(5);
    ms_pPtrNodeSingleLinkPool = new CPtrNodeSingleLinkPool(NUM_PTRNODE_SINGLES, "PtrNode Single");
    ms_pPtrNodeDoubleLinkPool = new CPtrNodeDoubleLinkPool(NUM_PTRNODE_DOUBLES, "PtrNode Double");
    ms_pEntryInfoNodePool = new CEntryInfoNodePool(NUM_ENTRYINFONODES, "EntryInfoNode");
    ms_pPedPool = new CPedPool(NUM_PEDS, "Peds");
    ms_pVehiclePool = new CVehiclePool(NUM_VEHICLES, "Vehicles");
    ms_pBuildingPool = new CBuildingPool(NUM_BUILDINGS, "Buildings");
    ms_pObjectPool = new CObjectPool(NUM_OBJECTS, "Objects");
    ms_pDummyPool = new CDummyPool(NUM_DUMMIES, "Dummys");
    ms_pColModelPool = new CColModelPool(NUM_COLMODELS, "ColModel");
    ms_pTaskPool = new CTaskPool(NUM_TASKS, "Task");
    ms_pEventPool = new CEventPool(NUM_EVENTS, "Event");
    ms_pPointRoutePool = new CPointRoutePool(NUM_POINTROUTES, "PointRoute");
    ms_pPatrolRoutePool = new CPatrolRoutePool(NUM_PATROLROUTES, "PatrolRoute");
    ms_pNodeRoutePool = new CNodeRoutePool(NUM_NODEROUTES, "NodeRoute");
    ms_pTaskAllocatorPool = new CTaskAllocatorPool(NUM_TASKALLOCATORS, "TaskAllocator");
    PopMemId();
}

#pragma pop
void CPools::ShutDown()
{
    int32 spaces = ms_pPtrNodeSingleLinkPool->GetNoOfUsedSpaces();
    // inferred: the PS2 drops ShutDown, but its object still has the object pool's GetNoOfUsedSpaces (0x2665C0, which
    // CEscalator::Update's GetNoOfFreeSpaces calls) between GetIsFree's copy and the constructors: a body that uses it,
    // ahead of the end of the unit, where its GetIsFree is already compiled (libGTASA's ShutDown has lines 128-196
    // between its count and its deletes, none of them compiled there)
    spaces = ms_pObjectPool->GetNoOfUsedSpaces();

    printf("Shutdown pool started\n");

    delete ms_pPtrNodeSingleLinkPool;
    delete ms_pPtrNodeDoubleLinkPool;
    delete ms_pEntryInfoNodePool;
    delete ms_pPedPool;
    delete ms_pVehiclePool;
    delete ms_pBuildingPool;
    delete ms_pObjectPool;
    delete ms_pDummyPool;
    delete ms_pColModelPool;
    delete ms_pTaskPool;
    delete ms_pEventPool;
    delete ms_pPointRoutePool;
    delete ms_pPatrolRoutePool;
    delete ms_pNodeRoutePool;
    delete ms_pTaskAllocatorPool;
    delete ms_pPedIntelligencePool;
    delete ms_pPedAttractorPool;

    printf("Shutdown pool done\n");
}

// Each pool's count is read into a local nothing reads, the idiom of ShutDown's `spaces` line (Android has it too):
// the release build keeps no check on them, but the original's object still emits every pool's GetNoOfUsedSpaces
// right after its constructor and destructor (550300-550ef0), and writes this function after the pools' deleting
// destructors, both of which cl does only when this function uses them (PC #2018)
// The PS2 compiles this one for size, and counts only the ped, vehicle, task and event pools (0x266250)
#pragma push
#pragma optimize_for_size on
void CPools::CheckPoolsEmpty()
{
    int32 spaces;

    spaces = ms_pPedPool->GetNoOfUsedSpaces();
    spaces = ms_pVehiclePool->GetNoOfUsedSpaces();
    spaces = ms_pTaskPool->GetNoOfUsedSpaces();
    spaces = ms_pEventPool->GetNoOfUsedSpaces();

    CObjectPool &pool = GetObjectPool();
    CObject *pObject;
    int32 i = pool.GetSize();

    while (i--)
    {
        pObject = pool.GetSlot(i);
        if (pObject && pObject->ObjectCreatedBy == GAME_OBJECT)
        {
            printf("Offending object: MI:%d Coors:%f %f %f\n", pObject->GetModelIndex(), pObject->GetPosition().x,
                   pObject->GetPosition().y, pObject->GetPosition().z);
        }
    }

    printf("pools have been cleared \n");
}
#pragma pop

int32 CPools::GetPedRef(CPed *pPed)
{
    return ms_pPedPool->GetIndex(pPed);
}

CPed *CPools::GetPed(int32 nRef)
{
    return ms_pPedPool->GetAt(nRef);
}

int32 CPools::GetVehicleRef(CVehicle *pVehicle)
{
    return ms_pVehiclePool->GetIndex(pVehicle);
}

CVehicle *CPools::GetVehicle(int32 nRef)
{
    return ms_pVehiclePool->GetAt(nRef);
}

int32 CPools::GetObjectRef(CObject *pObject)
{
    return ms_pObjectPool->GetIndex(pObject);
}

CObject *CPools::GetObject(int32 nRef)
{
    return ms_pObjectPool->GetAt(nRef);
}

// The PS2 compiles this one for size, and returns after deleting a temporary object (2664e8: the b and the copy of the
// next block's first instruction it leaves)
#pragma push
#pragma optimize_for_size on
void CPools::MakeSureSlotInObjectPoolIsEmpty(Int32 Slot)
{
    if (!GetObjectPool().GetIsFree(Slot))
    {
        CObject *pOldObject = GetObjectPool().GetSlot(Slot);
        if (pOldObject->ObjectCreatedBy == TEMP_OBJECT)
        {
            CWorld::Remove(pOldObject);
            delete pOldObject;
            return;
        }
        if (!CProjectileInfo::RemoveIfThisIsAProjectile(pOldObject))
        {
            CObject *pNewObject = new CObject(pOldObject->GetModelIndex(), false);
            CWorld::Remove(pOldObject);
            // a whole pool slot (CCutsceneObject's size): the original's object has GetStorageSize's copy (54f690,
            // mov eax, 19Ch) first in the object pool's run, so the size is read through it
            memcpy((void *)pNewObject, (void *)pOldObject, GetObjectPool().GetStorageSize());
            CWorld::Add(pNewObject);
            pOldObject->m_pRwObject = NULL;
            delete pOldObject;
            pNewObject->pReferences = NULL;
        }
    }
}

#pragma pop
Int32 CPools::CheckBuildingAtomics()
{
    CBuildingPool &pool = GetBuildingPool();
    CEntity *pEntity;

    UInt32 i;

    // Android's loop (Pools.cpp:147): it folds away, and as CPool<CBuilding>::GetSlot's copy comes at the end of the
    // unit, the function waits for it, as the original's order has it
    for (i = 0; i < pool.GetSize(); i++)
        pEntity = pool.GetSlot(i);

    return -1;
}

// The task and event pools' GetNoOfUsedSpaces (266fd0, 267170) are compiled for size: Metrowerks emits template
// instances at the file's end, with the pragmas in force there
#pragma optimize_for_size on
