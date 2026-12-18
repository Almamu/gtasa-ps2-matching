#include <rwcore.h>
#include <string.h>

/* The octree palette quantiser (driver/common/palquant.c). One file from LeafAddPixel (0x0034A2D0) to DeleteOctTree
   (0x0034CFF8): at -O3 ee-gcc emits the helpers too big to inline where they're defined, holds the small API functions
   to the end of the file in rwcore.h's order (RwPalQuantSetMaxDepth at 0x0034C930) and outputs the recursive statics
   it couldn't inline after them (CalcNodeWeights at 0x0034CB90) */

/* The tree's depth (6 until RwPalQuantSetMaxDepth sets another) */
static RwUInt32 QuantDepth = 6;

/* One nibble a level, so 64 bits for RWPALQUANT_MAXDEPTH levels (splice's 8-byte entries, 0x0034A9C4) */
typedef unsigned long OctantMap;

enum
{
    palQuantChannelBits = 8,
    palQuantBranchBits = 4,
    palQuantBranchCount = 1 << palQuantBranchBits
};

/* How LeafAddPixel weighs red and blue against green and alpha, and RepresentativeColor's inverses that undo it */
#define RWPALQUANT_REDWEIGHT 0.50936967f /* real name unknown */
#define RWPALQUANT_BLUEWEIGHT 0.19420783f /* real name unknown */
#define RWPALQUANT_INVREDWEIGHT 1.9632107f /* real name unknown */
#define RWPALQUANT_INVBLUEWEIGHT 5.1491227f /* real name unknown */

/* The tree nodes' free list's block size, in nodes */
#define RWPALQUANT_FREELISTBLOCKSIZE 1024 /* real name unknown */

enum
{
    rwMEMHINTDUR_EVENT = 0x30000,
    rwID_DRIVERMODULE = 0x411
};

/* RenderWare's colour macros (bacolor.h) */
#define RwRGBARealAddMacro(o, a, b)                                                                                    \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        (o)->red = (((a)->red) + ((b)->red));                                                                          \
        (o)->green = (((a)->green) + ((b)->green));                                                                    \
        (o)->blue = (((a)->blue) + ((b)->blue));                                                                       \
        (o)->alpha = (((a)->alpha) + ((b)->alpha));                                                                    \
    }                                                                                                                  \
    MACRO_STOP

#define RwRGBARealSubMacro(o, a, b)                                                                                    \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        (o)->red = (((a)->red) - ((b)->red));                                                                          \
        (o)->green = (((a)->green) - ((b)->green));                                                                    \
        (o)->blue = (((a)->blue) - ((b)->blue));                                                                       \
        (o)->alpha = (((a)->alpha) - ((b)->alpha));                                                                    \
    }                                                                                                                  \
    MACRO_STOP

#define RwRGBARealScaleMacro(o, a, scale)                                                                              \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        (o)->red = (((a)->red) * (scale));                                                                             \
        (o)->green = (((a)->green) * (scale));                                                                         \
        (o)->blue = (((a)->blue) * (scale));                                                                           \
        (o)->alpha = (((a)->alpha) * (scale));                                                                         \
    }                                                                                                                  \
    MACRO_STOP

#define RwRGBARealFromRwRGBAMacro(o, i)                                                                                \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        (o)->red = (((RwReal)(((i)->red))) * ((RwReal)((1.0 / 255.0))));                                               \
        (o)->green = (((RwReal)(((i)->green))) * ((RwReal)((1.0 / 255.0))));                                           \
        (o)->blue = (((RwReal)(((i)->blue))) * ((RwReal)((1.0 / 255.0))));                                             \
        (o)->alpha = (((RwReal)(((i)->alpha))) * ((RwReal)((1.0 / 255.0))));                                           \
    }                                                                                                                  \
    MACRO_STOP

#define RwRGBARealAdd(o, a, b) RwRGBARealAddMacro(o, a, b)
#define RwRGBARealSub(o, a, b) RwRGBARealSubMacro(o, a, b)
#define RwRGBARealScale(o, a, scale) RwRGBARealScaleMacro(o, a, scale)
#define RwRGBARealFromRwRGBA(o, i) RwRGBARealFromRwRGBAMacro(o, i)

