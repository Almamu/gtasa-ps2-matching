#include <rwcore.h>

#include <string.h>

#include "../../plcore/baerr.h"
#include "p2nodetypes.h"

/* The PS2 build of RenderWare's p2dep.c: the pipeline unlock's cluster dependency chase. The helpers are static;
   _ReqCreate, _ReqAddEntry and the searches are expanded inline, the passes are not */

enum
{
    rwID_COREPLUGIN = 1
};

/* the chase's errors (RenderWare's rx error codes) */
enum
{
    E_RX_DEP_DEPENDENCIESMISMATCH = 0x1D,
    E_RX_DEP_DUPLICATECLUSTERDEFS = 0x1E,
    E_RX_DEP_NULLCLUSTERDEF = 0x1F,
    E_RX_DEP_OUTOFMEMORY = 0x20
};

/* These two error entry points retain address-based linker names. */
#define _rwerror func_003331D8
#define RwErrorSet func_003332A0
extern RwInt32 func_003331D8(RwInt32 error, ...);
extern RwError *func_003332A0(RwError *error);

#define rxSTALACUNIT sizeof(void *)
#define rxSTALACMASK (rxSTALACUNIT - 1)

typedef enum RxClusterValid
{
    rxCLVALID_NOCHANGE = 0,
    rxCLVALID_VALID = 1,
    rxCLVALID_INVALID = 2,
    rxCLUSTERVALIDFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RxClusterValid;


struct RxOutputSpec
{
    RwChar *name;
    RxClusterValid *outputClusters;
    RxClusterValid allOtherClusters;
};

struct RxClusterDefinition
{
    RwChar *name;
    RwUInt32 defaultStride;
    RwUInt32 defaultAttributes;
    const RwChar *attributeSet;
};

struct RxPipelineCluster
{
    RxClusterDefinition *clusterRef;
    RwUInt32 creationAttributes;
};

typedef struct RxPipelineRequiresCluster
{
    RxClusterDefinition *clusterDef;
    RxClusterValidityReq rqdOrOpt;
    RwUInt32 slotIndex;
} RxPipelineRequiresCluster;

typedef struct RxCluster
{
    RwUInt16 flags;
    RwUInt16 stride;
    void *data;
    void *currentData;
    RwUInt32 numAlloced;
    RwUInt32 numUsed;
    RxPipelineCluster *clusterRef;
    RwUInt32 attributes;
} RxCluster;

typedef struct RxPacket
{
    RwUInt16 flags;
    RwUInt16 numClusters;
    RxPipeline *pipeline;
    RwUInt32 *inputToClusterSlot;
    RwUInt32 *slotsContinue;
    RxPipelineCluster **slotClusterRefs;
    RxCluster clusters[1];
} RxPacket;

typedef struct rxReq rxReq;
typedef struct RwReqEntry RwReqEntry;
typedef struct RwScopeTrace RwScopeTrace;

struct RxPipelineNodeTopSortData
{
    RwUInt32 numIns;
    RwUInt32 numInsVisited;
    rxReq *req;
};

struct rxReq
{
    RwUInt32 numused;
    RwUInt32 numalloced;
    RwUInt32 unavailslots;
    RwReqEntry *reqentries;
    RxPipelineNode *node;
};

struct RwReqEntry
{
    RxClusterDefinition *clusterDef;
    RxClusterValidityReq required;
    RwUInt32 inputs;
    RwScopeTrace *st;
    RwReqEntry *next;
    rxReq *req;
    RwUInt32 outbf;
    RwUInt32 assignedslot;
    RxPipelineNode *originatingNode;
};

struct RwScopeTrace
{
    RwReqEntry *head;
    RwScopeTrace *continuation;
    RwScopeTrace *next;
    RwScopeTrace *parent;
};

/* in p2define.c */
extern void *StalacTiteAlloc(RwUInt32 size);
extern void *StalacMiteAlloc(RwUInt32 size);
extern RwUInt32 PipelineCalcNumUniqueClusters(RxPipeline *pipeline);

/* in p2resort.c */
extern void _rx_rxRadixExchangeSort(void *elements, RwUInt32 numElements, RwUInt32 elementSize,
                                    RwUInt32 elementKeyOffset, RwUInt32 keyLo, RwUInt32 keyHi);

static rxReq *_ReqCreate(RxPipelineNode *node, RwUInt32 numClusters)
{
    rxReq *req;

    req = (rxReq *)StalacTiteAlloc(sizeof(rxReq));
    if (req != NULL)
    {
        req->reqentries = (RwReqEntry *)StalacTiteAlloc(numClusters * sizeof(RwReqEntry));
        if (req->reqentries != NULL)
        {
            req->numused = 0;
            req->numalloced = numClusters;
            req->node = node;
            req->unavailslots = 0;

            return req;
        }
    }

    return NULL;
}

static RwReqEntry *_ReqSearch4Cluster(rxReq *req, RxClusterDefinition *clusterDef)
{
    if (req->numused)
    {
        RwReqEntry *reqentry = req->reqentries;
        RwUInt32 n;

        for (n = 0; n < req->numused; n++, reqentry++)
        {
            if (reqentry->clusterDef == clusterDef)
            {
                return reqentry;
            }
        }
    }

    return NULL;
}

static RwReqEntry *_ReqAddEntry(rxReq *req, RxClusterDefinition *clusterDef, RxClusterValidityReq required,
                                RwUInt32 inputs, RxPipelineNode *originatingNode)
{
    RwReqEntry *reqentry;

    reqentry = _ReqSearch4Cluster(req, clusterDef);

    if (reqentry != NULL)
    {
        if (required == rxCLREQ_REQUIRED)
        {
            reqentry->required = rxCLREQ_REQUIRED;
            reqentry->originatingNode = originatingNode;
        }

        return reqentry;
    }

    reqentry = &req->reqentries[req->numused];
    req->numused++;

    reqentry->clusterDef = clusterDef;
    reqentry->required = required;
    reqentry->inputs = inputs;
    reqentry->next = NULL;
    reqentry->req = req;
    reqentry->st = NULL;
    reqentry->outbf = 0;
    reqentry->assignedslot = (RwUInt32)-1;
    reqentry->originatingNode = originatingNode;

    return reqentry;
}

static void _ReqDeleteEntry(rxReq *req, RwReqEntry *reqentry)
{
    if (reqentry != &req->reqentries[req->numused - 1])
    {
        *reqentry = req->reqentries[req->numused - 1];
    }

    req->numused--;
}

static RwUInt32 _IoSpecSearch4Cluster(RxIoSpec *iospec, RxClusterDefinition *clusterDef)
{
    RwUInt32 i;

    for (i = 0; i < iospec->numClustersOfInterest; i++)
    {
        if (iospec->clustersOfInterest[i].clusterDef == clusterDef)
        {
            return i;
        }
    }

    return (RwUInt32)-1;
}

#ifdef NONMATCHING
/* Near-miss: the inlined searches keep their counter and pointers in other registers, and the original bumps the
   counter once per unrolled copy (0x36f8ac) where gcc adds 4 at the loop's end; also in the three passes below.
   The per-copy increments are unroll.c's for a biv it can't split (find_splittable_regs): the search loop has an
   early exit, so its counter is only split when it isn't used after the loop or before its initialisation, which is
   the case here ("Biv N safe to split" in the .loop dump) and not in the game's. Breaking out and testing the
   counter after the loop, a while loop, or an unguarded for loop don't give it */
static void _PropDownElimPath(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *clusterDef)
{
    RwUInt32 i;
    RxIoSpec *iospec = &node->nodeDef->io;
    RwReqEntry *reqentry = _ReqSearch4Cluster(node->topSortData->req, clusterDef);

    if (reqentry != NULL)
    {
        reqentry->inputs--;

        if (reqentry->inputs == 0)
        {
            _ReqDeleteEntry(node->topSortData->req, reqentry);

            for (i = 0; i < node->numOutputs; i++)
            {
                if (node->outputs[i] != (RwUInt32)-1)
                {
                    RxOutputSpec *outspec = &node->nodeDef->io.outputs[i];
                    RwUInt32 n = _IoSpecSearch4Cluster(iospec, clusterDef);
                    RxClusterValid presinout;

                    if (n == (RwUInt32)-1)
                    {
                        presinout = outspec->allOtherClusters;
                    }
                    else
                    {
                        presinout = outspec->outputClusters[n];
                    }

                    if (presinout == rxCLVALID_NOCHANGE)
                    {
                        _PropDownElimPath(pipeline, &pipeline->nodes[node->outputs[i]], clusterDef);
                    }
                }
            }
        }
    }
}

static RwScopeTrace *_ScopeTraceCreate(RwScopeTrace **headref)
{
    RwScopeTrace *scopetrace;

    scopetrace = (RwScopeTrace *)StalacTiteAlloc(sizeof(RwScopeTrace));
    if (scopetrace)
    {
        scopetrace->continuation = NULL;
        scopetrace->head = NULL;
        scopetrace->parent = NULL;
        scopetrace->next = *headref;
        *headref = scopetrace;

        return scopetrace;
    }

    return NULL;
}

static void _ScopeTraceAddEntry(RwScopeTrace *scopetrace, RwReqEntry *reqentry)
{
    reqentry->next = scopetrace->head;
    scopetrace->head = reqentry;
}

static void _ScopeTraceMerge(RwScopeTrace **headref, RwScopeTrace *p, RwScopeTrace *q)
{
    RwScopeTrace *proot = p;
    RwScopeTrace *qroot = q;

    while (proot->parent != NULL)
    {
        proot = proot->parent;
    }

    while (qroot->parent != NULL)
    {
        qroot = qroot->parent;
    }

    if (proot != qroot)
    {
        RwScopeTrace *prootfinalpage = proot;

        while (prootfinalpage->continuation != NULL)
        {
            prootfinalpage = prootfinalpage->continuation;
        }

        prootfinalpage->continuation = qroot;

        qroot->parent = proot;

        while (*headref != qroot)
        {
            headref = &(*headref)->next;
        }

        *headref = (*headref)->next;
    }
}

#endif

#ifdef NONMATCHING
/* Near-misses, as _PropDownElimPath */
static RwUInt32 _PropagateDependenciesAndKillDeadPaths(RxPipeline *pipeline)
{
    RwUInt32 numUniqueClusters;
    RwUInt32 i, j, k;
    RxPipelineNode *node;

    i = pipeline->numNodes;
    node = &pipeline->nodes[pipeline->numNodes - 1];

    do
    {
        RxIoSpec *iospec = &node->nodeDef->io;

        for (j = 0; j < node->nodeDef->io.numClustersOfInterest; j++)
        {
            RxClusterDefinition *cluster =
                node->nodeDef->io.clustersOfInterest[j].clusterDef;

            if (cluster == NULL)
            {
                RWERRORCORE((E_RX_DEP_NULLCLUSTERDEF, node->nodeDef->name, j));
                return E_RX_DEP_NULLCLUSTERDEF;
            }

            for (k = j + 1; k < node->nodeDef->io.numClustersOfInterest; k++)
            {
                RxClusterDefinition *cluster2 =
                    node->nodeDef->io.clustersOfInterest[k].clusterDef;

                if (cluster == cluster2)
                {
                    RWERRORCORE((E_RX_DEP_DUPLICATECLUSTERDEFS, node->nodeDef->name, cluster2->name));
                    return E_RX_DEP_DUPLICATECLUSTERDEFS;
                }
            }
        }

        numUniqueClusters = PipelineCalcNumUniqueClusters(pipeline);
        if ((node->topSortData->req = _ReqCreate(node, numUniqueClusters)) == NULL)
        {
            RWERRORCORE((E_RX_DEP_OUTOFMEMORY));
            return E_RX_DEP_OUTOFMEMORY;
        }

        for (j = 0; j < node->numOutputs; j++)
        {
            if (node->outputs[j] != (RwUInt32)-1)
            {
                RxPipelineNode *outnode = &pipeline->nodes[node->outputs[j]];
                RxOutputSpec *outspec = &node->nodeDef->io.outputs[j];

                for (k = 0; k < outnode->topSortData->req->numused; k++)
                {
                    RwReqEntry *reqentry =
                        (k < outnode->topSortData->req->numused) ? &outnode->topSortData->req->reqentries[k] : NULL;
                    RwUInt32 n = _IoSpecSearch4Cluster(iospec, reqentry->clusterDef);
                    RxClusterValid presinout =
                        (n == (RwUInt32)-1) ? outspec->allOtherClusters : outspec->outputClusters[n];

                    if (presinout == rxCLVALID_NOCHANGE)
                    {
                        if (!_ReqAddEntry(node->topSortData->req, reqentry->clusterDef, reqentry->required,
                                          node->topSortData->numIns, reqentry->originatingNode))
                        {
                            RWERRORCORE((E_RX_DEP_OUTOFMEMORY));
                            return E_RX_DEP_OUTOFMEMORY;
                        }
                    }
                    else
                    {
                        if (reqentry->required == rxCLREQ_REQUIRED)
                        {
                            if (presinout != rxCLVALID_VALID)
                            {
                                RWERRORCORE((E_RX_DEP_DEPENDENCIESMISMATCH, reqentry->clusterDef->name,
                                         reqentry->originatingNode->nodeDef->name, node->nodeDef->name, j,
                                         outspec->name));
                                return E_RX_DEP_DEPENDENCIESMISMATCH;
                            }
                        }
                        else
                        {
                            if (presinout == rxCLVALID_INVALID)
                            {
                                _PropDownElimPath(pipeline, outnode, reqentry->clusterDef);
                            }
                        }
                    }
                }
            }
        }

        for (j = 0; j < iospec->numClustersOfInterest; j++)
        {
            if (iospec->inputRequirements[j] != rxCLREQ_DONTWANT)
            {
                if (!_ReqAddEntry(node->topSortData->req, iospec->clustersOfInterest[j].clusterDef,
                                  iospec->inputRequirements[j], node->topSortData->numIns, node))
                {
                    RWERRORCORE((E_RX_DEP_OUTOFMEMORY));
                    return E_RX_DEP_OUTOFMEMORY;
                }
            }
        }
    } while (node--, --i);

    return 0;
}

static RwUInt32 _ForAllNodeReqsAddOutputClustersAndBuildContinuityBitfields(RxPipeline *pipeline)
{
    RwUInt32 i, j, k;
    RxPipelineNode *node;

    i = pipeline->numNodes;
    node = pipeline->nodes;

    do
    {
        RxIoSpec *iospec = &node->nodeDef->io;

        for (j = 0; j < iospec->numClustersOfInterest; j++)
        {
            if (iospec->clustersOfInterest[j].forcePresent != rxCLALLOWABSENT)
            {
                if (!_ReqAddEntry(node->topSortData->req, iospec->clustersOfInterest[j].clusterDef, rxCLREQ_DONTWANT, 1,
                                  node))
                {
                    RWERRORCORE((E_RX_DEP_OUTOFMEMORY));
                    return E_RX_DEP_OUTOFMEMORY;
                }
            }
        }

        for (j = 0; j < node->numOutputs; j++)
        {
            if (node->outputs[j] != (RwUInt32)-1)
            {
                RxPipelineNode *outnode = &pipeline->nodes[node->outputs[j]];
                RxOutputSpec *outspec = &node->nodeDef->io.outputs[j];

                for (k = 0; k < outnode->topSortData->req->numused; k++)
                {
                    RwReqEntry *reqentry =
                        (k < outnode->topSortData->req->numused) ? &outnode->topSortData->req->reqentries[k] : NULL;
                    RwUInt32 n = _IoSpecSearch4Cluster(iospec, reqentry->clusterDef);
                    RxClusterValid presinout =
                        (n == (RwUInt32)-1) ? outspec->allOtherClusters : outspec->outputClusters[n];

                    if (presinout != rxCLVALID_INVALID)
                    {
                        RwReqEntry *drivingreqe;

                        if (presinout != rxCLVALID_NOCHANGE)
                        {
                            if (!(drivingreqe = _ReqAddEntry(node->topSortData->req, reqentry->clusterDef,
                                                             rxCLREQ_DONTWANT, 1, node)))
                            {
                                RWERRORCORE((E_RX_DEP_OUTOFMEMORY));
                                return E_RX_DEP_OUTOFMEMORY;
                            }
                        }
                        else
                        {
                            drivingreqe = _ReqSearch4Cluster(node->topSortData->req, reqentry->clusterDef);
                        }

                        if (drivingreqe)
                        {
                            drivingreqe->outbf |= 1 << j;
                        }
                    }
                }
            }
        }
    } while (node++, --i);

    return 0;
}

static RwUInt32 _TraceClusterScopes(RxPipeline *pipeline, RwScopeTrace **stheadref)
{
    RxPipelineNode *node;
    RwUInt32 i, j, k;

    i = pipeline->numNodes;
    node = pipeline->nodes;

    do
    {
        for (k = 0; k < node->topSortData->req->numused; k++)
        {
            RwReqEntry *reqentry =
                (k < node->topSortData->req->numused) ? &node->topSortData->req->reqentries[k] : NULL;

            if (reqentry->st == NULL)
            {
                reqentry->st = _ScopeTraceCreate(stheadref);
                if (reqentry->st == NULL)
                {
                    RWERRORCORE((E_RX_DEP_OUTOFMEMORY));
                    return E_RX_DEP_OUTOFMEMORY;
                }

                _ScopeTraceAddEntry(reqentry->st, reqentry);
            }
        }

        for (j = 0; j < node->numOutputs; j++)
        {
            if (node->outputs[j] != (RwUInt32)-1)
            {
                RxPipelineNode *outnode = &pipeline->nodes[node->outputs[j]];

                for (k = 0; k < outnode->topSortData->req->numused; k++)
                {
                    RwReqEntry *reqentry =
                        (k < outnode->topSortData->req->numused) ? &outnode->topSortData->req->reqentries[k] : NULL;

                    if (reqentry->required != rxCLREQ_DONTWANT)
                    {
                        RwReqEntry *drivingreqe = _ReqSearch4Cluster(node->topSortData->req, reqentry->clusterDef);

                        if (drivingreqe && ((1 << j) & drivingreqe->outbf))
                        {
                            if (reqentry->st == NULL)
                            {
                                _ScopeTraceAddEntry(drivingreqe->st, reqentry);
                                reqentry->st = drivingreqe->st;
                            }
                            else
                            {
                                _ScopeTraceMerge(stheadref, reqentry->st, drivingreqe->st);
                            }
                        }
                    }
                }
            }
        }
    } while (node++, --i);

    return 0;
}
#else
extern RwUInt32 func_0036FB30(RxPipeline *pipeline);
extern RwUInt32 func_003702D0(RxPipeline *pipeline);
extern RwUInt32 func_00370938(RxPipeline *pipeline, RwScopeTrace **stheadref);
#define _PropagateDependenciesAndKillDeadPaths func_0036FB30
#define _ForAllNodeReqsAddOutputClustersAndBuildContinuityBitfields func_003702D0
#define _TraceClusterScopes func_00370938
#endif

static RwUInt32 _AssignClusterSlots(RxPipeline *pipeline, RwScopeTrace **stheadref)
{
    RwUInt32 numslotsused = 0;
    RwScopeTrace *st;

    for (st = *stheadref; st != NULL; st = st->next)
    {
        RwScopeTrace *st2;
        RwUInt32 unavailslots = 0;
        RwUInt32 assignedslot;

        st2 = st;
        do
        {
            RwReqEntry *reqentry;

            for (reqentry = st2->head; reqentry != NULL; reqentry = reqentry->next)
            {
                unavailslots |= reqentry->req->unavailslots;
            }

            st2 = st2->continuation;
        } while (st2 != NULL);

        assignedslot = 0;
        while (unavailslots & 1)
        {
            unavailslots >>= 1;
            assignedslot++;
        }

        if (assignedslot >= numslotsused)
        {
            numslotsused = assignedslot + 1;
        }

        st2 = st;
        do
        {
            RwReqEntry *reqentry;

            for (reqentry = st2->head; reqentry != NULL; reqentry = reqentry->next)
            {
                reqentry->assignedslot = assignedslot;
                reqentry->req->unavailslots |= 1 << assignedslot;
            }

            st2 = st2->continuation;
        } while (st2 != NULL);
    }

    pipeline->packetNumClusterSlots = numslotsused;

    return 0;
}

typedef void (*EnumPipelineClustersCallBack)(RxClusterDefinition *, RwUInt32, void *);

static RwUInt32 _EnumPipelineClusters(RwScopeTrace *head, EnumPipelineClustersCallBack fp, void *callbackprivatedata)
{
    RwScopeTrace *st;
    RwUInt32 numpipelineclusters = 0;

    for (st = head; st != NULL; st = st->next)
    {
        RwScopeTrace *stdedupe;

        for (stdedupe = head; stdedupe != st; stdedupe = stdedupe->next)
        {
            if (stdedupe->head->clusterDef == st->head->clusterDef)
            {
                break;
            }
        }

        if (stdedupe == st)
        {
            if (fp != NULL)
            {
                fp(st->head->clusterDef, numpipelineclusters, callbackprivatedata);
            }

            numpipelineclusters++;
        }
    }

    return numpipelineclusters;
}

static RwUInt32 _CountHeadNodeRqdsAndOpts(RxPipeline *pipeline)
{
    RxPipelineNode *node = &pipeline->nodes[0];
    RwUInt32 i, count = 0;

    for (i = 0; i < node->topSortData->req->numused; i++)
    {
        RwReqEntry *reqentry = (i < node->topSortData->req->numused) ? &node->topSortData->req->reqentries[i] : NULL;

        if ((reqentry->required == rxCLREQ_REQUIRED) || (reqentry->required == rxCLREQ_OPTIONAL))
        {
            count++;
        }
    }

    return count;
}

static void _WriteHeadNodeRqdsAndOpts2PipelineRequirements(RxPipeline *pipeline)
{
    RxPipelineNode *node = &pipeline->nodes[0];
    RwUInt32 i, count = 0;

    for (i = 0; i < node->topSortData->req->numused; i++)
    {
        RwReqEntry *reqentry = (i < node->topSortData->req->numused) ? &node->topSortData->req->reqentries[i] : NULL;

        if ((reqentry->required == rxCLREQ_REQUIRED) || (reqentry->required == rxCLREQ_OPTIONAL))
        {
            RxPipelineRequiresCluster *reqcl;

            reqcl = &pipeline->inputRequirements[count++];

            reqcl->clusterDef = reqentry->clusterDef;
            reqcl->rqdOrOpt = reqentry->required;
            reqcl->slotIndex = reqentry->assignedslot;
        }
    }

    pipeline->numInputRequirements = count;

    _rx_rxRadixExchangeSort(pipeline->inputRequirements, count, sizeof(RxPipelineRequiresCluster), 0, 0, 0xFFFFFFFF);
}

static void _MyEnumPipelineClustersCallBack(RxClusterDefinition *clusterdef, RwUInt32 pipelineclusterindex, void *data)
{
    RxPipelineCluster **array = (RxPipelineCluster **)data;
    RxPipelineCluster *pipelineCluster = (RxPipelineCluster *)StalacMiteAlloc(sizeof(RxPipelineCluster));

    if (*array == NULL)
    {
        *array = pipelineCluster;
    }

    pipelineCluster->clusterRef = clusterdef;
    pipelineCluster->creationAttributes = clusterdef->defaultAttributes;
}

static RwUInt32 _ForAllNodesWriteClusterAllocations(RxPipeline *pipeline, RwScopeTrace *stHead)
{
    RwUInt32 numPipelineRequiresClusters;
    RwUInt32 numPipelineClusters;
    RxPipelineCluster *pipelineClusters;
    RxPipelineNode *node;
    RwUInt8 *titeBase, *miteBase;
    RwUInt32 slotsContinueAND;
    RwUInt32 i, j, k;

    numPipelineRequiresClusters = _CountHeadNodeRqdsAndOpts(pipeline);
    numPipelineClusters = _EnumPipelineClusters(stHead, NULL, NULL);

    titeBase = (RwUInt8 *)StalacTiteAlloc(0);

    miteBase = (RwUInt8 *)StalacMiteAlloc(0);

    i = (RwUInt32)(titeBase - miteBase);

    memset(miteBase, 0, i);

    pipeline->embeddedPacket =
        (RxPacket *)StalacMiteAlloc(sizeof(RxPacket) + (pipeline->packetNumClusterSlots - 1) * sizeof(RxCluster));

    pipeline->embeddedPacket->numClusters = (RwUInt16)pipeline->packetNumClusterSlots;
    pipeline->embeddedPacket->pipeline = pipeline;
    pipeline->embeddedPacketState = rxPKST_PACKETLESS;

    pipelineClusters = NULL;
    _EnumPipelineClusters(stHead, _MyEnumPipelineClustersCallBack, &pipelineClusters);

    for (i = 0; i < pipeline->numNodes; i++)
    {
        node = &pipeline->nodes[i];

        if (pipeline->packetNumClusterSlots > 0)
        {
            node->slotClusterRefs =
                (RxPipelineCluster **)StalacMiteAlloc(pipeline->packetNumClusterSlots * sizeof(RxPipelineCluster *));
        }

        node->slotsContinue =
            (RwUInt32 *)StalacMiteAlloc((pipeline->packetNumClusterSlots + 1) * rxSTALACUNIT);

        if (node->nodeDef->io.numClustersOfInterest > 0)
        {
            node->inputToClusterSlot =
                (RwUInt32 *)StalacMiteAlloc(node->nodeDef->io.numClustersOfInterest * rxSTALACUNIT);
        }

        if (node->nodeDef->pipelineNodePrivateDataSize)
        {
            j = (node->nodeDef->pipelineNodePrivateDataSize + rxSTALACMASK) & ~rxSTALACMASK;
            node->privateData = (void *)StalacMiteAlloc(j);
        }

        slotsContinueAND = 0xFFFFFFFF;

        for (j = 0; j < node->topSortData->req->numused; j++)
        {
            RxPipelineCluster *pipelineCluster = NULL;
            RwReqEntry *reqEntry =
                (j < node->topSortData->req->numused) ? &node->topSortData->req->reqentries[j] : NULL;

            for (k = 0; k < numPipelineClusters; k++)
            {
                if (pipelineClusters[k].clusterRef == reqEntry->clusterDef)
                {
                    pipelineCluster = &pipelineClusters[k];
                    break;
                }
            }

            node->slotClusterRefs[reqEntry->assignedslot] = pipelineCluster;

            node->slotsContinue[reqEntry->assignedslot + 1] = reqEntry->outbf;

            slotsContinueAND &= reqEntry->outbf;
        }

        node->slotsContinue[0] = slotsContinueAND;

        for (j = 0; j < node->nodeDef->io.numClustersOfInterest; j++)
        {
            node->inputToClusterSlot[j] = (RwUInt32)-1;
            for (k = 0; k < pipeline->packetNumClusterSlots; k++)
            {
                if ((node->slotClusterRefs[k] != NULL) &&
                    (node->slotClusterRefs[k]->clusterRef == node->nodeDef->io.clustersOfInterest[j].clusterDef))
                {
                    node->inputToClusterSlot[j] = k;
                    break;
                }
            }
        }
    }

    if (numPipelineRequiresClusters > 0)
    {
        pipeline->inputRequirements = (RxPipelineRequiresCluster *)StalacMiteAlloc(numPipelineRequiresClusters *
                                                                                   sizeof(RxPipelineRequiresCluster));
    }

    _WriteHeadNodeRqdsAndOpts2PipelineRequirements(pipeline);

    return 0;
}

/* _AssignClusterSlots is expanded inline here */
RwUInt32 _rxChaseDependencies(RxPipeline *pipeline)
{
    RwScopeTrace *sthead = NULL;
    RwUInt32 result;

    result = _PropagateDependenciesAndKillDeadPaths(pipeline);
    if (result != 0)
    {
        return result;
    }

    result = _ForAllNodeReqsAddOutputClustersAndBuildContinuityBitfields(pipeline);
    if (result != 0)
    {
        return result;
    }

    result = _TraceClusterScopes(pipeline, &sthead);
    if (result != 0)
    {
        return result;
    }

    result = _AssignClusterSlots(pipeline, &sthead);
    if (result != 0)
    {
        return result;
    }

    result = _ForAllNodesWriteClusterAllocations(pipeline, sthead);

    return result;
}
