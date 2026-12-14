#include "bamatrix.h"

#define RWMATRIXGLOBAL(var) (RWPLUGINOFFSET(rwMatrixGlobals, RwEngineInstance, matrixModule.globalsOffset)->var)
#define RWMATRIXTOLERANCE (*RWPLUGINOFFSET(RwMatrixTolerance, &((rwMatrixGlobals *)RwEngineInstance)->tolerance, \
                                           matrixModule.globalsOffset))
#define rwMATRIXDEFAULTTOLERANCE 0.01f

enum
{
    rwMATRIXOPTIMIZE_IDENTITY = rwMATRIXINTERNALIDENTITY,
    rwMATRIXALIGNMENT = 16,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwMEMHINTDUR_EVENT = 0x30000
};

extern RwModuleInfo matrixModule;
extern RwInt32 _rwMatrixFreeListBlockSize;
extern RwInt32 _rwMatrixFreeListPreallocBlocks;
extern RwFreeList matrixFreeList;
extern RwFreeList *func_00335D38(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment,
                               RwInt32 numBlocks, RwFreeList *freeList, RwUInt32 hint);
extern RwMatrix *func_00333BC0(RwMatrix *dst, const RwMatrix *src);
extern const RwMatrix *func_00334428(const RwMatrix *matrix, RwV3d *axis, RwReal *angle, RwV3d *center);

RwBool RwEngineSetMatrixTolerances(const RwMatrixTolerance *tolerance);

static void MatrixMultiply(RwMatrix *dstMat, const RwMatrix *matA, const RwMatrix *matB)
{
    dstMat->right.x = ( (matA->right.x * matB->right.x) +
                        (matA->right.y * matB->up.x) +
                        (matA->right.z * matB->at.x) );
    dstMat->right.y = ( (matA->right.x * matB->right.y) +
                        (matA->right.y * matB->up.y) +
                        (matA->right.z * matB->at.y) );
    dstMat->right.z = ( (matA->right.x * matB->right.z) +
                        (matA->right.y * matB->up.z) +
                        (matA->right.z * matB->at.z) );

    dstMat->up.x = ( (matA->up.x * matB->right.x) +
                     (matA->up.y * matB->up.x) +
                     (matA->up.z * matB->at.x) );
    dstMat->up.y = ( (matA->up.x * matB->right.y) +
                     (matA->up.y * matB->up.y) +
                     (matA->up.z * matB->at.y) );
    dstMat->up.z = ( (matA->up.x * matB->right.z) +
                     (matA->up.y * matB->up.z) +
                     (matA->up.z * matB->at.z) );

    dstMat->at.x = ( (matA->at.x * matB->right.x) +
                     (matA->at.y * matB->up.x) +
                     (matA->at.z * matB->at.x) );
    dstMat->at.y = ( (matA->at.x * matB->right.y) +
                     (matA->at.y * matB->up.y) +
                     (matA->at.z * matB->at.y) );
    dstMat->at.z = ( (matA->at.x * matB->right.z) +
                     (matA->at.y * matB->up.z) +
                     (matA->at.z * matB->at.z) );

    dstMat->pos.x = ( (matA->pos.x * matB->right.x) +
                      (matA->pos.y * matB->up.x) +
                      (matA->pos.z * matB->at.x) +
                      matB->pos.x );
    dstMat->pos.y = ( (matA->pos.x * matB->right.y) +
                      (matA->pos.y * matB->up.y) +
                      (matA->pos.z * matB->at.y) +
                      matB->pos.y );
    dstMat->pos.z = ( (matA->pos.x * matB->right.z) +
                      (matA->pos.y * matB->up.z) +
                      (matA->pos.z * matB->at.z) +
                      matB->pos.z );
}

RwBool _rwMatrixSetMultFn(rwMatrixMultFn multMat)
{
    if (!multMat)
    {
        multMat = MatrixMultiply;
    }

    RWMATRIXGLOBAL(multMatrix) = multMat;

    return TRUE;
}

RwBool _rwMatrixSetOptimizations(RwInt32 optimizeFlags)
{
    RWMATRIXGLOBAL(matrixOptimizations) = optimizeFlags;

    return TRUE;
}

RwReal _rwMatrixNormalError(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *x = &matrix->right;
    const RwV3d *y = &matrix->up;
    const RwV3d *z = &matrix->at;
    RwV3d dot;

    dot.x = RwV3dDotProduct(x, x) - ((RwReal)1);
    dot.y = RwV3dDotProduct(y, y) - ((RwReal)1);
    dot.z = RwV3dDotProduct(z, z) - ((RwReal)1);
    result = RwV3dDotProduct(&dot, &dot);

    return result;
}

