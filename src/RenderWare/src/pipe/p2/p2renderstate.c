#include <rwcore.h>

#include "../../plcore/baerr.h"

#include "pipelineglobals.h"

enum
{
    rwMEMHINTDUR_EVENT = 0x30000,
    rwID_PIPEMODULE = 0x409,
    rwID_COREPLUGIN = 1
};

enum
{
    rxRENDERSTATEFLAG_TEXTUREPERSPECTIVE = 1,
    rxRENDERSTATEFLAG_ZTESTENABLE = 2,
    rxRENDERSTATEFLAG_ZWRITEENABLE = 4,
    rxRENDERSTATEFLAG_VERTEXALPHAENABLE = 8
};

/* Error IDs used by the render state vector routines at 0x003724D8–0x00372A18. */
#define E_RW_NOMEM 0x80000013u
#define E_RW_NULLP 0x80000016u
#define E_RW_PLUGINNOTINIT 0x80000018u
extern RwInt32 _rwerror(RwInt32 error, ...);
extern RwError *RwErrorSet(RwError *error);
extern RxRenderStateVector *RxRenderStateVectorSetDefaultRenderStateVector(RxRenderStateVector *rsvp);
extern RxRenderStateVector *RxRenderStateVectorLoadDriverState(RxRenderStateVector *rsvp);
extern const RxRenderStateVector *RxRenderStateVectorGetDefaultRenderStateVector(void);
extern RxRenderStateVector *RxRenderStateVectorCreate(RwBool current);
extern void RxRenderStateVectorDestroy(RxRenderStateVector *rsvp);

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/pipe/p2/p2renderstate.c#1 $";

/* The pipelines' render state vectors (the SDK's src/pipe/p2/p2renderstate.c, rwcore.lib's p2renderstate.obj, which has
   the game's bytes). Android's p2renderstate.cpp has all five functions; PC's RxRenderStateVectorLoadDriverState reads
   the two address modes on their own when rwRENDERSTATETEXTUREADDRESS fails. ee-gcc writes the ones it could inline
   at the end, in the order declared above (the original's, 0x00372640-0x003729C8) */

RxRenderStateVector *RxRenderStateVectorSetDefaultRenderStateVector(RxRenderStateVector *rsvp)
{
    if (rsvp != NULL)
    {
        if (RWSRCGLOBAL(engineStatus) == rwENGINESTATUSSTARTED)
        {
            *rsvp = RXPIPELINEGLOBAL(defaultRenderState);
        }
        else if (rsvp != &RXPIPELINEGLOBAL(defaultRenderState))
        {
            /* before the engine starts, only the default vector itself can be set (_rxPipelineOpen does) */
            RWERRORCORE((E_RW_PLUGINNOTINIT));
            return NULL;
        }
        else
        {
            const RwRGBA OpaqueWhite = {255, 255, 255, 255};

            rsvp->Flags =
                rxRENDERSTATEFLAG_TEXTUREPERSPECTIVE | rxRENDERSTATEFLAG_ZTESTENABLE | rxRENDERSTATEFLAG_ZWRITEENABLE;
            rsvp->ShadeMode = rwSHADEMODEGOURAUD;
            rsvp->SrcBlend = rwBLENDSRCALPHA;
            rsvp->DestBlend = rwBLENDINVSRCALPHA;
            rsvp->TextureRaster = NULL;
            rsvp->AddressModeU = rwTEXTUREADDRESSWRAP;
            rsvp->AddressModeV = rwTEXTUREADDRESSWRAP;
            rsvp->FilterMode = rwFILTERLINEAR;
            rsvp->BorderColor = OpaqueWhite;
            rsvp->FogType = rwFOGTYPENAFOGTYPE;
            rsvp->FogColor = OpaqueWhite;
        }
    }
    else
    {
        RWERRORCORE((E_RW_NULLP));
        return NULL;
    }

    return rsvp;
}

