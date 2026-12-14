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

enum
{
    palQuantChannelCount = 4,
    palQuantBranchBits = 4,
    palQuantBranchCount = 1 << palQuantBranchBits,
    palQuantMaxPalette = 256
};

typedef union _rwPalQuantOctNode _rwPalQuantOctNode;

typedef struct _rwPalQuantLeafNode
{
    /* RepresentativeColor divides by the first word (0x0034A788–0x0034A79C). */
    RwReal weight;
    RwRGBAReal ac;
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

typedef struct _rwPalQuantRGBABox
{
    RwInt32 col0[palQuantChannelCount];
    RwInt32 col1[palQuantChannelCount];
} _rwPalQuantRGBABox;

typedef struct RwPalQuant
{
    _rwPalQuantRGBABox Mcube[palQuantMaxPalette];
    _rwPalQuantLeafNode Mvol[palQuantMaxPalette];
    RwReal Mvv[palQuantMaxPalette];
    _rwPalQuantOctNode *root;
    RwFreeList *cubefreelist;
} RwPalQuant;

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

static inline void DeleteOctTree(RwPalQuant *pq, _rwPalQuantOctNode *node, RwInt32 depth)
{
    if (node)
    {
        if (depth > 0)
        {
            RwInt32 i;
            for (i = 0; i < palQuantBranchCount; i++)
            {
                DeleteOctTree(pq, node->Branch.dir[i], depth - 1);
            }
        }

        RWSRCGLOBAL(memoryFree)(pq->cubefreelist, node);
    }
}

void RwPalQuantTerm(RwPalQuant *pq)
{
    DeleteOctTree(pq, pq->root, QuantDepth);
    pq->root = NULL;
    RwFreeListDestroy(pq->cubefreelist);
}
