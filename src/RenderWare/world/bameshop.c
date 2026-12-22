#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <rwcore.h>
#include <rpworld.h>
/* RWERROR: rpdbgerr.h's release one, with the world plugin's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which rpworld.lib's bameshop.obj has as _rcsid at .rdata+0 and the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/bameshop.c#1 $";

/* The default and exhaustive tristrippers (TriStripMeshGenerate, BuildMeshGenerateExhaustiveTriStrip) work on these
 * (Android's bameshop.cpp, from its DWARF) */

typedef struct TriStripListEntry TriStripListEntry;

struct TriStripListEntry
{
    RwUInt16 *strip;
    RwUInt32 stripLen;
    RwUInt32 stripSize;
    TriStripListEntry *next;
};

typedef struct TriStripList TriStripList;

struct TriStripList
{
    TriStripListEntry *head;
};

typedef struct TriBinEntry TriBinEntry;

typedef struct Edge Edge;

struct Edge
{
    RwUInt16 v1;
    RwUInt16 v2;
    TriBinEntry *tri1;
    TriBinEntry *tri2;
    Edge *next;
};

struct TriBinEntry
{
    RwUInt32 tri;
    Edge *edge[3];
    TriBinEntry *next;
    TriBinEntry *prev;
    RwBool used;
    RwBool used2;
    RwUInt8 adjCount;
};

typedef struct TriBinList TriBinList;

struct TriBinList
{
    TriBinEntry *head;
};

typedef struct MeshOpFreeLists MeshOpFreeLists;

struct MeshOpFreeLists
{
    RwFreeList *binEntryFreeList;
    RwFreeList *edgeFreeList;
};

typedef struct RpMeshopStatic RpMeshopStatic;

struct RpMeshopStatic
{
    RpMeshHeader nullMeshHeader;
    RpTriStripMeshCallBack meshTristripMethod;
    void *data;
};

typedef struct _rpTriStripTunnel _rpTriStripTunnel;

struct _rpTriStripTunnel
{
    RwUInt32 length;
    RwUInt32 maxLength;
    RpTriStripEdge **edges;
    RpTriStripPolygon **polygons;
};

typedef struct _rpTriStripTunnelStack _rpTriStripTunnelStack;

struct _rpTriStripTunnelStack
{
    RpTriStripEdge *edge;
    RpTriStripPolygon *polygon;
    RwUInt32 length;
};

typedef struct _rpTriStripVertex _rpTriStripVertex;

struct _rpTriStripVertex
{
    RwUInt32 numEdges;
    RwLinkList triangleList;
};

typedef struct _rpTriStripEdge _rpTriStripEdge;

struct _rpTriStripEdge
{
    RpTriStripEdge *edge;
    RwLLLink inVertexLink;
};

/* Android's (not in its DWARF): what's free for a trial (currentAttempt up to 3) and for real */
#define EDGEFREE2(edge) (((edge)->tri1 && !(edge)->tri1->used2) + ((edge)->tri2 && !(edge)->tri2->used2))
#define EDGEFREE(edge) (((edge)->tri1 && !(edge)->tri1->used) + ((edge)->tri2 && !(edge)->tri2->used))
#define EDGEAVAIL(e) (((e)->tri1 && !(e)->tri1->used) + ((e)->tri2 && !(e)->tri2->used))

#define RwMin(a, b) (((a) > (b)) ? (b) : (a))

/* The tristrippers' constants (all real names unknown):
   - the passes before the real one (currentAttempt 0 to 3), which only try strips out (EDGEFREE2, used2);
   - the triangles' bins, by how many free neighbours they have (0 to 3);
   - _rpTriStripPolygonWindingCorrect's windings are 1 and 2, and a strip's turn swaps them;
   - the cache-aware stripper's mark for a triangle already taken;
   - the fill of a new tristrip mesh header, before it's written. */
#define TRISTRIPNUMTRIALS 4  /* real name unknown */
#define TRISTRIPNUMBINS 4  /* real name unknown */
#define TRISTRIPWINDINGSWAP 3  /* real name unknown */
#define TRISTRIPTAKENINDEX 0xFFFF  /* real name unknown */
#define TRISTRIPMESHFILL 0xCD  /* real name unknown */

/* RpTriStripDefaultCost's weights: a strip's base cost and what each fan in it adds (PC #4452) */
#define TRISTRIPCOSTBASE 40000  /* real name unknown */
#define TRISTRIPCOSTFAN 10000  /* real name unknown */

/* TriStripJoin's room for the stitching, a strip: the repeated vertices it writes between two strips (PC #4452) */
#define TRISTRIPJOINEXTRA 6  /* real name unknown */

/* The bare numbers left (PC #4452) are a triangle's: its 3 vertices, indices and edges (`% 3`, `numIndices / 3`, `*
   3`), the three trial offsets (cases 0-2), and RpTriStripMeshQuick's 6 directions, each edge both ways (j < 3 the
   first vertex, else the second), with its adjList by neighbour count as the bins are (TRISTRIPNUMBINS); the bins' and
   adjList's heads are cleared one subscript a line; TriStripMeshGenerate's vertex tags are a bitset of 32-bit words
   (`>> 5`, `& 31`, `+ 31) / 8` bytes); the free lists' sizes are tuning (a tenth of the triangles plus 5, blocks of 4);
   and the tunneller's 0.001f is its quality's base (minCoeff = 0.001 to the quality) */

/* Everything else of the PC file, the tristrippers, the tunneller and the mesh optimiser, is in bameshopapi.c, the
 * PS2 build's unit (#1086). What's left is only here: _rpTriStripPolygonNumStripEdges, static as in Android and in
 * the SDK's bameshop.obj (PC #850), which the game has inlined into _rpTriStripMeshComplementTunnel, and the meshop
 * statics bameshopapi.c refers to by address. */

/* in bameshopapi.c */
extern RpMeshHeader *RpBuildMeshGenerateDefaultTriStrip(RpBuildMesh *buildMesh, void *data);

static RpMeshopStatic MeshopStatic = {{0, 0, 0, 0, 0}, RpBuildMeshGenerateDefaultTriStrip, NULL};

static RwUInt32 _rpTriStripPolygonNumStripEdges(RpTriStripPolygon *polygon)
{
    RwUInt32 i;
    RwUInt32 numStripEdges = 0;

    for (i = 0; i < polygon->numEdges; i++)
    {
        if (polygon->edges[i]->strip)
        {
            numStripEdges++;
        }
    }

    return numStripEdges;
