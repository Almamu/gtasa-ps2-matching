#include "PS2AtomicPipelineBuilder.h"

extern "C" RxPipeline *func_00896860();
extern "C" RwBool func_003C4040(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *func_00896BA0(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(func_00896BA0, func_003C4040)

extern RxPipeline *D_0066C46C;
extern RxPipeline *D_0066C470;

extern "C" RxPipeline *func_00896CB0();
extern "C" RwBool func_0058E050(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *func_00896FE0(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(func_00896FE0, func_0058E050)

extern RxPipeline *D_0066CB90;
extern RxPipeline *D_0066CB94;

extern "C" RxPipeline *func_008970F0();
extern "C" RwBool func_004AD5D0(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *func_008974B0(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(func_008974B0, func_004AD5D0)

extern RxPipeline *D_0066C5C8;
extern RxPipeline *D_0066C5CC;

extern "C" RxPipeline *func_008975C0();
extern "C" RwBool func_0058D470(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *func_00897A70(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(func_00897A70, func_0058D470)

extern RxPipeline *D_0066CB7C;
extern RxPipeline *D_0066CB80;

extern "C" RxPipeline *func_00897B80();
extern "C" RwBool func_004AC9D0(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *func_00898020(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(func_00898020, func_004AC9D0)

extern RxPipeline *D_0066C5BC;
extern RxPipeline *D_0066C5C0;

extern "C" RxPipeline *func_00898130();
extern "C" RwBool func_004B1410(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *func_008985F0(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(func_008985F0, func_004B1410)

extern RxPipeline *D_0066C5DC;
extern RxPipeline *D_0066C5E0;

extern "C" RxPipeline *func_00898700();
extern "C" RwBool func_005A1F40(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *func_00898CE0(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(func_00898CE0, func_005A1F40)

extern RxPipeline *D_0066CC44;
extern RxPipeline *D_0066CC48;

extern RwUInt32 D_0066C47C;
extern RwUInt32 D_0066C480;

static inline RwBool CreateAtomicMaterialPair(RxPipeline *&pMaterialPipeline, RxPipeline *&pAtomicPipeline,
    RxPipeline *(*CreateMaterialPipeline)(), RxPipeline *(*CreateAtomicPipeline)(RxPipeline *))
{
    pMaterialPipeline = CreateMaterialPipeline();
    if (pMaterialPipeline == NULL)
        return FALSE;

    pAtomicPipeline = CreateAtomicPipeline(pMaterialPipeline);
    if (pAtomicPipeline == NULL)
        return FALSE;

    return TRUE;
}

bool InitialiseAtomicMaterialPipelines()
{
    if (!CreateAtomicMaterialPair(D_0066C46C, D_0066C470, func_00896860, func_00896BA0))
        return false;

    if (!CreateAtomicMaterialPair(D_0066CB90, D_0066CB94, func_00896CB0, func_00896FE0))
        return false;

    if (!CreateAtomicMaterialPair(D_0066C5C8, D_0066C5CC, func_008970F0, func_008974B0))
        return false;

    if (!CreateAtomicMaterialPair(D_0066CB7C, D_0066CB80, func_008975C0, func_00897A70))
        return false;

    if (!CreateAtomicMaterialPair(D_0066C5BC, D_0066C5C0, func_00897B80, func_00898020))
        return false;

    if (!CreateAtomicMaterialPair(D_0066C5DC, D_0066C5E0, func_00898130, func_008985F0))
        return false;

    if (!CreateAtomicMaterialPair(D_0066CC44, D_0066CC48, func_00898700, func_00898CE0))
        return false;

    D_0066C480 = 0;
    D_0066C47C = 0;
    return true;
}
