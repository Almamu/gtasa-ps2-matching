#include <rwcore.h>

#include "../../plcore/baerr.h"
#include "pipelineglobals.h"

enum { rwID_COREPLUGIN = 1 };
#define E_RW_PLUGINNOTINIT 0x80000018u
#define E_RW_NULLP 0x80000016u

extern RwInt32 _rwerror(RwInt32 error, ...);
extern RwError *RwErrorSet(RwError *error);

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
