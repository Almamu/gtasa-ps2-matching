#include <rwplcore.h>

#include <math.h>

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

extern RwModuleInfo vectorModule;
#define RWVECTORGLOBAL(var) (RWPLUGINOFFSET(rwVectorGlobals, RwEngineInstance, vectorModule.globalsOffset)->var)

extern RwV3d *VectorMultPoint(RwV3d *, const RwV3d *, const RwMatrix *);
extern RwV3d *func_00339318(RwV3d *, const RwV3d *, RwInt32, const RwMatrix *);
extern RwV3d *VectorMultVector(RwV3d *, const RwV3d *, const RwMatrix *);
extern RwV3d *func_003395C8(RwV3d *, const RwV3d *, RwInt32, const RwMatrix *);

RwBool _rwVectorSetMultFn(rwVectorMultFn multPoint, rwVectorsMultFn multPoints, rwVectorMultFn multVector,
                          rwVectorsMultFn multVectors)
{
    if (!multPoint)
    {
        multPoint = VectorMultPoint;
    }
    RWVECTORGLOBAL(multPoint) = multPoint;

    if (!multPoints)
    {
        multPoints = func_00339318;
    }
    RWVECTORGLOBAL(multPoints) = multPoints;

    if (!multVector)
    {
        multVector = VectorMultVector;
    }
    RWVECTORGLOBAL(multVector) = multVector;

    if (!multVectors)
    {
        multVectors = func_003395C8;
    }
    RWVECTORGLOBAL(multVectors) = multVectors;

    return TRUE;
}

/* TODO(#787) Confirm this unit's post-register-allocation scheduler setting. */
RwV3d *RwV3dTransformPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    RWVECTORGLOBAL(multPoint)(pointOut, pointIn, matrix);

    return pointOut;
}

RwV3d *RwV3dTransformPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    RWVECTORGLOBAL(multPoints)(pointsOut, pointsIn, numPoints, matrix);

    return pointsOut;
}

RwV3d *RwV3dTransformVector(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix)
{
    RWVECTORGLOBAL(multVector)(vectorOut, vectorIn, matrix);

    return vectorOut;
}

RwV3d *RwV3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    RWVECTORGLOBAL(multVectors)(vectorsOut, vectorsIn, numPoints, matrix);

    return vectorsOut;
}

void *_rwVectorOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    rwVectorGlobals *globals = RWPLUGINOFFSET(rwVectorGlobals, RwEngineInstance, offset);

    globals->multPoint = VectorMultPoint;
    globals->multPoints = func_00339318;
    globals->multVector = VectorMultVector;
    globals->multVectors = func_003395C8;
    vectorModule.numInstances++;
    vectorModule.globalsOffset = offset;
    return instance;
}

void *_rwVectorClose(void *instance, RwInt32 offset, RwInt32 size)
{
    vectorModule.numInstances--;
    return instance;
}

extern RwInt32 func_003331D8(RwInt32 value, ...);
extern RwError *func_003332A0(RwError *error);

enum { rwID_COREPLUGIN = 1, E_RW_ZEROLENGTH = 0x19 };

static inline void SetZeroLengthError(void)
{
    RwError error;
    error.pluginID = rwID_COREPLUGIN;
    error.errorCode = func_003331D8(E_RW_ZEROLENGTH);
    func_003332A0(&error);
}

static inline RwReal VectorLength3D(const RwV3d *in)
{
    return sqrtf(in->x * in->x + in->y * in->y + in->z * in->z);
}

static inline RwReal VectorLength2D(const RwV2d *in)
{
    return sqrtf(in->x * in->x + in->y * in->y);
}

RwReal RwV3dLength(const RwV3d *in)
{
    return sqrtf(in->x * in->x + in->y * in->y + in->z * in->z);
}

RwReal RwV2dLength(const RwV2d *in)
{
    return sqrtf(in->x * in->x + in->y * in->y);
}

RwReal RwV3dNormalize(RwV3d *out, const RwV3d *in)
{
    RwReal length = VectorLength3D(in);
    RwReal scale = length;
    if (length > 0.0f)
        scale = 1.0f / length;
    out->x = in->x * scale;
    out->y = in->y * scale;
    out->z = in->z * scale;
    if (length <= 0.0f)
        SetZeroLengthError();
    return length;
}

RwReal RwV2dNormalize(RwV2d *out, const RwV2d *in)
{
    RwReal length = VectorLength2D(in);
    RwReal scale = length;
    if (length > 0.0f)
        scale = 1.0f / length;
    out->x = in->x * scale;
    out->y = in->y * scale;
    if (length <= 0.0f)
        SetZeroLengthError();
    return length;
}

RwReal _rwV3dNormalize(RwV3d *out, const RwV3d *in)
{
    RwReal length = VectorLength3D(in);
    RwReal scale = length;
    if (length > 0.0f)
        scale = 1.0f / length;
    out->x = in->x * scale;
    out->y = in->y * scale;
    out->z = in->z * scale;
    return scale;
}
