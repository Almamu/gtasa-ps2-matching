#include "bavector.h"

#include <math.h>

RwModuleInfo vectorModule;
#define RWVECTORGLOBAL(var) (RWPLUGINOFFSET(rwVectorGlobals, RwEngineInstance, vectorModule.globalsOffset)->var)

extern RwV3d *VectorMultPoint(RwV3d *, const RwV3d *, const RwMatrix *);
extern RwV3d *VectorMultPoints(RwV3d *, const RwV3d *, RwInt32, const RwMatrix *);
extern RwV3d *VectorMultVector(RwV3d *, const RwV3d *, const RwMatrix *);
extern RwV3d *VectorMultVectors(RwV3d *, const RwV3d *, RwInt32, const RwMatrix *);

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
        multPoints = VectorMultPoints;
    }
    RWVECTORGLOBAL(multPoints) = multPoints;

    if (!multVector)
    {
        multVector = VectorMultVector;
    }
    RWVECTORGLOBAL(multVector) = multVector;

    if (!multVectors)
    {
        multVectors = VectorMultVectors;
    }
    RWVECTORGLOBAL(multVectors) = multVectors;

    return TRUE;
}

/* The dispatch wrappers keep their register saves ahead of the dispatch and restore in save order (0x3390D0):
   the call sits in a do { } while (0) whose loop notes the post-reload scheduler doesn't cross. That's the form of
   RenderWare 3.6's MACRO_START/MACRO_STOP statements; which macro, if any, wrapped the dispatch is unknown.
   TODO(#787): find the original form of the dispatch (this unit is plain -O3 -ffast-math, as _rwV3dNormalize shows) */
RwV3d *RwV3dTransformPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    do
    {
        RWVECTORGLOBAL(multPoint)(pointOut, pointIn, matrix);
    } while (0);

    return pointOut;
}

RwV3d *RwV3dTransformPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    do
    {
        RWVECTORGLOBAL(multPoints)(pointsOut, pointsIn, numPoints, matrix);
    } while (0);

    return pointsOut;
}

RwV3d *RwV3dTransformVector(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix)
{
    do
    {
        RWVECTORGLOBAL(multVector)(vectorOut, vectorIn, matrix);
    } while (0);

    return vectorOut;
}

RwV3d *RwV3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    do
    {
        RWVECTORGLOBAL(multVectors)(vectorsOut, vectorsIn, numPoints, matrix);
    } while (0);

    return vectorsOut;
}

extern RwInt32 _rwerror(RwInt32 value, ...);
extern RwError *RwErrorSet(RwError *error);

enum { rwID_COREPLUGIN = 1, E_RW_ZEROLENGTH = 0x19 };

static inline void SetZeroLengthError(void)
{
    RwError error;
    error.pluginID = rwID_COREPLUGIN;
    error.errorCode = _rwerror(E_RW_ZEROLENGTH);
    RwErrorSet(&error);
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
    const RwReal y = in->y;
    const RwReal x = in->x;

    return sqrtf(x * x + y * y);
}

/* The length starts at 0 and the square root and reciprocal are in a do { } while (0) with their own temporary, as
   a MACRO_START/MACRO_STOP statement would be: the comparison takes its 0.0f from the length's first value, loaded
   ahead of the register saves (0x338F0C), and the loop notes keep the length's loads after them. TODO(#1458): the
   RenderWare 3.6 statement macro this came from (as for _rwV3dNormalize) */
RwReal RwV3dNormalize(RwV3d *out, const RwV3d *in)
{
    RwReal length = 0.0f;
    RwReal recip;

    do
    {
        RwReal len = VectorLength3D(in);

        if (len > 0.0f)
            recip = 1.0f / len;
        else
            recip = len;
        length = len;
    } while (0);
    RwV3dScale(out, in, recip);

    if (length <= 0.0f)
    {
        do
        {
            SetZeroLengthError();
        } while (0);
    }

    return length;
}

RwReal RwV2dNormalize(RwV2d *out, const RwV2d *in)
{
    RwReal length = 0.0f;
    RwReal recip;

    do
    {
        RwReal len = VectorLength2D(in);

        if (len > 0.0f)
            recip = 1.0f / len;
        else
            recip = len;
        length = len;
    } while (0);
    RwV2dScale(out, in, recip);

    if (length <= 0.0f)
        SetZeroLengthError();

    return length;
}

/* The reciprocal is in a do { } while (0), as RwV3dScale (a MACRO_START/MACRO_STOP statement in rwplcore.h) is: the
   loop notes keep the 0.0f next to its comparison (0x3391F4). TODO(#1458): find the RenderWare 3.6 statement macro
   the reciprocal came from (its PS2 inverse square root) and give it to rwplcore.h */
RwReal _rwV3dNormalize(RwV3d *out, const RwV3d *in)
{
    RwReal length;
    RwReal recip;

    length = VectorLength3D(in);
    do
    {
        if (length > 0.0f)
            recip = 1.0f / length;
        else
            recip = length;
    } while (0);
    RwV3dScale(out, in, recip);

    return recip;
}

/* The module's open and close: between _rwV3dNormalize and _rwVectorSetMultFn in the
   original (0x339250), and compiled with the rest of the file's flags (-fstrict-aliasing included) */
void *_rwVectorOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    rwVectorGlobals *globals = RWPLUGINOFFSET(rwVectorGlobals, RwEngineInstance, offset);

    globals->multPoint = VectorMultPoint;
    globals->multPoints = VectorMultPoints;
    globals->multVector = VectorMultVector;
    globals->multVectors = VectorMultVectors;
    vectorModule.numInstances++;
    vectorModule.globalsOffset = offset;
    return instance;
}

void *_rwVectorClose(void *instance, RwInt32 offset, RwInt32 size)
{
    vectorModule.numInstances--;
    return instance;
}