RxRenderStateVector *RxRenderStateVectorCreate(RwBool current)
{
    RxRenderStateVector *NewVector;

    if (RWSRCGLOBAL(engineStatus) == rwENGINESTATUSSTARTED)
    {
        NewVector = (RxRenderStateVector *)RwMalloc(sizeof(RxRenderStateVector),
                                                    rwMEMHINTDUR_EVENT | rwID_PIPEMODULE);

        if (NewVector != NULL)
        {
            if (current)
            {
                if (!RxRenderStateVectorLoadDriverState(NewVector))
                {
                    /* original bug: NewVector is still returned after this frees it */
                    RxRenderStateVectorDestroy(NewVector);
                }
            }
            else
            {
                *NewVector = RXPIPELINEGLOBAL(defaultRenderState);
            }

            return NewVector;
        }
        else
        {
            RWERRORCORE((E_RW_NOMEM, sizeof(RxRenderStateVector)));
            return NULL;
        }
    }
    else
    {
        RWERRORCORE((E_RW_PLUGINNOTINIT));
        return NULL;
    }
}

RxRenderStateVector *RxRenderStateVectorLoadDriverState(RxRenderStateVector *rsvp)
{
    if (rsvp != NULL)
    {
        RwBool flag;

        rsvp->Flags = 0;

        RwRenderStateGet(rwRENDERSTATETEXTUREPERSPECTIVE, (void *)&flag);
        if (flag)
            rsvp->Flags |= rxRENDERSTATEFLAG_TEXTUREPERSPECTIVE;
        RwRenderStateGet(rwRENDERSTATEZTESTENABLE, (void *)&flag);
        if (flag)
            rsvp->Flags |= rxRENDERSTATEFLAG_ZTESTENABLE;
        RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, (void *)&flag);
        if (flag)
            rsvp->Flags |= rxRENDERSTATEFLAG_ZWRITEENABLE;
        RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)&flag);
        if (flag)
            rsvp->Flags |= rxRENDERSTATEFLAG_VERTEXALPHAENABLE;

        RwRenderStateGet(rwRENDERSTATESHADEMODE, (void *)&rsvp->ShadeMode);
        RwRenderStateGet(rwRENDERSTATESRCBLEND, (void *)&rsvp->SrcBlend);
        RwRenderStateGet(rwRENDERSTATEDESTBLEND, (void *)&rsvp->DestBlend);
        RwRenderStateGet(rwRENDERSTATETEXTURERASTER, (void *)&rsvp->TextureRaster);
        if (RwRenderStateGet(rwRENDERSTATETEXTUREADDRESS, (void *)&rsvp->AddressModeU))
        {
            rsvp->AddressModeV = rsvp->AddressModeU;
        }
        else
        {
            RwRenderStateGet(rwRENDERSTATETEXTUREADDRESSU, (void *)&rsvp->AddressModeU);
            RwRenderStateGet(rwRENDERSTATETEXTUREADDRESSV, (void *)&rsvp->AddressModeV);
        }
        RwRenderStateGet(rwRENDERSTATETEXTUREFILTER, (void *)&rsvp->FilterMode);
        RwRenderStateGet(rwRENDERSTATEBORDERCOLOR, (void *)&rsvp->BorderColor);
        RwRenderStateGet(rwRENDERSTATEFOGTYPE, (void *)&rsvp->FogType);
        RwRenderStateGet(rwRENDERSTATEFOGCOLOR, (void *)&rsvp->FogColor);
    }
    else
    {
        RWERRORCORE((E_RW_NULLP));
        return NULL;
    }

    return rsvp;
}

const RxRenderStateVector *RxRenderStateVectorGetDefaultRenderStateVector(void)
{
    if (RWSRCGLOBAL(engineStatus) == rwENGINESTATUSSTARTED)
    {
        return &RXPIPELINEGLOBAL(defaultRenderState);
    }

    RWERRORCORE((E_RW_PLUGINNOTINIT));
    return NULL;
}

void RxRenderStateVectorDestroy(RxRenderStateVector *rsvp)
{
    if (rsvp != NULL)
    {
        RwFree(rsvp);
    }
    else
    {
        RWERRORCORE((E_RW_NULLP));
    }
}

/* two words at the end of the file's .sdata that nothing refers to: unreferenced small static consts, which ee-gcc
 * keeps (names invented) */
static const RwInt32 renderStateUnused0 = 0;
static const RwInt32 renderStateUnused1 = 0;
