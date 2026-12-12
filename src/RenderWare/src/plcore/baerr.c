#include <rwplcore.h>

#define RWERRORGLOBAL(var) (RWPLUGINOFFSET(rwErrorGlobals, RwEngineInstance, errorModule.globalsOffset)->var)

extern RwModuleInfo errorModule;

typedef struct rwErrorGlobals { RwError errorCode; } rwErrorGlobals;

enum { E_RW_NOERROR = 0x80000000 };

void *_rwErrorOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    rwErrorGlobals *globals = RWPLUGINOFFSET(rwErrorGlobals, RwEngineInstance, offset);
    errorModule.numInstances++;
    globals->errorCode.errorCode = E_RW_NOERROR;
    errorModule.globalsOffset = offset;
    globals->errorCode.pluginID = 0;

    return instance;
}

void *_rwErrorClose(void *instance, RwInt32 offset, RwInt32 size)
{
    errorModule.numInstances--;

    return instance;
}

/* RwErrorSet is still referenced by its original address. */
RwError *func_003332A0(RwError *code)
{
    /* Keep the first error until RwErrorGet clears it. Core errors set the high bit and use plugin ID 0. */
    if (RWERRORGLOBAL(errorCode.pluginID) == 0)
    {
        if (RWERRORGLOBAL(errorCode.errorCode) == E_RW_NOERROR)
        {
            if (code->errorCode < 0)
            {
                RWERRORGLOBAL(errorCode.pluginID) = 0;
            }
            else
            {
                RWERRORGLOBAL(errorCode.pluginID) = code->pluginID;
            }

            RWERRORGLOBAL(errorCode.errorCode) = code->errorCode;
        }
    }

    return code;
}

RwError *RwErrorGet(RwError *code)
{
    *code = RWERRORGLOBAL(errorCode);

    RWERRORGLOBAL(errorCode.errorCode) = E_RW_NOERROR;
    RWERRORGLOBAL(errorCode.pluginID) = 0;

    return code;
}

/* this build keeps only the code, not its arguments */
/* _rwerror is still referenced by its original address. */
RwInt32 func_003331D8(RwInt32 code, ...)
{
    return code;
}