/* rwplcore.h's conversion; RepresentativeColor keeps its four results in an array, on the stack (0x0034A804) */
#define RwInt32FromRealMacro(x) ((RwInt32)(x))

/* splice[v] spreads v's QuantDepth bits one per nibble, most significant bit in the lowest nibble */
OctantMap splice[1 << palQuantChannelBits];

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

void LeafAddPixel(_rwPalQuantLeafNode *Leaf, RwRGBA *color, RwReal weight)
{
    RwUInt8 mask;
    RwRGBAReal c;
    RwRGBA low;

    mask = (1 << (palQuantChannelBits - QuantDepth)) - 1;
    low.red = color->red & mask;
    low.green = color->green & mask;
    low.blue = color->blue & mask;
    low.alpha = color->alpha & mask;

    RwRGBARealFromRwRGBA(&c, &low);

    c.red *= RWPALQUANT_REDWEIGHT;
    c.blue *= RWPALQUANT_BLUEWEIGHT;

    Leaf->weight += weight;
    Leaf->var += weight * (c.red * c.red + c.green * c.green + c.blue * c.blue + c.alpha * c.alpha);
    RwRGBARealScale(&c, &c, weight);
    RwRGBARealAdd(&Leaf->ac, &Leaf->ac, &c);
}

/* A leaf's stats from its pixels' low bits to the whole colour: the variance about the mean, and the leaf's origin
   added to the colour sum (CalcNodeWeights' leaves) */
void func_0034A408(_rwPalQuantLeafNode *Leaf, RwRGBA *origin)
{
    RwRGBAReal c;

    Leaf->var -= (Leaf->ac.red * Leaf->ac.red + Leaf->ac.green * Leaf->ac.green + Leaf->ac.blue * Leaf->ac.blue +
                  Leaf->ac.alpha * Leaf->ac.alpha) /
                 Leaf->weight;
    if (Leaf->var < 0.0f)
    {
        Leaf->var = 0.0f;
    }

    RwRGBARealFromRwRGBA(&c, origin);

    c.red *= RWPALQUANT_REDWEIGHT;
    c.blue *= RWPALQUANT_BLUEWEIGHT;

    RwRGBARealScale(&c, &c, Leaf->weight);
    RwRGBARealAdd(&Leaf->ac, &Leaf->ac, &c);
}

/* dst = a + b: the weights and colours add, and the variance gains the spread of the two means */
void StatsAdd(_rwPalQuantLeafNode *dst, _rwPalQuantLeafNode *a, _rwPalQuantLeafNode *b)
{
    RwReal var;

    var = a->var + b->var;
    dst->var = var;

    if (a->weight > 0.0f && b->weight > 0.0f)
    {
        RwReal ia = 1.0f / a->weight;
        RwReal ib = 1.0f / b->weight;
        RwRGBAReal ma, mb;

        RwRGBARealScale(&ma, &a->ac, ia);
        RwRGBARealScale(&mb, &b->ac, ib);
        RwRGBARealSub(&ma, &ma, &mb);

        dst->var = var + (ma.red * ma.red + ma.green * ma.green + ma.blue * ma.blue + ma.alpha * ma.alpha) / (ia + ib);
    }

    RwRGBARealAdd(&dst->ac, &a->ac, &b->ac);
    dst->weight = a->weight + b->weight;
}

/* dst = a - b, StatsAdd the other way round (0x0034A660, name invented) */
void StatsSub(_rwPalQuantLeafNode *dst, _rwPalQuantLeafNode *a, _rwPalQuantLeafNode *b)
{
    RwReal var;

    dst->weight = a->weight - b->weight;
    RwRGBARealSub(&dst->ac, &a->ac, &b->ac);
    var = a->var - b->var;
    dst->var = var;

    if (dst->weight > 0.0f && b->weight > 0.0f)
    {
        RwReal ib = 1.0f / b->weight;
        RwReal id = 1.0f / dst->weight;
        RwRGBAReal mb, md;

        RwRGBARealScale(&mb, &b->ac, ib);
        RwRGBARealScale(&md, &dst->ac, id);
        RwRGBARealSub(&mb, &mb, &md);

        dst->var = var - (mb.red * mb.red + mb.green * mb.green + mb.blue * mb.blue + mb.alpha * mb.alpha) / (ib + id);
    }
}

