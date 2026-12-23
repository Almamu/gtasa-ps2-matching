#pragma once

#include <stddef.h>
#include "../Core/dma.h"

// The members are declared in libGTASA's DWARF order (Pool.h:46-97), and only the bodies the DWARF has in the class
// are in it: GetStorageSize, GetSize, GetIsFree, GetReference, SetCanDealWithNoMemory, SetIsFree and SetReference. The
// others are defined after the class in the DWARF's order (107-424). cl 13 writes a unit's class-template copies at
// its end in batches: the members whose body is in the class first, then those whose body is after it, each class by
// class and in declaration order, and the members first used by those bodies make the next batch. That's the
// original's order: Pools.obj has every pool's GetIsFree, SetIsFree and SetReference, then every Flush (54fa10-54ff10),
// and entryexits.obj GetSize, GetIsFree, SetCanDealWithNoMemory, GetJustIndex, GetSlot, then GetReference, SetIsFree,
// SetReference, Flush (43edc0-43eeb0) (PC #3750)
// Metrowerks writes a unit's template copies at its end in rounds. The first goes through the class templates last
// declared first (a forward declaration counts), each one's instances last named first, each instance's members in
// declaration order, and writes every member used so far whose inlines are compiled; a copy that calls an inline not
// yet compiled (GetIsFree, SetIsFree, SetReference: CPool's constructor, New, IsValidPtr) waits, and the next round
// writes the waiting ones in the opposite order, then the members the first round's copies used. An inline member's
// copy comes right after its first caller that doesn't inline it, ahead of the end
// A slot's flag byte: the top bit says it's free, the low seven count its reuses, and a handle (GetIndex) is the slot's
// index above that byte. Real names unknown: Android's Pool.h has the literals
#define POOL_FLAG_IS_FREE 0x80  // real name unknown
#define POOL_FLAG_IS_FREE_SHIFT 7  // real name unknown: the free bit's number
#define POOL_FLAG_REFERENCE_MASK 0x7f  // real name unknown
#define POOL_INDEX_SHIFT 8  // real name unknown: a handle's slot index is above its flag byte
#define POOL_INDEX_FLAGS_MASK 0xff  // real name unknown: a handle's flag byte

template <typename T, typename S>
class CPool
{
public:
    typedef T ReturnType;
    // Metrowerks instantiates the class's member typedefs with it, and the getters' return *pool makes it instantiate
    // every pool where a unit has only its class declared (MSVC doesn't): a member struct of the same size is only
    // instantiated where a slot is used
    struct StorageType
    {
        uint8 m_aData[sizeof(S)];
    };
protected:
    StorageType *m_aStorage;
    uint8 *m_aFlags;
    int32 m_nSize;
    int32 m_nFreeIndex;
    bool m_bOwnsArrays;
    bool m_bDealWithNoMemory;
public:
    CPool(const char *pName);
    CPool(int32 nSize, const char *pName);
    CPool(int32, ReturnType *, uint8 *, const char *);
    ~CPool();
    void SavePool();
    void LoadPool();
    static int32 GetStorageSize() { return sizeof(S); }
    int32 GetSize() { return m_nSize; }
    int32 GetFreeIndex();
    int32 GetNoOfUsedSpaces();
    // the DWARF records GetNoOfUsedSpaces inlined in it (CEscalator::Update). Out of line on the PS2:
    // CPopulation::RemovePedsIfThePoolGetsFull calls Population's copy (1b07b0)
    int32 GetNoOfFreeSpaces();
    void Init(int32 nSize, ReturnType *pPool, uint8 *pFlags);
    void Flush();
    void Empty();
    T *New();
    T *New(int32 index);
    void Delete(T *pT);
    T *GetAt(int32 index);
    void SetNotFreeAt(int32 index);
    int32 GetIndex(T *pT);
    int32 GetJustIndex(T *pT);
    int32 GetJustIndex_NoFreeAssert(T *pT);
    void SetFlagsValue(Int32, UInt8);
    void StoreInMem(UInt8 **, UInt8 **);
    void CopyBackFromMem(UInt8 **, UInt8 **);
    void RemoveTempMem(UInt8 **, UInt8 **);
    T *GetSlot(int32 index);
    // the original has mov al, [flags + index]; shr al, 7 in every pool; the PS2 tests the mask (CPool<CPed>::GetNoOfUsedSpaces,
    // 1b07fc: andi 0x80), and returns a bool: the task and event pools' out-of-line copies (267040, 2671e0) end in sltu
    bool GetIsFree(int32 index) { return m_aFlags[index] & POOL_FLAG_IS_FREE; }
    int32 GetReference(int32 index) { return m_aFlags[index] & POOL_FLAG_REFERENCE_MASK; }
    UInt8 GetFlags(int32);
    bool IsValidPtr(T *pPtr);
    void SetCanDealWithNoMemory(bool b) { m_bDealWithNoMemory = b; }
protected:
    void SetIsFree(int32 index, bool bIsFree)
    {
        if (bIsFree)
            m_aFlags[index] |= POOL_FLAG_IS_FREE;
        else
            m_aFlags[index] &= ~POOL_FLAG_IS_FREE;
    }
    void SetReference(int32 index, int32 nReference)
    {
        // the reference's bits cleared (and with -128 on the PS2, 3ed64c), not the free bit kept
        m_aFlags[index] = (m_aFlags[index] & ~POOL_FLAG_REFERENCE_MASK) | (nReference & POOL_FLAG_REFERENCE_MASK);
    }
};

