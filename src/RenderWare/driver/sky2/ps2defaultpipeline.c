#include "../../src/pipe/p2/pipelineglobals.h"

enum
{
    rwID_WORLDPLUGIN = 2,
    E_RW_DEFAULTPIPELINECREATION = 0x80000006
};

extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);

#define _rwerror func_003331D8
#define RwErrorSet func_003332A0

#define RWERROR(ecode) \
    do \
    { \
        RwError _rwErrorCode; \
        _rwErrorCode.pluginID = rwID_WORLDPLUGIN; \
        _rwErrorCode.errorCode = _rwerror ecode; \
        RwErrorSet(&_rwErrorCode); \
    } while (0)

/* the game's own PS2All pipelines, by ID (0x1001 material, 0x1002 atomic, 0x1003 sector) */
extern RxPipeline *GetPS2Pipeline(RwUInt32 pipelineId);

extern RxPipeline *RpMaterialSetDefaultPipeline(RxPipeline *pipeline);
extern RxPipeline *RpAtomicSetDefaultPipeline(RxPipeline *pipeline);
extern RxPipeline *RpWorldSetDefaultSectorPipeline(RxPipeline *pipeline);

/* These Sky platform-default getters have inferred names (0x00396F58 to 0x00396F88). */
RxPipeline *SkyGetPlatformMaterialPipeline(void)
{
    return RXPIPELINEGLOBAL(platformMaterialPipeline);
}

RxPipeline *SkyGetPlatformAtomicPipeline(void)
{
    return RXPIPELINEGLOBAL(platformAtomicPipeline);
}

RxPipeline *SkyGetPlatformSectorPipeline(void)
{
    return RXPIPELINEGLOBAL(platformWorldSectorPipeline);
}

/* The three creators compile to the game's bytes, but aren't recorded as matched: tools/auto-match.py can't place a
   string literal EE GCC puts in the plain .rodata section (their error messages), TODO(#1425) */
RwBool _rpCreatePlatformMaterialPipelines(void)
{
    RxPipeline *pipe;

    pipe = GetPS2Pipeline(0x1001);
    RXPIPELINEGLOBAL(platformMaterialPipeline) = pipe;

    if (pipe)
    {
        RpMaterialSetDefaultPipeline(pipe);
        return TRUE;
    }

    RpMaterialSetDefaultPipeline(NULL);
    RWERROR((E_RW_DEFAULTPIPELINECREATION, "PS2 material pipes"));
    return TRUE;
}

RwBool _rpCreatePlatformWorldSectorPipelines(void)
{
    RxPipeline *pipe;

    pipe = GetPS2Pipeline(0x1003);
    RXPIPELINEGLOBAL(platformWorldSectorPipeline) = pipe;

    if (pipe)
    {
        RpWorldSetDefaultSectorPipeline(pipe);
        return TRUE;
    }

    RpWorldSetDefaultSectorPipeline(NULL);
    RWERROR((E_RW_DEFAULTPIPELINECREATION, "PS2 sector pipes"));
    return TRUE;
}

/* "stomic": the game's spelling */
RwBool _rpCreatePlatformAtomicPipelines(void)
{
    RxPipeline *pipe;

    pipe = GetPS2Pipeline(0x1002);
    RXPIPELINEGLOBAL(platformAtomicPipeline) = pipe;

    if (pipe)
    {
        RpAtomicSetDefaultPipeline(pipe);
        return TRUE;
    }

    RpAtomicSetDefaultPipeline(NULL);
    RWERROR((E_RW_DEFAULTPIPELINECREATION, "PS2 stomic pipes"));
    return TRUE;
}

void _rpDestroyPlatformMaterialPipelines(void)
{
    RpMaterialSetDefaultPipeline(NULL);
}

void _rpDestroyPlatformAtomicPipelines(void)
{
    RpAtomicSetDefaultPipeline(NULL);
}

void _rpDestroyPlatformWorldSectorPipelines(void)
{
    RpWorldSetDefaultSectorPipeline(NULL);
}
