#include <rwcore.h>
#include <rpworld.h>

typedef struct RxPipelineGlobals
{
    RwUInt8 coreFields[0x3C]; /* Pipeline core fields precede the world defaults. */
    RxPipeline *currentAtomicPipeline;
    RxPipeline *currentWorldSectorPipeline;
    RxPipeline *currentMaterialPipeline;
    RxPipeline *genericAtomicPipeline;
    RxPipeline *genericWorldSectorPipeline;
    RxPipeline *genericMaterialPipeline;
    RxPipeline *platformAtomicPipeline;
    RxPipeline *platformWorldSectorPipeline;
    RxPipeline *platformMaterialPipeline;
} RxPipelineGlobals;

extern RwInt32 D_0066C370;
extern void func_0038DD38(void);
extern void func_00397160(void);
extern void func_00397140(void);
extern void func_00397120(void);
extern RwBool func_00396FA0(void);
extern RwBool func_003970A0(void);
extern RwBool func_00397020(void);
extern RwBool func_0038DBC8(void);

#define RXPIPELINEGLOBAL(var) (RWPLUGINOFFSET(RxPipelineGlobals, RwEngineInstance, D_0066C370)->var)

RxPipeline *RpWorldSetDefaultSectorPipeline(RxPipeline *pipeline)
{
    if (!pipeline)
    {
        pipeline = RXPIPELINEGLOBAL(platformWorldSectorPipeline);
    }
    RXPIPELINEGLOBAL(currentWorldSectorPipeline) = pipeline;
    return pipeline;
}

RxPipeline *RpAtomicSetDefaultPipeline(RxPipeline *pipeline)
{
    if (!pipeline)
    {
        pipeline = RXPIPELINEGLOBAL(platformAtomicPipeline);
    }
    RXPIPELINEGLOBAL(currentAtomicPipeline) = pipeline;
    return pipeline;
}

RxPipeline *RpMaterialSetDefaultPipeline(RxPipeline *pipeline)
{
    if (!pipeline)
    {
        pipeline = RXPIPELINEGLOBAL(platformMaterialPipeline);
    }
    RXPIPELINEGLOBAL(currentMaterialPipeline) = pipeline;
    return pipeline;
}

inline void _rpWorldPipelineClose(void)
{
    func_0038DD38();
    func_00397160();
    func_00397140();
    func_00397120();
}


RwBool _rpWorldPipelineOpen(void)
{
    RwBool success;

    RXPIPELINEGLOBAL(currentAtomicPipeline) = NULL;
    RXPIPELINEGLOBAL(currentWorldSectorPipeline) = NULL;
    RXPIPELINEGLOBAL(currentMaterialPipeline) = NULL;
    RXPIPELINEGLOBAL(genericAtomicPipeline) = NULL;
    RXPIPELINEGLOBAL(genericWorldSectorPipeline) = NULL;
    RXPIPELINEGLOBAL(genericMaterialPipeline) = NULL;
    RXPIPELINEGLOBAL(platformAtomicPipeline) = NULL;
    RXPIPELINEGLOBAL(platformWorldSectorPipeline) = NULL;
    RXPIPELINEGLOBAL(platformMaterialPipeline) = NULL;

    success = func_00396FA0();
    if (success)
    {
        success = func_003970A0();
    }
    if (success)
    {
        success = func_00397020();
    }
    if (success)
    {
        success = func_0038DBC8();
    }

    if (success)
    {
        return TRUE;
    }

    _rpWorldPipelineClose();
    return FALSE;
}

RwBool _rpWorldPipeAttach(void)
{
    return TRUE;
}