void RepresentativeColor(RwRGBA *color, _rwPalQuantLeafNode *Leaf)
{
    RwRGBAReal ac;
    RwInt32 rgba[4];

    RwRGBARealScale(&ac, &Leaf->ac, 1.0f / Leaf->weight);

    /* undo the weighting of red and blue that LeafAddPixel applied */
    ac.red *= RWPALQUANT_INVREDWEIGHT;
    ac.blue *= RWPALQUANT_INVBLUEWEIGHT;

    rgba[0] = RwInt32FromRealMacro(ac.red * 255.99f);
    rgba[1] = RwInt32FromRealMacro(ac.green * 255.99f);
    rgba[2] = RwInt32FromRealMacro(ac.blue * 255.99f);
    rgba[3] = RwInt32FromRealMacro(ac.alpha * 255.99f);

    color->red = 255;
    if (rgba[0] < 255)
        color->red = (RwUInt8)rgba[0];
    color->green = 255;
    if (rgba[1] < 255)
        color->green = (RwUInt8)rgba[1];
    color->blue = 255;
    if (rgba[2] < 255)
        color->blue = (RwUInt8)rgba[2];
    color->alpha = 255;
    if (rgba[3] < 255)
        color->alpha = (RwUInt8)rgba[3];
}

static inline OctantMap GetOctAdr(RwRGBA *c)
{
    int cs = palQuantChannelBits - QuantDepth;

    return (splice[c->red >> cs] << 3) | (splice[c->green >> cs] << 2) | (splice[c->blue >> cs] << 1) |
           splice[c->alpha >> cs];
}

static inline _rwPalQuantOctNode *AllocateToLeaf(RwPalQuant *pq, _rwPalQuantOctNode *root, OctantMap Octs,
                                                 RwInt32 depth)
{
    if (depth == 0)
    {
        return root;
    }

    if (!root->Branch.dir[Octs & (palQuantBranchCount - 1)])
    {
        _rwPalQuantOctNode *node;

        node = CreateCube(pq);
        root->Branch.dir[Octs & (palQuantBranchCount - 1)] = node;
        InitBranch(&node->Branch);
        if (depth == 1)
        {
            InitLeaf(&node->Leaf);
        }
    }

    return AllocateToLeaf(pq, root->Branch.dir[Octs & (palQuantBranchCount - 1)], Octs >> palQuantBranchBits,
                          depth - 1);
}

void RwPalQuantAddImage(RwPalQuant *pq, RwImage *img, RwReal weight)
{
    RwInt32 stride = img->stride;
    RwRGBA *palette = img->palette;
    RwUInt8 *pixels = img->cpPixels;
    RwInt32 x, y = img->height;

    switch (img->depth)
    {
        case 4:
        case 8:
        {
            while (y--)
            {
                RwUInt8 *pixel = pixels;

                x = img->width;
                while (x--)
                {
                    RwRGBA *color = &palette[*pixel];
                    OctantMap Octs;
                    _rwPalQuantOctNode *leaf;

                    Octs = GetOctAdr(color);
                    leaf = AllocateToLeaf(pq, pq->root, Octs, QuantDepth);

                    LeafAddPixel(&leaf->Leaf, color, weight);
                    pixel++;
                }

                pixels += stride;
            }
            break;
        }
        case 32:
        {
            while (y--)
            {
                RwRGBA *color = (RwRGBA *)pixels;

                x = img->width;
                while (x--)
                {
                    OctantMap Octs;
                    _rwPalQuantOctNode *leaf;

                    Octs = GetOctAdr(color);
                    leaf = AllocateToLeaf(pq, pq->root, Octs, QuantDepth);

                    LeafAddPixel(&leaf->Leaf, color, weight);
                    color++;
                }

                pixels += stride;
            }
            break;
        }
    }
}

