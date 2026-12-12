#include "PC_GrassRenderer.h"

#include "../Renderer/PS2Im3D.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (850800-8508a0, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// The file's .bss, from c02db8: the plain globals defined last to first, then the header constants, then
// m_vecCameraPos and PPTriPlantBuffer, dynamically initialised, in the order they're met
CVector CGrassRenderer::m_vecCameraPos;
float CGrassRenderer::m_closeDist = 30.0f * 30.0f;
float CGrassRenderer::m_windBending;
float CGrassRenderer::m_farDist = 60.0f * 60.0f;
// libGTASA's DWARF has it as this file's static (PC_GrassRenderer.cpp:87, no location: mobile never reads it); the
// exe's .data has it right after m_farDist (8d1330) with 0xFFFF, so it's defined here
static uint16 m_currScanCode = 0xFFFF;
static uint16 m_lastScanCode = 0xFFFF;
static RpAtomic **m_lastPlantModels;

static CPPTriPlantBuffer PPTriPlantBuffer;

CGrassRenderer::CGrassRenderer()
{
}

CGrassRenderer::~CGrassRenderer()
{
}

void CGrassRenderer::Shutdown()
{
}

void CGrassRenderer::SetCurrentScanCode(uint16 currScanCode)
{
    m_currScanCode = currScanCode;
}

void CGrassRenderer::AddTriPlant(PPTriPlant *pSrcPlant, uint32 ePlantModelSet)
{
    PPTriPlantBuffer.ChangeCurrentPlantModelsSet(ePlantModelSet);

    PPTriPlant *pDstPlant = PPTriPlantBuffer.GetPPTriPlantPtr(1);

    *pDstPlant = *pSrcPlant;

    PPTriPlantBuffer.IncreaseBufferIndex(ePlantModelSet, 1);
}

void CGrassRenderer::FlushTriPlantBuffer()
{
    PPTriPlantBuffer.Flush();
}

bool8 CGrassRenderer::SetPlantModelsTab(uint32 index, RpAtomic **plantModels)
{
    return PPTriPlantBuffer.SetPlantModelsTab(index, plantModels);
}

RpAtomic **CGrassRenderer::GetPlantModelsTab(uint32 index)
{
    return PPTriPlantBuffer.GetPlantModelsTab(index);
}

void CGrassRenderer::SetGlobalCameraPos(const CVector &camPos)
{
    m_vecCameraPos = camPos;
}

void CGrassRenderer::SetCloseFarAlphaDist(float closeDist, float farDist)
{
    m_closeDist = closeDist * closeDist;
    m_farDist = farDist * farDist;
}

void CGrassRenderer::SetGlobalWindBending(float bending)
{
    m_windBending = bending;
}

void SetPlantCameraPosition(const CVector &camPos)
{
    CGrassRenderer::SetGlobalCameraPos(camPos);
}

// PS2 wrapper for the squared alpha distance limits (0x0048C9F0). Name invented.
void SetPlantAlphaDistances(float closeDist, float farDist)
{
    CGrassRenderer::SetCloseFarAlphaDist(closeDist, farDist);
}

void SetPlantWindBending(float bending)
{
    CGrassRenderer::SetGlobalWindBending(bending);
}

extern RxPipeline *gGrassAtomicPipeline;
// The following draw state names are inferred from the PS2 grass pipeline.
extern RwMatrix *gGrassIdentityMatrix;
extern PPTriPlant *gGrassTriangles;
extern RwInt32 gGrassTextureIndex;
extern RpAtomic **gGrassPlantModels;

