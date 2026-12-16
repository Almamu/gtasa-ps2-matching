#include <math.h>

#include <rwcore.h>
#include <rpworld.h>
#include <rphanim.h>

/* The file's RCS id (the exe has no copy of this one: its only stdkey.c id, //RenderWare/dev/...#27 at 0x652098, is uvanim's) */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/plugin/hanim/stdkey.c#1 $";

/* The standard key frame scheme of the animation plugin: the callbacks RtAnim calls through the interpolation scheme
   HAnimOpen registers. Built with -ffast-math, which makes rwSqrtMacro's sqrtf the bare sqrt.s. */

/* how close to 1 the rotations' cosine may come before the slerp falls back to a lerp */
#define rpHANIMSLERPEPSILON ((RwReal)0.001) /* real name unknown */

/* the translations' lerp */
#define RpV3dInterpolate(o, a, s, b) \
    MACRO_START \
    { \
        (o)->x = (((a)->x) + ((s)) * (((b)->x) - ((a)->x))); \
        (o)->y = (((a)->y) + ((s)) * (((b)->y) - ((a)->y))); \
        (o)->z = (((a)->z) + ((s)) * (((b)->z) - ((a)->z))); \
    } \
    MACRO_STOP

/* RpHAnimKeyFrameAdd's body: a statement macro of its own (its do-while's loop notes keep ee-gcc's first scheduling
   pass from moving loads across it, which the game's register choice at 0x39c980 shows) */
#define RpHAnimKeyFrameAddMacro(_pOut, _pIn1, _pIn2) \
    MACRO_START \
    { \
        RtQuatMultiplyMacro(&(_pOut)->q, &(_pIn1)->q, &(_pIn2)->q); \
        RwV3dAdd(&(_pOut)->t, &(_pIn1)->t, &(_pIn2)->t); \
    } \
    MACRO_STOP

void RpHAnimKeyFrameApply(void *pMatrix, void *pVoidIFrame)
{
    RpHAnimKeyFrameToMatrixMacro((RwMatrix *)pMatrix, pVoidIFrame);
}

void RpHAnimKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData)
{
    RpHAnimInterpFrame *pOut = (RpHAnimInterpFrame *)pVoidOut;
    RpHAnimKeyFrame *pIn1 = (RpHAnimKeyFrame *)pVoidIn1;
    RpHAnimKeyFrame *pIn2 = (RpHAnimKeyFrame *)pVoidIn2;
    RwReal fAlpha;
    RwReal fBeta;
    RwReal fCosTheta = RtQuatDot(&pIn1->q, &pIn2->q);
    RwBool bObtuseTheta;
    RwBool bNearlyZeroTheta;

    fAlpha = ((time - pIn1->time) / (pIn2->time - pIn1->time));

    RpV3dInterpolate(&pOut->t, &pIn1->t, fAlpha, &pIn2->t);

    bObtuseTheta = (fCosTheta < ((RwReal)0));

    if (bObtuseTheta)
    {
        fCosTheta = -fCosTheta;
        RwV3dNegate(&pIn2->q.imag, &pIn2->q.imag);
        pIn2->q.real = -pIn2->q.real;
    }

    fBeta = ((RwReal)1) - fAlpha;

    bNearlyZeroTheta = (fCosTheta >= (((RwReal)1) - rpHANIMSLERPEPSILON));

    if (!bNearlyZeroTheta)
    {
        RwReal fTheta;
        RwReal fCosecTheta;

        RwIEEEACosfMacro(fTheta, fCosTheta);
        RwSinMinusPiToPiMacro(fCosecTheta, fTheta);
        fCosecTheta = ((RwReal)1) / fCosecTheta;

        fBeta *= fTheta;
        RwSinMinusPiToPiMacro(fBeta, fBeta);
        fBeta *= fCosecTheta;

        fAlpha *= fTheta;
        RwSinMinusPiToPiMacro(fAlpha, fAlpha);
        fAlpha *= fCosecTheta;
    }

    pOut->q.imag.x = fBeta * pIn1->q.imag.x + fAlpha * pIn2->q.imag.x;
    pOut->q.imag.y = fBeta * pIn1->q.imag.y + fAlpha * pIn2->q.imag.y;
    pOut->q.imag.z = fBeta * pIn1->q.imag.z + fAlpha * pIn2->q.imag.z;
    pOut->q.real = fBeta * pIn1->q.real + fAlpha * pIn2->q.real;
}

void RpHAnimKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha)
{
    RpHAnimInterpFrame *pOut = (RpHAnimInterpFrame *)pVoidOut;
    RpHAnimInterpFrame *pIn1 = (RpHAnimInterpFrame *)pVoidIn1;
    RpHAnimInterpFrame *pIn2 = (RpHAnimInterpFrame *)pVoidIn2;
    RwReal fBeta;
    RwReal fCosTheta = RtQuatDot(&pIn1->q, &pIn2->q);
    RwBool bObtuseTheta;
    RwBool bNearlyZeroTheta;

    RpV3dInterpolate(&pOut->t, &pIn1->t, fAlpha, &pIn2->t);

    bObtuseTheta = (fCosTheta < ((RwReal)0));

    if (bObtuseTheta)
    {
        fCosTheta = -fCosTheta;
        RwV3dNegate(&pIn2->q.imag, &pIn2->q.imag);
        pIn2->q.real = -pIn2->q.real;
    }

    fBeta = ((RwReal)1) - fAlpha;

    bNearlyZeroTheta = (fCosTheta >= (((RwReal)1) - rpHANIMSLERPEPSILON));

    if (!bNearlyZeroTheta)
    {
        RwReal fTheta;
        RwReal fCosecTheta;

        RwIEEEACosfMacro(fTheta, fCosTheta);
        RwSinMinusPiToPiMacro(fCosecTheta, fTheta);
        fCosecTheta = ((RwReal)1) / fCosecTheta;

        fBeta *= fTheta;
        RwSinMinusPiToPiMacro(fBeta, fBeta);
        fBeta *= fCosecTheta;

        fAlpha *= fTheta;
        RwSinMinusPiToPiMacro(fAlpha, fAlpha);
        fAlpha *= fCosecTheta;
    }

    pOut->q.imag.x = fBeta * pIn1->q.imag.x + fAlpha * pIn2->q.imag.x;
    pOut->q.imag.y = fBeta * pIn1->q.imag.y + fAlpha * pIn2->q.imag.y;
    pOut->q.imag.z = fBeta * pIn1->q.imag.z + fAlpha * pIn2->q.imag.z;
    pOut->q.real = fBeta * pIn1->q.real + fAlpha * pIn2->q.real;
}

void RpHAnimKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart)
{
    RpHAnimKeyFrame *pAnimFrame = (RpHAnimKeyFrame *)pVoidFrame;
    RpHAnimKeyFrame *pStartFrame = (RpHAnimKeyFrame *)pVoidStart;
    RtQuat qInverse, qFrame;

    RtQuatReciprocalMacro(&qInverse, &pStartFrame->q);

    qFrame = pAnimFrame->q;
    RtQuatMultiplyMacro(&pAnimFrame->q, &qInverse, &qFrame);

    RwV3dSub(&pAnimFrame->t, &pAnimFrame->t, &pStartFrame->t);
}

void RpHAnimKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2)
{
    RpHAnimInterpFrame *pOut = (RpHAnimInterpFrame *)pVoidOut;
    RpHAnimInterpFrame *pIn1 = (RpHAnimInterpFrame *)pVoidIn1;
    RpHAnimInterpFrame *pIn2 = (RpHAnimInterpFrame *)pVoidIn2;

    RpHAnimKeyFrameAddMacro(pOut, pIn1, pIn2);
}