/* Gives every leaf under root inside region the palette index palIndex. origin is the node's corner, in the colour
   space of QuantDepth bits a channel, and the node is 1 << depth wide */
void assignindex(_rwPalQuantOctNode *root, RwInt32 *origin, RwInt32 depth, _rwPalQuantRGBABox *region,
                 RwInt32 palIndex)
{
    RwInt32 i;
    RwInt32 d0, d1, d2, d3;
    _rwPalQuantRGBABox node;

    if (!root)
    {
        return;
    }

    node.col0[0] = origin[0];
    node.col0[1] = origin[1];
    node.col0[2] = origin[2];
    node.col0[3] = origin[3];
    node.col1[0] = origin[0] + (1 << depth);
    node.col1[1] = origin[1] + (1 << depth);
    node.col1[2] = origin[2] + (1 << depth);
    node.col1[3] = origin[3] + (1 << depth);

    d0 = node.col1[0] - region->col0[0];
    d1 = node.col1[1] - region->col0[1];
    d2 = node.col1[2] - region->col0[2];
    d3 = node.col1[3] - region->col0[3];
    if (d0 <= 0 || d1 <= 0 || d2 <= 0 || d3 <= 0)
    {
        return;
    }

    d0 = node.col0[0] - region->col1[0];
    d1 = node.col0[1] - region->col1[1];
    d2 = node.col0[2] - region->col1[2];
    d3 = node.col0[3] - region->col1[3];
    if (d0 >= 0 || d1 >= 0 || d2 >= 0 || d3 >= 0)
    {
        return;
    }

    if (depth == 0)
    {
        root->Leaf.palIndex = (RwUInt8)palIndex;
        return;
    }

    depth--;
    for (i = 0; i < palQuantBranchCount; i++)
    {
        RwInt32 suborigin[4];

        suborigin[0] = origin[0] + (((i >> 3) & 1) << depth);
        suborigin[1] = origin[1] + (((i >> 2) & 1) << depth);
        suborigin[2] = origin[2] + (((i >> 1) & 1) << depth);
        suborigin[3] = origin[3] + ((i & 1) << depth);

        assignindex(root->Branch.dir[i], suborigin, depth, region, palIndex);
    }
}

/* Adds the stats of the leaves under root inside region to volume */
void addvolume(_rwPalQuantOctNode *root, RwInt32 *origin, RwInt32 depth, _rwPalQuantRGBABox *region,
               _rwPalQuantLeafNode *volume)
{
    RwInt32 i;
    RwInt32 d0, d1, d2, d3;
    _rwPalQuantRGBABox node;

    if (!root)
    {
        return;
    }

    node.col0[0] = origin[0];
    node.col0[1] = origin[1];
    node.col0[2] = origin[2];
    node.col0[3] = origin[3];
    node.col1[0] = origin[0] + (1 << depth);
    node.col1[1] = origin[1] + (1 << depth);
    node.col1[2] = origin[2] + (1 << depth);
    node.col1[3] = origin[3] + (1 << depth);

    d0 = node.col1[0] - region->col0[0];
    d1 = node.col1[1] - region->col0[1];
    d2 = node.col1[2] - region->col0[2];
    d3 = node.col1[3] - region->col0[3];
    if (d0 <= 0 || d1 <= 0 || d2 <= 0 || d3 <= 0)
    {
        return;
    }

    d0 = node.col0[0] - region->col1[0];
    d1 = node.col0[1] - region->col1[1];
    d2 = node.col0[2] - region->col1[2];
    d3 = node.col0[3] - region->col1[3];
    if (d0 >= 0 || d1 >= 0 || d2 >= 0 || d3 >= 0)
    {
        return;
    }

    /* All of the node is inside: its stats are its branch's sum */
    d0 = node.col0[0] - region->col0[0];
    d1 = node.col0[1] - region->col0[1];
    d2 = node.col0[2] - region->col0[2];
    d3 = node.col0[3] - region->col0[3];
    if (d0 >= 0 && d1 >= 0 && d2 >= 0 && d3 >= 0)
    {
        d0 = region->col1[0] - node.col1[0];
        d1 = region->col1[1] - node.col1[1];
        d2 = region->col1[2] - node.col1[2];
        d3 = region->col1[3] - node.col1[3];
        if (d0 >= 0 && d1 >= 0 && d2 >= 0 && d3 >= 0)
        {
            StatsAdd(volume, volume, &root->Leaf);
            return;
        }
    }

    if (depth > 0)
    {
        depth--;
        for (i = 0; i < palQuantBranchCount; i++)
        {
            RwInt32 suborigin[4];

            suborigin[0] = origin[0] + (((i >> 3) & 1) << depth);
            suborigin[1] = origin[1] + (((i >> 2) & 1) << depth);
            suborigin[2] = origin[2] + (((i >> 1) & 1) << depth);
            suborigin[3] = origin[3] + ((i & 1) << depth);

            addvolume(root->Branch.dir[i], suborigin, depth, region, volume);
        }
    }
}

