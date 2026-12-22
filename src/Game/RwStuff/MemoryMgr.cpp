#include "MemoryMgr.h"
// The PS2 inlines Malloc into Realloc, Calloc, MallocAlign, InitMemoryTracking and operator new (100850-101a00), Free
// into FreeAlign and operator delete, and the Register functions into the operators
#pragma auto_inline on
#pragma inline_max_auto_size(500)
#include "../Animation/MemoryHeap.h"
#include "../Maths/Maths.h"
#include <stdlib.h>
#include <string.h>
// the original's file works out Camera.h's constants at startup (855650, PC #383)
#include "../Core/Camera.h"
#include "../Renderer/Streaming.h"
#include "../Core/Game.h"
#include "../Animation/CutsceneMgr.h"

// defined in osw.cpp (no header of theirs is known)
#include "../win/osw.h"

// the largest block the small heap takes (Android's name, which its text marks as its own and not confirmed)
#define SMALL_HEAP_MAX_ALLOC 2048

// The number left bare in this file (PC #4452): the memory ids' stack's 16 levels, as Android and MemoryMgr.h have it

static CMemoryHeap gMainHeap;
static CMemoryHeap gSmallHeap;
static CMemoryHeap gScratchPadHeap;

// Android's definitions, the plain ones defined last to first of the original's .bss (c87b10-c87b37), as the
// precompiled header lays out the last defined first. Nothing in the original refers to m_bMallocHintDebugging,
// m_minLargeAllocation, m_largeAllocation or m_idCapture: they're the 16 bytes at c87b20, in an order nothing shows
int32 CMemoryMgr::m_memUsed;
int32 CMemoryMgr::m_blocksUsed;
int32 CMemoryMgr::m_idCapture;
uint32 CMemoryMgr::m_largeAllocation;
uint32 CMemoryMgr::m_minLargeAllocation;
bool CMemoryMgr::m_bMallocHintDebugging;
// cl folds m_idStack's initialiser into zero data (no _$E for it, as in the original) but still writes the CStack
// constructor's copy, before push and pop (72f5d0)
CStack<int32, 16> CMemoryMgr::m_idStack;
int32 CMemoryMgr::m_id;
int32 *CMemoryMgr::m_pMemUsedArray;
int32 *CMemoryMgr::m_pBlockArray;
// real name unknown: nothing in the original refers to c87b10-c87b13, ahead of m_pBlockArray, so it's defined last (was
// the end of MemoryHeap.cpp's row); the section is 8-aligned for gMainHeap (c87b40)
int32 memoryMgrUnreferencedWord;

// the PC's fuckoff (CreateSemaphoreA, with windows.h) is gone: PC-only, nothing calls it. Where the PC has two
// nullsubs (nullsub_470, nullsub_471), the PS2 has its semaphore wrappers.

// libkernl's (eekernel.h)
struct SemaParam
{
    int currentCount;
    int maxCount;
    int initCount;
    int numWaitThreads;
    unsigned int attr;
    unsigned int option;
};
extern "C" int CreateSema(struct SemaParam *);
extern "C" int SignalSema(int);
extern "C" int WaitSema(int);
// the linker's: the end of the executable's data and crt0's stack size
extern char _end[];
extern char _stack_size[];

// real names unknown (invented): the PS2's semaphores guarding the heaps and the scratchpad (66b294, 66b298)
int32 gMemoryMgrSema;
int32 gScratchPadSema;

// real names unknown (invented): the PS2's semaphore wrappers, called (never inlined) from all of this file's
// functions (100230, 100240)
#pragma dont_inline on
void ObtainMemoryMgrSema(int32 sema)
{
    WaitSema(sema);
}

void ReleaseMemoryMgrSema(int32 sema)
{
    SignalSema(sema);
}
#pragma dont_inline reset

