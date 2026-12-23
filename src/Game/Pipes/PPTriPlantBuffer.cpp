#pragma auto_inline on
#include "PC_GrassRenderer.h"

static uint16 m_lastScanCode = 0xFFFF;
// libGTASA's DWARF has it as this file's static (PC_GrassRenderer.cpp:87, no location: mobile never reads it); the
// exe's .data has it right after m_farDist (8d1330) with 0xFFFF, so it's defined here
static uint16 m_currScanCode = 0xFFFF;
static RpAtomic **m_lastPlantModels;

static CPPTriPlantBuffer PPTriPlantBuffer;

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

// the PS2's wrappers for the grass renderer's settings (0x0048C9E0-0x0048CA00), after the buffer's CGrassRenderer
// functions. Names invented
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