RwBool CGrassRenderer::DrawTriPlants(PPTriPlant *triPlants, RwInt32 numTriPlants, RpAtomic **plantModelsTab,
                                     RwMatrix *pLTM)
{
    if (!gGrassIdentityMatrix)
    {
        gGrassIdentityMatrix = RwMatrixCreate();
        RwMatrixSetIdentity(gGrassIdentityMatrix);
    }

    if (!pLTM)
        pLTM = gGrassIdentityMatrix;

    if (triPlants)
    {
        RwBool clip = func_0035AF60();
        gGrassTriangles = triPlants;
        PS2Im3DPool *pool = func_0036A358();
        pool->elements = gGrassTriangles;
        pool->stride = sizeof(PPTriPlant);
        pool->stash.ltm = pLTM;
        pool->stash.flags = 0;
        pool->stash.pipeline = gGrassAtomicPipeline;
        pool->stash.primType = rwPRIMTYPETRILIST;
        pool->stash.indices = NULL;
        pool->numElements = numTriPlants;
        pool->stash.numIndices = numTriPlants;
        pool->stash.numVerts = numTriPlants;
        gGrassPlantModels = plantModelsTab;
        gGrassTextureIndex = 0;
        SetPipelineClippingEnabled(FALSE);
        func_0036B7D8(gGrassAtomicPipeline, &pool->stash, TRUE);
        SetPipelineClippingEnabled(clip);
        return TRUE;
    }
    return FALSE;
}

CPPTriPlantBuffer::CPPTriPlantBuffer()
{
    m_currentIndex = 0;
    SetPlantModelsSet(PPPLANTBUF_MODEL_SET0);
    for (int32 i = 0; i < NUM_PPPLANTBUF_MODEL_SETS; i++)
        m_pPlantModelsTab[i] = NULL;
}

CPPTriPlantBuffer::~CPPTriPlantBuffer()
{
}

void CPPTriPlantBuffer::Flush()
{
    if (m_currentIndex > 0)
    {
        RpAtomic **plantModels;

        switch (m_plantModelsSet)
        {
        case PPPLANTBUF_MODEL_SET0:
            plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET0];
            break;
        case PPPLANTBUF_MODEL_SET1:
            plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET1];
            break;
        case PPPLANTBUF_MODEL_SET2:
            plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET2];
            break;
        case PPPLANTBUF_MODEL_SET3:
            plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET3];
            break;
        default:
            plantModels = NULL;
            break;
        }

        bool modelsChanged = false;
        if (m_lastScanCode != m_currScanCode)
        {
            m_lastScanCode = m_currScanCode;
            modelsChanged = true;
        }

        if (plantModels != m_lastPlantModels)
        {
            m_lastPlantModels = plantModels;
            modelsChanged = true;
        }

        if (modelsChanged)
            CGrassRenderer::DrawTriPlants(m_Buffer, m_currentIndex, plantModels, NULL);
        else
            CGrassRenderer::DrawTriPlants(m_Buffer, m_currentIndex, NULL, NULL);

        m_currentIndex = 0;
    }
}

PPTriPlant *CPPTriPlantBuffer::GetPPTriPlantPtr(int32 amountToAdd)
{
    if (m_currentIndex + amountToAdd > PPTRIPLANT_BUFFER_SIZE)
        Flush();

    return &m_Buffer[m_currentIndex];
}

void CPPTriPlantBuffer::ChangeCurrentPlantModelsSet(int32 newSet)
{
    if (GetPlantModelsSet() != newSet)
    {
        Flush();
        SetPlantModelsSet(newSet);
    }
}

void CPPTriPlantBuffer::IncreaseBufferIndex(int32 pipeMode, int32 amount)
{
    if (GetPlantModelsSet() != pipeMode)
        return;

    m_currentIndex += amount;
    if (m_currentIndex >= PPTRIPLANT_BUFFER_SIZE)
        Flush();
}

bool8 CPPTriPlantBuffer::SetPlantModelsTab(uint32 index, RpAtomic **pPlantModels)
{
    if (index >= NUM_PPPLANTBUF_MODEL_SETS)
        return false;

    m_pPlantModelsTab[index] = pPlantModels;
    return true;
}

RpAtomic **CPPTriPlantBuffer::GetPlantModelsTab(uint32 index)
{
    if (index >= NUM_PPPLANTBUF_MODEL_SETS)
        return NULL;

    RpAtomic **plantModels = m_pPlantModelsTab[index];
    return plantModels;
}