// Out of line in the clothes overlay: the initializer at 0x894800 calls its copy at 0x88F830.
template <typename T, typename S>
CPool<T, S>::CPool(const char *pName)
{
    m_aStorage = NULL;
    m_aFlags = NULL;
    m_nSize = 0;
    m_nFreeIndex = 0;
}

// out of line on the PS2: CColStore::Initialise calls its copy (3a06a0)
template <typename T, typename S>
CPool<T, S>::CPool(int32 nSize, const char *pName)
{
    m_aStorage = new StorageType[nSize];
    m_aFlags = new uint8[nSize];
    m_bOwnsArrays = true;
    m_nSize = nSize;
    m_nFreeIndex = -1;
    for (int32 i = 0; i < nSize; i++)
    {
        SetIsFree(i, true);
        SetReference(i, 0);
    }
}

// not inline on the PS2: TxdStore.cpp's copy (0x301810) is with its other template instances at the file's end, where
// CTxdStore::Shutdown jumps to it
template <typename T, typename S>
CPool<T, S>::~CPool()
{
    Flush();
}

template <typename T, typename S>
int32 CPool<T, S>::GetNoOfUsedSpaces()
{
    int32 nNoOfUsedSpaces = 0;
    for (int32 i = 0; i < m_nSize; i++)
    {
        if (!GetIsFree(i))
            nNoOfUsedSpaces++;
    }
    return nNoOfUsedSpaces;
}

template <typename T, typename S>
int32 CPool<T, S>::GetNoOfFreeSpaces()
{
    return m_nSize - GetNoOfUsedSpaces();
}

template <typename T, typename S>
void CPool<T, S>::Init(int32 nSize, ReturnType *pPool, uint8 *pFlags)
{
    m_aStorage = (StorageType *)pPool;
    m_aFlags = pFlags;
    m_bOwnsArrays = false;
    m_nSize = nSize;
    m_nFreeIndex = -1;
    for (int32 i = 0; i < nSize; i++)
    {
        SetIsFree(i, true);
        SetReference(i, 0);
    }
}

template <typename T, typename S>
void CPool<T, S>::Flush()
{
    if (m_nSize > 0)
    {
        if (m_bOwnsArrays)
        {
            delete[] m_aStorage;
            delete[] m_aFlags;
        }
        m_aStorage = NULL;
        m_aFlags = NULL;
        m_nSize = 0;
        m_nFreeIndex = 0;
    }
}

template <typename T, typename S>
void CPool<T, S>::Empty()
{
    for (Int32 C = 0; C < m_nSize; C++)
    {
        SetIsFree(C, true);
        SetReference(C, 0);
    }
}

// GetNoOfUsedSpaces, Init, Flush, Empty, New, Delete and IsValidPtr aren't inline on the PS2: CVehicle's operator new (167b80) jumps to its unit's copy of
// New (17f010), and its operator delete and IsVehiclePointerValid_NotInWorld to Delete and IsValidPtr; files compiled
// with auto-inlining (Object.cpp's Create) still inline them
template <typename T, typename S>
T *CPool<T, S>::New()
{
    bool wrap = false;
    do
    {
        m_nFreeIndex++;  // stored and read back before the compare on the PS2 (CPool<CEvent>::New, 3ed5e8)
        if (m_nFreeIndex == m_nSize)
        {
            m_nFreeIndex = 0;
            if (wrap)
                return NULL;
            wrap = true;
        }
    } while (!GetIsFree(m_nFreeIndex));
    SetIsFree(m_nFreeIndex, false);
    SetReference(m_nFreeIndex, GetReference(m_nFreeIndex) + 1);
    return (T *)&m_aStorage[m_nFreeIndex];
}