// the PS2's: the main heap takes all of RAM past the executable and crt0's stack, the small heap 0x23f000 bytes of
// it (100250)
void CMemoryMgr::Init()
{
    uint32 used = (uint32)_end + ((uint32)_stack_size + 0x1000);
    size_t size = 0x2000000 - (used + 0x800);
    gMainHeap.Init(malloc(size), size, false);

    SemaParam memParam;
    memParam.maxCount = 1;
    memParam.initCount = 1;
    gMemoryMgrSema = CreateSema(&memParam);

    SemaParam scratchParam;
    scratchParam.maxCount = 1;
    scratchParam.initCount = 1;
    gScratchPadSema = CreateSema(&scratchParam);

    gSmallHeap.Init(gMainHeap.Malloc(0x23f000), 0x23f000, true);
    InitMemoryTracking(32);
    InitScratchPad();
}

void CMemoryMgr::Shutdown()
{
}

inline bool InHeap(void *pAddr, const CMemoryHeap &heap)
{
    return pAddr >= heap.GetHeapBase() && pAddr < heap.GetHeapEnd();
}

void *CMemoryMgr::InternalMalloc(size_t size)
{
    void *pMem;

    if (size <= SMALL_HEAP_MAX_ALLOC)
    {
        pMem = gSmallHeap.Malloc(size);
        if (pMem)
            return pMem;
    }

    return gMainHeap.Malloc(size);
}

// not inlined: Realloc calls it (100320), though it inlines Malloc
#pragma auto_inline off
void *CMemoryMgr::InternalRealloc(void *pMem, size_t size)
{
    void *pNewMem;

    if (InHeap(pMem, gScratchPadHeap))
    {
        pNewMem = gScratchPadHeap.Realloc(pMem, size);
    }
    else if (InHeap(pMem, gSmallHeap))
    {
        if (size <= SMALL_HEAP_MAX_ALLOC)
        {
            pNewMem = gSmallHeap.Realloc(pMem, size);
        }
        else
        {
            pNewMem = InternalMalloc(size);

            if (pNewMem)
            {
                memcpy(pNewMem, pMem, CMaths::Min(size, CMemoryHeap::GetMemorySize(pMem)));
                Free(pMem);
            }
        }
    }
    else
    {
        if (size > SMALL_HEAP_MAX_ALLOC)
        {
            pNewMem = gMainHeap.Realloc(pMem, size);
        }
        else
        {
            pNewMem = InternalMalloc(size);

            if (pNewMem)
            {
                memcpy(pNewMem, pMem, CMaths::Min(size, CMemoryHeap::GetMemorySize(pMem)));
                Free(pMem);
            }
        }
    }

    return pNewMem;
}

#pragma auto_inline on

// The PS2's: when the heaps are full it frees streamed memory and retries until it gets the block (1005e0)
void *CMemoryMgr::Malloc(size_t size, uint32 hint)
{
    void *pMem;
    int32 attempts;

    ObtainMemoryMgrSema(gMemoryMgrSema);
    pMem = InternalMalloc(size);
    attempts = 0;
    while (pMem == NULL)
    {
        ReleaseMemoryMgrSema(gMemoryMgrSema);
        const int32 memUsed = CStreaming::ms_memoryUsed;
        attempts++;
        CStreaming::MakeSpaceFor(CStreaming::ms_memoryAvailable + 0x3e800 - memUsed);
        if (attempts > 10)
            CGame::TidyUpMemory(true, false);
        else if (attempts > 6)
            CGame::TidyUpMemory(false, true);
        if (memUsed == CStreaming::ms_memoryUsed && attempts > 12 && GetLargestFreeBlock() < size)
        {
            CGame::TidyUpMemory(true, true);
            if (CCutsceneMgr::IsCutsceneProcessing())
                CCutsceneMgr::RemoveEverythingBecauseCutsceneDoesntFitInMemory();
        }
        ObtainMemoryMgrSema(gMemoryMgrSema);
        pMem = InternalMalloc(size);
    }
    RegisterMalloc(pMem);
    CMemoryHeap::SetDebugInfo(pMem, hint);
    ReleaseMemoryMgrSema(gMemoryMgrSema);

    return pMem;
}

