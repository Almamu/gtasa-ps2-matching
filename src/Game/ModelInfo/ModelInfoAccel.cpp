#pragma auto_inline on
#include "ModelInfoAccel.h"
#include "ModelInfo.h"
#include "../Core/FileMgr.h"
#include <string.h>
// the original's file works out Camera.h's constants at startup (84bd10, PC #383)
#include "../Core/Camera.h"

CModelInfoAccelerator::CModelInfoAccelerator()
{
    Init();
}

CModelInfoAccelerator::~CModelInfoAccelerator()
{
}

void CModelInfoAccelerator::Init()
{
    m_nModelInfosAdded = 0;
    m_bFileFound = false;
    m_pArrayModelInfoIds = NULL;
    m_bHasRun = false;
    strcpy(m_FileName, "");
}

void CModelInfoAccelerator::EndOfLoadPhase()
{
    if (!m_bFileFound)
    {
        s_native fd = CFileMgr::OpenFileForWriting(m_FileName);

        if (fd > 0)
        {
            int32 sizeWrite = NUM_MODEL_INFO_IDS * sizeof(uint16);  // libGTASA's DWARF (90, const 41100)
            CFileMgr::Write(fd, (char *)m_pArrayModelInfoIds, sizeWrite);
            CFileMgr::CloseFile(fd);
        }
    }

    FreeModelInfoIds();
}

void CModelInfoAccelerator::AddModelInfoId(uint16 id)
{
    m_pArrayModelInfoIds[m_nModelInfosAdded] = id;
    m_nModelInfosAdded++;
}

uint16 CModelInfoAccelerator::GetNextModelInfoId()
{
    uint16 id = m_pArrayModelInfoIds[m_nModelInfosAdded];
    m_nModelInfosAdded++;
    return id;
}

inline void CModelInfoAccelerator::AllocModelInfoIds()
{
    m_pArrayModelInfoIds = new uint16[NUM_MODEL_INFO_IDS];

    memset(m_pArrayModelInfoIds, 0, NUM_MODEL_INFO_IDS * sizeof(uint16));
}

inline void CModelInfoAccelerator::FreeModelInfoIds()
{
    delete[] m_pArrayModelInfoIds;
    m_pArrayModelInfoIds = NULL;
}

extern CBaseModelInfo *GetAcceleratedModelInfo(CModelInfoAccelerator *accelerator, const char *name, int32 *index);

void CModelInfoAccelerator::GetEntry(CBaseModelInfo **ppModelInfo, int32 *pIndex, char *pName)
{
    if (m_bFileFound)
        *ppModelInfo = GetAcceleratedModelInfo(this, pName, pIndex);
    else
        *ppModelInfo = CModelInfo::GetModelInfo(pName, pIndex);
}

void CModelInfoAccelerator::Begin(char *pFileName)
{
    strcpy(m_FileName, pFileName);
    if (!m_bHasRun)
    {
        s_native fd = CFileMgr::OpenFile(m_FileName, "r");
        m_bFileFound = fd > 0;
        if (m_bFileFound)
        {
            AllocModelInfoIds();
            if (m_bFileFound)
            {
                CFileMgr::Read(fd, (char *)m_pArrayModelInfoIds, NUM_MODEL_INFO_IDS * sizeof(uint16));
                CFileMgr::CloseFile(fd);
            }
        }
    }
}

CModelInfoAccelerator gModelInfoAccelerator;
void CModelInfoAccelerator::End(char *pFileName)
{
    if (!m_bHasRun)
    {
        if (gModelInfoAccelerator.m_bFileFound)
            gModelInfoAccelerator.FreeModelInfoIds();
        m_bHasRun = true;
    }
}