/* Halves cube along dir until the two sides' variances balance, keeping the cut with the least total in cut[dir] */
static inline RwReal FindBestCut(_rwPalQuantOctNode *root, _rwPalQuantRGBABox *cube, RwInt32 dir, RwInt32 *cut,
                                 _rwPalQuantLeafNode *whole)
{
    _rwPalQuantRGBABox infcube;
    RwReal best;
    RwInt32 lo, hi;

    best = whole->var;
    infcube = *cube;

    lo = cube->col0[dir];
    hi = cube->col1[dir];

    while (hi - lo > 1)
    {
        _rwPalQuantLeafNode left, right;
        RwInt32 origin[4];
        RwInt32 mid;

        mid = lo + ((hi - lo) >> 1);
        infcube.col1[dir] = mid;

        origin[0] = 0;
        origin[1] = 0;
        origin[2] = 0;
        origin[3] = 0;

        InitLeaf(&left);
        addvolume(root, origin, QuantDepth, &infcube, &left);

        StatsSub(&right, whole, &left);

        if (left.weight == 0.0f)
        {
            lo = mid;
        }
        else if (right.weight == 0.0f)
        {
            hi = mid;
        }
        else
        {
            if (left.var + right.var < best)
            {
                best = left.var + right.var;
                cut[dir] = infcube.col1[dir];
            }

            if (left.var < right.var)
            {
                lo = mid;
            }
            else
            {
                hi = mid;
            }
        }
    }

    return best;
}

/* A box's volume: the sums of the leaves inside it */
static inline void nVol(_rwPalQuantLeafNode *volume, _rwPalQuantOctNode *root, _rwPalQuantRGBABox *cube)
{
    RwInt32 origin[4];

    origin[0] = 0;
    origin[1] = 0;
    origin[2] = 0;
    origin[3] = 0;

    InitLeaf(volume);
    addvolume(root, origin, QuantDepth, cube, volume);
}

/* Cuts set1 in two along the channel whose best cut leaves the least variance, if that's less than the whole box's,
   the other half going to set2. Its own function here (0x0034B250), with FindBestCut inlined into it four times; the
   name is Android's palquant's (invented for this version) */
/* Draft, near-miss: the channel is chosen by a loop, fully unrolled: its end, &cutvar[4], is the cut array's address
   the game keeps in a1 (0x0034B780). The game knows dir is 0 in the first test (0x0034B76C), where ours still works
   out cutvar[dir]. Starting the loop at 1 gives the known index but a pointer to cutvar[1] for the others; the three
   tests written out (`if (cutvar[1] < cutvar[dir]) dir = 1;` ...) give the game's tests (339/392, cutvar[3] compared
   from $f20) but not the cut array's address in a1 */