// the PS2's (100780)
void CMemoryMgr::Free(void *pMem)
{
    ObtainMemoryMgrSema(gMemoryMgrSema);
    RegisterFree(pMem);
    if (InHeap(pMem, gScratchPadHeap))
        gScratchPadHeap.Free(pMem);
    else if (InHeap(pMem, gSmallHeap))
        gSmallHeap.Free(pMem);
    else
        gMainHeap.Free(pMem);
    ReleaseMemoryMgrSema(gMemoryMgrSema);
}

// the PS2's: its retries keep the semaphore (100850)
void *CMemoryMgr::Realloc(void *pMem, size_t size, uint32 hint)
{
    if (pMem == NULL)
        return Malloc(size, hint);

    void *pNewMem;
    int32 attempts;

    ObtainMemoryMgrSema(gMemoryMgrSema);
    RegisterFree(pMem);
    pNewMem = InternalRealloc(pMem, size);
    attempts = 0;
    while (pNewMem == NULL)
    {
        int32 memUsed = CStreaming::ms_memoryUsed;
        attempts++;
        CStreaming::MakeSpaceFor(CStreaming::ms_memoryAvailable + 0x3e800 - memUsed);
        if (attempts > 10)
            CGame::TidyUpMemory(true, false);
        else if (attempts > 6)
            CGame::TidyUpMemory(false, true);
        if (memUsed == CStreaming::ms_memoryUsed && attempts > 12 && GetLargestFreeBlock() < size)
        {
            CGame::TidyUpMemory(true, true);
            if (CCutsceneMgr::IsCutsceneProcessing())
                CCutsceneMgr::RemoveEverythingBecauseCutsceneDoesntFitInMemory();
        }
        pNewMem = InternalRealloc(pMem, size);
    }
    RegisterMalloc(pNewMem);
    CMemoryHeap::SetDebugInfo(pNewMem, hint);
    ReleaseMemoryMgrSema(gMemoryMgrSema);

    return pNewMem;
}

// the PS2's doesn't clear the block (100b10)
void *CMemoryMgr::Calloc(size_t numObj, size_t sizeObj, uint32 hint)
{
    return Malloc(numObj * sizeObj, hint);
}

void CMemoryMgr::InitScratchPad()
{
    gScratchPadHeap.Init(PC_Scratch, 16384, false);  // the EE scratchpad's 16 KB (100cc0)
}

void *CMemoryMgr::MallocFromScratchPad(size_t size)
{
    void *pMem = gScratchPadHeap.Malloc(size);

    RegisterMalloc(pMem);

    return pMem;
}
void *CMemoryMgr::MallocAlignFromScratchPad(size_t size, size_t align)
{
    void *memAddr = MallocFromScratchPad(size + align);

    void *pAlignedMem = (void *)(((uintptr_t)memAddr + align) & ~(align - 1));
    *((void **)pAlignedMem - 1) = memAddr;

    return pAlignedMem;
}

void CMemoryMgr::LockScratchPad()
{
    ObtainMemoryMgrSema(gScratchPadSema);
}

void CMemoryMgr::ReleaseScratchPad()
{
    ReleaseMemoryMgrSema(gScratchPadSema);
}

void *CMemoryMgr::MallocAlign(size_t size, size_t align, uint32 hint)
{
    void *memAddr = Malloc(size + align, hint);

    void *pAlignedMem = (void *)(((uintptr_t)memAddr + align) & ~(align - 1));
    *((void **)pAlignedMem - 1) = memAddr;

    return pAlignedMem;
}

void CMemoryMgr::FreeAlign(void *pMem)
{
    void *pAddr = *((void **)pMem - 1);

    Free(pAddr);
}

// the PS2's (100fd0, 101060)
void *CMemoryMgr::MoveMemory(void *pMem)
{
    void *pNewMem;

    ObtainMemoryMgrSema(gMemoryMgrSema);
    if (InHeap(pMem, gSmallHeap))
        pNewMem = gSmallHeap.MoveMemory(pMem);
    else
        pNewMem = gMainHeap.MoveMemory(pMem);
    ReleaseMemoryMgrSema(gMemoryMgrSema);

    return pNewMem;
}

