#ifndef RW_BAVECTOR_H
#define RW_BAVECTOR_H

#include <rwcore.h>

typedef RwV3d *(*rwVectorMultFn)(RwV3d *, const RwV3d *, const RwMatrix *);
typedef RwV3d *(*rwVectorsMultFn)(RwV3d *, const RwV3d *, RwInt32, const RwMatrix *);

typedef struct rwVectorGlobals
{
    void *SqrtTab;
    void *InvSqrtTab;
    rwVectorMultFn multPoint;
    rwVectorsMultFn multPoints;
    rwVectorMultFn multVector;
    rwVectorsMultFn multVectors;
} rwVectorGlobals;

/* functions (defined in bavector.c) */
RwBool _rwVectorSetMultFn(rwVectorMultFn multPoint, rwVectorsMultFn multPoints, rwVectorMultFn multVector,
                          rwVectorsMultFn multVectors);

void *_rwVectorClose(void *instance, RwInt32 offset, RwInt32 size);

void *_rwVectorOpen(void *instance, RwInt32 offset, RwInt32 size);

#endif /* RW_BAVECTOR_H */