template <typename T, typename S>
T *CPool<T, S>::New(int32 index)
{
    StorageType *pT = &m_aStorage[index >> POOL_INDEX_SHIFT];
    SetNotFreeAt(index);
    return (T *)pT;
}

template <typename T, typename S>
void CPool<T, S>::Delete(T *pT)
{
    int32 index = (int32)((StorageType *)pT - m_aStorage);
    SetIsFree(index, true);
    if (index < m_nFreeIndex)
        m_nFreeIndex = index;
}

// The original's GetSlot is an if/return (libGTASA's rows Pool.h:349 col 5 and 352, no inlined call in it), which
// CPedAttractorManager::RestoreStuffFromMem needs; the ternary's NULL was jump-threaded
template <typename T, typename S>
inline T *CPool<T, S>::GetSlot(int32 index)
{
    if (m_aFlags[index] & POOL_FLAG_IS_FREE)
        return NULL;
    return (T *)&m_aStorage[index];
}

// not inline on the PS2: CCarGenerator::Process and the script units call their unit's copy
// No test of the index for being negative, which Android's has: CPools::GetVehicle and CCarGenerator::Process go
// straight to the flags
// GetAt, GetIndex and GetJustIndex aren't inline on the PS2 either: the script files, ProjectileInfo.cpp
// (RemoveProjectile's GetIndex, 0x132CC0) and stuntjump.cpp call their own copies, as with New and Delete below
template <typename T, typename S>
T *CPool<T, S>::GetAt(int32 index)
{
    if (m_aFlags[index >> POOL_INDEX_SHIFT] == (index & POOL_INDEX_FLAGS_MASK))
        return (T *)&m_aStorage[index >> POOL_INDEX_SHIFT];
    return NULL;
}

// not inline on the PS2 (nor GetJustIndex_NoFreeAssert): New(int32) calls its unit's copy (Object.cpp's, Ped.cpp's)
// the DWARF's SetNotFreeAt has no slot local, and a FreeIndexSet that nothing reads (always false)
template <typename T, typename S>
void CPool<T, S>::SetNotFreeAt(int32 index)
{
    SetIsFree(index >> POOL_INDEX_SHIFT, false);
    SetReference(index >> POOL_INDEX_SHIFT, index & POOL_FLAG_REFERENCE_MASK);

    bool FreeIndexSet = false;
    for (m_nFreeIndex = 0; !GetIsFree(m_nFreeIndex); m_nFreeIndex++)
        ;
}

// not inline on the PS2: CCarCtrl::SetCoordsOfScriptCar, CRemote and the script units call their unit's copy
// `+` where Android has `|`: every inlined copy of the vehicle pool's adds (`add eax, edx`), and CPools::GetVehicleRef
// matches with it. The out-of-line copy (424160) and CRemote's have the flags' address as [index + flags], which
// nothing here gives yet
template <typename T, typename S>
int32 CPool<T, S>::GetIndex(T *pT)
{
    int32 index = (int32)((StorageType *)pT - m_aStorage);
    return (index << POOL_INDEX_SHIFT) + m_aFlags[index];
}

// not inline on the PS2: CColStore::AddColSlot calls its unit's copy (3a05b0), as the IplStore, TxdStore, entryexits
// and stuntjump units do theirs; a template member that isn't inline is only instantiated at the end of the unit, past
// auto-inlining's reach
template <typename T, typename S>
int32 CPool<T, S>::GetJustIndex(T *pT)
{
    int32 index = (int32)((StorageType *)pT - m_aStorage);
    return index;
}

template <typename T, typename S>
int32 CPool<T, S>::GetJustIndex_NoFreeAssert(T *pT)
{
    int32 index = (int32)((StorageType *)pT - m_aStorage);
    return index;
}

// an if, where Android returns !GetIsFree(index): CPool<CBuilding>'s copy (404050) is shr al, 7; not al; and al, 1,
// which only this gives (the ! folds into (~flags) >> 7), and IsBuildingPointerValid's test is then a js on the flags
template <typename T, typename S>
bool CPool<T, S>::IsValidPtr(T *pPtr)
{
    int32 index = (int32)((StorageType *)pPtr - m_aStorage);
    if (index < 0 || index >= m_nSize)
        return false;
    // the flag's mask on the PS2: CPool<CBuilding>'s (0x201930) and CPool<CObject>'s (0x1B60D0) are andi 0x80. Through
    // GetIsFree, as Android has it: a copy that calls an inline not yet compiled waits a round at the unit's end, which
    // puts savegame_overlay.cpp's CPool<CEntryExit> copy after the round's GetJustIndex_NoFreeAssert copies (MC 898c70)
    if (GetIsFree(index))
        return false;
    return true;
}
