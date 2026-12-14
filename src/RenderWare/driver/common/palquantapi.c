#include <rwcore.h>

extern RwUInt32 QuantDepth;

void RwPalQuantSetMaxDepth(RwUInt32 depth)
{
    QuantDepth = (RwUInt8)depth;
}

RwUInt32 RwPalQuantGetMaxDepth(void)
{
    return QuantDepth;
}

typedef unsigned long OctantMap;

enum { palQuantBranchBits = 4, palQuantBranchCount = 1 << palQuantBranchBits };

typedef union _rwPalQuantOctNode _rwPalQuantOctNode;

typedef struct _rwPalQuantLeafNode
{
    RwRGBAReal ac;
    RwReal weight;
    RwReal var;
    RwUInt8 palIndex;
} _rwPalQuantLeafNode;

typedef struct _rwPalQuantBranchNode
{
    _rwPalQuantLeafNode statistics;
    _rwPalQuantOctNode *dir[palQuantBranchCount];
} _rwPalQuantBranchNode;

union _rwPalQuantOctNode
{
    _rwPalQuantLeafNode Leaf;
    _rwPalQuantBranchNode Branch;
};

// Traverses one nibble per branch until it reaches the palette index (0x0034CFC4–0x0034CFE4).
RwUInt8 GetIndex(_rwPalQuantOctNode *root, OctantMap octants, RwInt32 depth)
{
    RwUInt8 result;

    if (depth == 0)
        result = root->Leaf.palIndex;
    else
        result = GetIndex(root->Branch.dir[octants & (palQuantBranchCount - 1)], octants >> palQuantBranchBits, depth - 1);

    return result;
}
