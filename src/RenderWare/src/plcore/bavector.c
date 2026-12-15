#include "bavector.h"

#include <math.h>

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

/* The dispatch wrappers keep their register saves ahead of the dispatch and restore in save order (0x3390D0):
   the call sits in a do { } while (0) whose loop notes the post-reload scheduler doesn't cross. That's the form of
   RenderWare 3.6's MACRO_START/MACRO_STOP statements; which macro, if any, wrapped the dispatch is unknown.
   TODO(#787): find the original form of the dispatch (this unit is plain -O2 -ffast-math, as _rwV3dNormalize shows) */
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
    const RwReal y = in->y;
    const RwReal x = in->x;

    return sqrtf(x * x + y * y);
}

/* Not matched yet (#799): the retail code loads the first comparison's 0.0f ahead of the register saves (0x338F0C)
   and keeps the length's loads after them; this form gets everything else. RwV3dScale and RWERROR are RenderWare
   3.6 MACRO_START/MACRO_STOP statements (see _rwV3dNormalize) */
RwReal RwV3dNormalize(RwV3d *out, const RwV3d *in)
{
    RwReal length;
    RwReal recip;

    length = VectorLength3D(in);
    if (length > 0.0f)
        recip = 1.0f / length;
    else
        recip = length;
    do
    {
        out->x = in->x * recip;
        out->y = in->y * recip;
        out->z = in->z * recip;
    } while (0);

    if (length <= 0.0f)
    {
        do
        {
            SetZeroLengthError();
        } while (0);
    }

    return length;
}

/* Not matched yet (#799), like RwV3dNormalize: its 0.0f is loaded ahead of the register saves (0x339024) */
RwReal RwV2dNormalize(RwV2d *out, const RwV2d *in)
{
    RwReal length;
    RwReal recip;

    length = VectorLength2D(in);
    do
    {
        if (length > 0.0f)
            recip = 1.0f / length;
        else
            recip = length;
    } while (0);
    do
    {
        out->x = in->x * recip;
        out->y = in->y * recip;
    } while (0);

    if (length <= 0.0f)
        SetZeroLengthError();

    return length;
}

/* RenderWare 3.6's reciprocal and RwV3dScale are MACRO_START/MACRO_STOP statements (do { } while (0)); their loop
   notes keep the 0.0f next to its comparison (0x3391F4). TODO(#1428): give rwplcore.h's statement macros
   RenderWare's MACRO_START/MACRO_STOP form */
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
    do
    {
        out->x = in->x * recip;
        out->y = in->y * recip;
        out->z = in->z * recip;
    } while (0);

    return recip;
}
