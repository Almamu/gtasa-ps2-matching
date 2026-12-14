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
    palQuantChannelBits = 8,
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

extern void func_0034A408(_rwPalQuantLeafNode *leaf, const RwRGBA *origin); /* Adjust the leaf to its color origin. */
extern void func_0034A518(_rwPalQuantLeafNode *result, const _rwPalQuantLeafNode *first, const _rwPalQuantLeafNode *second); /* StatsAdd */
extern void func_0034A788(RwRGBA *color, _rwPalQuantLeafNode *leaf); /* RepresentativeColor */

/* The tree nodes' free list's block size, in nodes */
#define RWPALQUANT_FREELISTBLOCKSIZE 1024 /* real name unknown */

enum
{
    rwMEMHINTDUR_EVENT = 0x30000,
    rwID_DRIVERMODULE = 0x411
};

/* splice[v] spreads v's QuantDepth bits one per nibble, most significant bit in the lowest nibble */
extern OctantMap splice[1 << palQuantChannelBits];

static inline void InitBranch(_rwPalQuantBranchNode *node)
{
    RwInt32 i;

    for (i = 0; i < palQuantBranchCount; i++)
    {
        node->dir[i] = NULL;
    }
}

static inline _rwPalQuantOctNode *CreateCube(RwPalQuant *pq)
{
    return (_rwPalQuantOctNode *)RWSRCGLOBAL(memoryAlloc)(pq->cubefreelist, rwMEMHINTDUR_EVENT | rwID_DRIVERMODULE);
}

RwBool RwPalQuantInit(RwPalQuant *pq)
{
    RwUInt32 i, j, maxval;

    maxval = 1 << QuantDepth;
    for (i = 0; i < maxval; i++)
    {
        OctantMap mask = 0;

        for (j = 0; j < QuantDepth; j++)
        {
            mask |= (i & (1 << j)) ? (1 << ((QuantDepth - 1 - j) * palQuantBranchBits)) : 0;
        }

        splice[i] = mask;
    }

    pq->cubefreelist = RwFreeListCreate(sizeof(_rwPalQuantOctNode), RWPALQUANT_FREELISTBLOCKSIZE, sizeof(RwUInt32),
                                        rwMEMHINTDUR_EVENT | rwID_DRIVERMODULE);
    pq->root = CreateCube(pq);
    InitBranch(&pq->root->Branch);

    return TRUE;
}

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

static inline void InitLeaf(_rwPalQuantLeafNode *Leaf)
{
    Leaf->palIndex = 0;
    Leaf->weight = 0.0f;
    Leaf->ac.red = 0.0f;
    Leaf->ac.green = 0.0f;
    Leaf->ac.blue = 0.0f;
    Leaf->ac.alpha = 0.0f;
    Leaf->var = 0.0f;
}

_rwPalQuantLeafNode *CalcNodeWeights(_rwPalQuantOctNode *root, RwRGBA *origin, RwInt32 depth)
{
    _rwPalQuantLeafNode *result = NULL;

    if (root)
    {
        result = &root->Leaf;

        if (depth > 0)
        {
            RwInt32 i;

            InitLeaf(result);

            for (i = 0; i < palQuantBranchCount; i++)
            {
                RwRGBA suborigin;
                /* Convert the tree level to the bit position in a full channel (0x0034CC08–0x0034CC14). */
                RwUInt32 depthBias = QuantDepth - (palQuantChannelBits - 1);
                RwInt32 shift = depth - depthBias;
                _rwPalQuantLeafNode *leaf;

                suborigin.red = origin->red + (((i >> 3) & 1) << shift);
                suborigin.green = origin->green + (((i >> 2) & 1) << shift);
                suborigin.blue = origin->blue + (((i >> 1) & 1) << shift);
                suborigin.alpha = origin->alpha + ((i & 1) << shift);

                leaf = CalcNodeWeights(root->Branch.dir[i], &suborigin, depth - 1);
                if (leaf)
                {
                    func_0034A518(&root->Leaf, &root->Leaf, leaf);
                }
            }
        }
        else
        {
            func_0034A408(result, origin);
        }
    }

    return result;
}

RwInt32 CountLeafs(_rwPalQuantOctNode *root, RwInt32 depth)
{
    RwInt32 n = 0;

    if (root)
    {
        if (depth > 0)
        {
            RwInt32 i;

            for (i = 0; i < palQuantBranchCount; i++)
            {
                n += CountLeafs(root->Branch.dir[i], depth - 1);
            }
        }
        else
        {
            n = 1;
        }
    }

    return n;
}

RwInt32 ExtractNodes(_rwPalQuantOctNode *root, RwRGBA *palette, RwInt32 nodeIndex, RwInt32 depth)
{
    if (root)
    {
        if (depth > 0)
        {
            RwInt32 i;

            for (i = 0; i < palQuantBranchCount; i++)
            {
                nodeIndex = ExtractNodes(root->Branch.dir[i], palette, nodeIndex, depth - 1);
            }
        }
        else
        {
            func_0034A788(&palette[nodeIndex], &root->Leaf);
            root->Leaf.palIndex = (RwUInt8)nodeIndex;
            nodeIndex++;
        }
    }

    return nodeIndex;
}