RwBool nCut(_rwPalQuantOctNode *root, _rwPalQuantLeafNode *whole, _rwPalQuantRGBABox *set1, _rwPalQuantRGBABox *set2)
{
    RwReal cutvar[4];
    RwInt32 cut[4];
    RwInt32 dir;
    RwInt32 i;

    cutvar[0] = FindBestCut(root, set1, 0, cut, whole);
    cutvar[1] = FindBestCut(root, set1, 1, cut, whole);
    cutvar[2] = FindBestCut(root, set1, 2, cut, whole);
    cutvar[3] = FindBestCut(root, set1, 3, cut, whole);

    dir = 0;
    for (i = 0; i < 4; i++)
    {
        if (cutvar[i] < cutvar[dir])
        {
            dir = i;
        }
    }

    if (cutvar[dir] < whole->var)
    {
        *set2 = *set1;
        set1->col1[dir] = set2->col0[dir] = (RwUInt8)cut[dir];

        return TRUE;
    }

    return FALSE;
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
                    StatsAdd(&root->Leaf, &root->Leaf, leaf);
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
            RepresentativeColor(&palette[nodeIndex], &root->Leaf);
            root->Leaf.palIndex = (RwUInt8)nodeIndex;
            nodeIndex++;
        }
    }

    return nodeIndex;
}

/* Assigns a palette index from the tree's zero origin, like nVol's root traversal (name invented).
   The resolver evaluates the tree, cube and index before initialising the origin (0x0034C148). */
static inline void nAssignIndex(_rwPalQuantOctNode *root, _rwPalQuantRGBABox *cube, RwInt32 index)
{
    RwInt32 origin[4];
    origin[0] = 0;
    origin[1] = 0;
    origin[2] = 0;
    origin[3] = 0;
    assignindex(root, origin, QuantDepth, cube, index);
}