RwReal _rwMatrixOrthogonalError(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *mx = &matrix->right;
    const RwV3d *my = &matrix->up;
    const RwV3d *mz = &matrix->at;
    RwV3d dot;

    dot.x = RwV3dDotProduct(my, mz);
    dot.y = RwV3dDotProduct(mz, mx);
    dot.z = RwV3dDotProduct(mx, my);
    result = RwV3dDotProduct(&dot, &dot);

    return result;
}

RwReal _rwMatrixIdentityError(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *mx = &matrix->right;
    const RwV3d *my = &matrix->up;
    const RwV3d *mz = &matrix->at;
    const RwV3d *mw = &matrix->pos;
    RwReal error_x;
    RwReal error_y;
    RwReal error_z;
    RwReal error_w;

    /* The three differences from 1 bracketed alike: their bracket nodes put VC6's scheduler region edge where the
     * original's at.x and up.x copies show it (docs/symptoms/2026-11-13-1532-*); bare, those copies come one multiply
     * early. Only the first one moves anything; the y and z ones compile the same either way (#2274) */
    error_x = (mx->x - ((RwReal)1));
    error_x = error_x * error_x + mx->y * mx->y + mx->z * mx->z;

    error_y = (my->y - ((RwReal)1));
    error_y = my->x * my->x + error_y * error_y + my->z * my->z;

    error_z = (mz->z - ((RwReal)1));
    error_z = mz->x * mz->x + mz->y * mz->y + error_z * error_z;

    /* Written out: RwV3dDotProduct(mw, mw) brackets each product, and VC6 schedules those differently from the
       original */
    error_w = mw->x * mw->x + mw->y * mw->y + mw->z * mw->z;

    result = error_x + error_y + error_z + error_w;

    return result;
}

void *_rwMatrixClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWMATRIXGLOBAL(matrixFreeList))
    {
        RwFreeListDestroy(RWMATRIXGLOBAL(matrixFreeList));
        RWMATRIXGLOBAL(matrixFreeList) = NULL;
    }

    matrixModule.numInstances--;

    return instance;
}

void RwMatrixSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwMatrixFreeListBlockSize = blockSize;
    _rwMatrixFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rwMatrixOpen(void *instance, RwInt32 offset, RwInt32 size)
{

    matrixModule.globalsOffset = offset;

    RWMATRIXGLOBAL(matrixFreeList) =
        func_00335D38(sizeof(RwMatrix), _rwMatrixFreeListBlockSize, rwMATRIXALIGNMENT,
                                            _rwMatrixFreeListPreallocBlocks, &matrixFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_MATRIX);
    if (!RWMATRIXGLOBAL(matrixFreeList))
    {
        instance = NULL;
    }
    else
    {
        static const RwMatrixTolerance defaultTolerance = {
            rwMATRIXDEFAULTTOLERANCE, rwMATRIXDEFAULTTOLERANCE, rwMATRIXDEFAULTTOLERANCE
        };
        RwMatrixTolerance tolerance = defaultTolerance;
        RWMATRIXGLOBAL(matrixOptimizations) = rwMATRIXOPTIMIZE_IDENTITY;
        RWMATRIXGLOBAL(multMatrix) = MatrixMultiply;
        RwEngineSetMatrixTolerances(&tolerance);
        matrixModule.numInstances++;
    }

    return instance;
}

RwBool RwEngineGetMatrixTolerances(RwMatrixTolerance *const tolerance)
{
    *tolerance = RWMATRIXTOLERANCE;

    return TRUE;
}

RwBool RwEngineSetMatrixTolerances(const RwMatrixTolerance *const tolerance)
{
    RWMATRIXTOLERANCE = *tolerance;

    return TRUE;
}

RwMatrix *RwMatrixUpdate(RwMatrix *matrix)
{
    rwMatrixSetFlags(matrix, rwMatrixGetFlags(matrix) & ~(rwMATRIXINTERNALIDENTITY | rwMATRIXTYPEORTHONORMAL));

    return matrix;
}

RwBool RwMatrixDestroy(RwMatrix *matrix)
{
    RWSRCGLOBAL(memoryFree)(RWMATRIXGLOBAL(matrixFreeList), matrix);

    return TRUE;
}

RwMatrix *RwMatrixCreate(void)
{
    RwMatrix *matrix;

    matrix = (RwMatrix *)RWSRCGLOBAL(memoryAlloc)(RWMATRIXGLOBAL(matrixFreeList), rwMEMHINTDUR_EVENT | rwID_MATRIX);
    if (matrix)
    {
        rwMatrixSetFlags(matrix, rwMATRIXTYPEORTHONORMAL);
        RwMatrixSetIdentityMacro(matrix);
    }

    return matrix;
}

RwMatrix *RwMatrixOrthoNormalize(RwMatrix *dst, const RwMatrix *src)
{
    return func_00333BC0(dst, src);
}

const RwMatrix *RwMatrixQueryRotate(const RwMatrix *matrix, RwV3d *axis, RwReal *angle, RwV3d *center)
{
    return func_00334428(matrix, axis, angle, center);
}
