#pragma once

#include "dma.h"

// CReferences::Init terminates the PS2 list at entry 2249 (0x002EB9C8).
#define NUM_REFERENCES 2250  // real name unknown

class CReference
{
public:
    CReference *pNext;
    void **ppReferenceAddress;
};

class CReferences
{
public:
    static CReference *pEmptyList;
    static CReference aRefs[NUM_REFERENCES];
    static Int32 ListSize(CReference *pListHead);
    static void Init();
    static void RemoveReferencesToPlayer();
    static void PruneAllReferencesInWorld();
};