RwInt32 RwPalQuantResolvePalette(RwRGBA *palette, RwInt32 maxcols, RwPalQuant *pq)
{
    RwRGBA rootOrigin;
    RwInt32 numcols;
    RwInt32 numleafs;
    RwInt32 i;

    /* a call to memset (0x0034B8B0): the unit builds with -fno-builtin */
    memset(&rootOrigin, 0, sizeof(rootOrigin));
    CalcNodeWeights(pq->root, &rootOrigin, QuantDepth);

    for (i = 0; i < maxcols; i++)
    {
        palette[i].red = 0;
        palette[i].green = 0;
        palette[i].blue = 0;
        palette[i].alpha = 0;
    }

    /* Default to the requested palette size; only the direct leaf palette changes it (0x0034BB30, 0x0034BC0C). */
    numcols = maxcols;
    numleafs = CountLeafs(pq->root, QuantDepth);
    if (numleafs <= maxcols)
    {
        numcols = numleafs;
        ExtractNodes(pq->root, palette, 0, QuantDepth);
    }
    else
    {
        RwInt32 k;

        pq->Mcube[0].col0[0] = 0;
        pq->Mcube[0].col0[1] = 0;
        pq->Mcube[0].col0[2] = 0;
        pq->Mcube[0].col0[3] = 0;
        pq->Mcube[0].col1[0] = 1 << QuantDepth;
        pq->Mcube[0].col1[1] = 1 << QuantDepth;
        pq->Mcube[0].col1[2] = 1 << QuantDepth;
        pq->Mcube[0].col1[3] = 1 << QuantDepth;

        nVol(&pq->Mvol[0], pq->root, &pq->Mcube[0]);
        pq->Mvv[0] = pq->Mvol[0].var;

        for (i = 1; i < maxcols; i++)
        {
            RwInt32 which = -1;
            RwReal maxvar = 0.0f;

            for (k = 0; k < i; k++)
            {
                if (pq->Mvv[k] > maxvar)
                {
                    maxvar = pq->Mvv[k];
                    which = k;
                }
            }

            if (which == -1)
            {
                break;
            }

            if (nCut(pq->root, &pq->Mvol[which], &pq->Mcube[which], &pq->Mcube[i]))
            {
                nVol(&pq->Mvol[which], pq->root, &pq->Mcube[which]);
                nVol(&pq->Mvol[i], pq->root, &pq->Mcube[i]);
                pq->Mvv[which] = pq->Mvol[which].var;
                pq->Mvv[i] = pq->Mvol[i].var;
            }
            else
            {
                /* No cut helps: this box is done, and the colour goes to another one */
                pq->Mvv[which] = 0.0f;
                i--;
            }
        }

        for (i = 0; i < maxcols; i++)
        {
            nAssignIndex(pq->root, &pq->Mcube[i], i);
            RepresentativeColor(&palette[i], &pq->Mvol[i]);
        }
    }

    return numcols;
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

/* The game loads the TRUE that dstPacked is tested against into a register of its own ahead of the frame's saves
   (0x0034C29C), which a variable set at its declaration gives; a constant in the test is loaded just before it.
   TODO(#1508): the variable's original purpose and name are unknown */
void RwPalQuantMatchImage(RwUInt8 *dstpixels, RwInt32 dststride, RwInt32 dstdepth, RwBool dstPacked, RwPalQuant *pq,
                          RwImage *img)
{
    RwUInt32 x, width, height, stride;
    RwUInt8 *pixels, *dstLinePixels;
    RwUInt8 nodeIndex;
    OctantMap Octs;
    RwBool packed = TRUE;

    stride = img->stride;
    pixels = img->cpPixels;

    if (dstdepth == 4 && dstPacked == packed)
    {
        switch (img->depth)
        {
            case 4:
            case 8:
            {
                RwRGBA *palette = img->palette;

                height = img->height;
                while (height--)
                {
                    RwUInt8 *srcLinePixels = pixels;

                    dstLinePixels = dstpixels;
                    width = img->width;
                    for (x = 0; x < width; x++)
                    {
                        RwRGBA *color = &palette[*srcLinePixels++];

                        Octs = GetOctAdr(color);
                        nodeIndex = GetIndex(pq->root, Octs, QuantDepth);
                        if (x & 1)
                        {
                            *dstLinePixels &= 0x0f;
                            *dstLinePixels |= (nodeIndex & 0x0f) << 4;
                            dstLinePixels++;
                        }
                        else
                        {
                            *dstLinePixels &= 0xf0;
                            *dstLinePixels |= nodeIndex & 0x0f;
                        }
                    }

                    pixels += stride;
                    dstpixels += dststride;
                }
                break;
            }
            case 32:
            {
                height = img->height;
                while (height--)
                {
                    RwRGBA *srcLinePixels = (RwRGBA *)pixels;

                    dstLinePixels = dstpixels;
                    width = img->width;
                    for (x = 0; x < width; x++)
                    {
                        RwRGBA *color = srcLinePixels++;

                        Octs = GetOctAdr(color);
                        nodeIndex = GetIndex(pq->root, Octs, QuantDepth);
                        if (x & 1)
                        {
                            *dstLinePixels &= 0x0f;
                            *dstLinePixels |= (nodeIndex & 0x0f) << 4;
                            dstLinePixels++;
                        }
                        else
                        {
                            *dstLinePixels &= 0xf0;
                            *dstLinePixels |= nodeIndex & 0x0f;
                        }
                    }

                    pixels += stride;
                    dstpixels += dststride;
                }
                break;
            }
        }
    }
    else
    {
        switch (img->depth)
        {
            case 4:
            case 8:
            {
                RwRGBA *palette = img->palette;

                height = img->height;
                while (height--)
                {
                    RwUInt8 *srcLinePixels = pixels;

                    dstLinePixels = dstpixels;
                    width = img->width;
                    while (width--)
                    {
                        RwRGBA *color = &palette[*srcLinePixels++];

                        Octs = GetOctAdr(color);
                        nodeIndex = GetIndex(pq->root, Octs, QuantDepth);
                        *dstLinePixels++ = nodeIndex;
                    }

                    pixels += stride;
                    dstpixels += dststride;
                }
                break;
            }
            case 32:
            {
                height = img->height;
                while (height--)
                {
                    RwRGBA *srcLinePixels = (RwRGBA *)pixels;

                    dstLinePixels = dstpixels;
                    width = img->width;
                    while (width--)
                    {
                        Octs = GetOctAdr(srcLinePixels++);
                        nodeIndex = GetIndex(pq->root, Octs, QuantDepth);
                        *dstLinePixels++ = nodeIndex;
                    }

                    pixels += stride;
                    dstpixels += dststride;
                }
                break;
            }
        }
    }
}

void RwPalQuantSetMaxDepth(RwUInt32 depth)
{
    QuantDepth = (RwUInt8)depth;
}

RwUInt32 RwPalQuantGetMaxDepth(void)
{
    return QuantDepth;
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

