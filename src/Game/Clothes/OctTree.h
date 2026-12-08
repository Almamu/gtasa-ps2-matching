#pragma once

#include <stddef.h>
#include "../Core/dma.h"

// Names ours, not the original's (unconfirmed); macros, as the original's compile unit has no enum for them (an
// OCTTREE_ prefix, since QuadTree.h's CQuadTreeNode has the DWARF's own NUM_CHILDREN):
// one child per combination of the three RGB bits
#define OCTTREE_NUM_CHILDREN 8
// each UInt8 RGB channel supplies one bit per level
#define OCTTREE_COLOUR_BITS 8

class COctTree
{
protected:
    static Int32 ms_level;
    static bool ms_bFailed;

public:
    COctTree();
    ~COctTree();
    static void *operator new(size_t nSize);
    static void operator delete(void *pMem);
    Int32 ColourCount();
    Int32 NoOfChildren();
    virtual bool InsertTree(UInt8 r, UInt8 g, UInt8 b);

private:
    // after the first virtual function: Metrowerks puts the vtable pointer where the first one is declared, and the
    // PS2's is at 0 (the clothes overlay's 88e810, COctTree's constructor inlined: sw zero, 4(a0) for cc)
    Int32 cc;
    bool leaf;
    int16 nextIndex[OCTTREE_NUM_CHILDREN];
    UInt32 red;
    UInt32 green;
    UInt32 blue;

public:
    void empty();
    void RemoveChildren();
    void ReduceTree();
    void Chop()
    {
        leaf = true;
        RemoveChildren();
    }
    virtual void FillPalette(UInt8 *pPalette);
    int32 FindNearestColour(UInt8 r, UInt8 g, UInt8 b);
    static void InitPool(void *pMem, int32 size);
    static void ShutdownPool();
};

class COctTreeBase : public COctTree
{
    Int32 noOfColsLeft;
    int32 includeAlpha;

public:
    COctTreeBase();
    void Init(int32 numColours);
    void IncludeAlpha() { includeAlpha = true; }
    virtual bool InsertTree(UInt8 r, UInt8 g, UInt8 b);
    bool Insert(UInt8 r, UInt8 g, UInt8 b);
    virtual void FillPalette(UInt8 *pPalette);
    void ReduceBranches(Int32 num);
};