void *CMemoryMgr::MoveMemory(void *pMem, void **pMemAlign, int32 align)
{
    void *pNewMem;

    ObtainMemoryMgrSema(gMemoryMgrSema);
    if (InHeap(pMem, gSmallHeap))
        pNewMem = gSmallHeap.MoveMemory(pMem, pMemAlign, align);
    else
        pNewMem = gMainHeap.MoveMemory(pMem, pMemAlign, align);
    ReleaseMemoryMgrSema(gMemoryMgrSema);

    return pNewMem;
}

void CMemoryMgr::SetRestrictMemoryMove(bool bRestrict)
{
    gMainHeap.SetRestrictMemoryMove(bRestrict);
    gSmallHeap.SetRestrictMemoryMove(bRestrict);
}

uint32 CMemoryMgr::GetLargestFreeBlock()
{
    return gMainHeap.GetLargestFreeBlock();
}

uint32 CMemoryMgr::GetSizeOfHoles()
{
    return gMainHeap.GetSizeOfHoles() + gSmallHeap.GetSizeOfHoles();
}

void CMemoryMgr::PrintFrequencies()
{
}

void CMemoryMgr::InitMemoryTracking(int32 numIds)
{
    m_memUsed = 0;

    PushMemId(1);
    PushMemId(-1);

    m_pMemUsedArray = (int32 *)Malloc(numIds * sizeof(int32), 0);
    m_pBlockArray = (int32 *)Malloc(numIds * sizeof(int32), 0);

    PopMemId();

    for (int32 i = 0; i < numIds; i++)
    {
        m_pMemUsedArray[i] = 0;
        m_pBlockArray[i] = 0;
    }
}

void CMemoryMgr::RegisterMalloc(void *pMem)
{
    int32 size = CMemoryHeap::GetBlockSize(pMem);
    int32 id = CMemoryHeap::GetBlockId(pMem);

    m_memUsed += size;
    m_blocksUsed++;

    if (id != -1)
    {
        m_pMemUsedArray[id] += size;
        m_pBlockArray[id]++;
    }
}

// the PS2's doesn't test for NULL (1015f0)
void CMemoryMgr::RegisterFree(void *pMem)
{
    int32 size = CMemoryHeap::GetBlockSize(pMem);
    int32 id = CMemoryHeap::GetBlockId(pMem);

    m_memUsed -= size;
    m_blocksUsed--;

    if (id != -1)
    {
        m_pMemUsedArray[id] -= size;
        m_pBlockArray[id]--;
    }
}
int32 CMemoryMgr::GetMemoryUsed(int32 id)
{
    return m_pMemUsedArray[id];
}

int32 CMemoryMgr::GetBlocksUsed(int32 id)
{
    return m_pBlockArray[id];
}

void CMemoryMgr::PushMemId(int32 id)
{
    m_idStack.push(m_id);
    m_id = id;
    gMainHeap.SetMemId(id);
    gSmallHeap.SetMemId(id);
}

void CMemoryMgr::PopMemId()
{
    m_id = m_idStack.pop();
    gMainHeap.SetMemId(m_id);
    gSmallHeap.SetMemId(m_id);
}

// the PS2's (101700-101cf0)
void *operator new(size_t size)
{
    return CMemoryMgr::Malloc(size, 0);
}

void operator delete(void *pMem)
{
    CMemoryMgr::Free(pMem);
}

void *operator new[](size_t size)
{
    return CMemoryMgr::Malloc(size, 0);
}

void operator delete[](void *pMem)
{
    CMemoryMgr::Free(pMem);
}

void *mallocAlignPC(int32 size, int32 align)
{
    void *memAddr = CMemoryMgr::Malloc(size + align, 0);

    void *pAlignedMem = (void *)(((uintptr_t)memAddr + align) & ~(align - 1));
    *((void **)pAlignedMem - 1) = memAddr;

    return pAlignedMem;
}

void freeAlignPC(void *pMem)
{
    CMemoryMgr::Free(*((void **)pMem - 1));
}
