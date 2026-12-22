#include <new>
#include "ColAccel.h"
#include "../Core/Entity.h"
#include "../Core/Pools.h"
#include "../Core/FileMgr.h"
#include "../Control/pathfind.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (850140-8501e0, PC #383)
#include "../Vehicles/handlingMgr.h"

// Android's definitions in Android's order. The original's .bss (bc4090-bc40bc) is the plain ones reversed,
// m_colBounds to m_iCachingColSize, then m_iCacheState to m_iNumColBounds in definition order. Their `= 0`s stand
// for that: under /Yu, a zero-initialised global comes after the plain ones (docs/symptoms/2026-11-20-1342-*).
// Android's have no initialisers (K, PC #3296).
CColAccel::CacheState CColAccel::m_iCacheState = STATE_NONE;
char *CColAccel::mp_cCacheName = "MODELS\\CINFO.BIN";
CColAccelItem *CColAccel::mp_caccColItems = NULL;
int32 CColAccel::m_iNumColItems = 0;
int32 CColAccel::m_iCachingColSize;
CIplAccelItem *CColAccel::mp_caccIPLItems = NULL;
int32 CColAccel::m_iNumIPLItems = 0;
int32 CColAccel::m_iCachingIPLSize = 20000;  // PC #4452: the IPL cache's starting room, Android's literal
int32 CColAccel::m_iNumSections = 0;
int32 *CColAccel::m_iSectionSize;
IplDef *CColAccel::m_iplDefs;
CColDefAccelItem *CColAccel::m_colBounds;
int32 CColAccel::m_iNumColBounds = 0;

// The PS2's (58c0d0) loads the cache file when there is one and the command line's dontbuildpaths is given, as
// Android's does; otherwise it gets the arrays a cache is saved from ready
void CColAccel::startCache()
{
    m_iCachingColSize = CPools::GetColModelPool().GetSize();

    m_iSectionSize = new int32[MAX_IPL_SECTIONS];
    m_iplDefs = new IplDef[MAX_IPLDEFS];
    m_colBounds = new CColDefAccelItem[MAX_COL_DEFS];

    s_native fd = CFileMgr::OpenFile(mp_cCacheName, "r");
    if (fd <= 0 || !bDontBuildPaths)
    {
        mp_caccColItems = new CColAccelItem[m_iCachingColSize];
        mp_caccIPLItems = new CIplAccelItem[m_iCachingIPLSize];
        m_iCacheState = STATE_SAVING;
        m_iNumIPLItems = 0;
        if (fd > 0)
            CFileMgr::CloseFile(fd);
        return;
    }

    CFileMgr::Read(fd, (char *)&m_iNumColItems, sizeof(int32));
    mp_caccColItems = new CColAccelItem[m_iNumColItems];
    CFileMgr::Read(fd, (char *)mp_caccColItems, m_iNumColItems * sizeof(CColAccelItem));

    CFileMgr::Read(fd, (char *)&m_iNumSections, sizeof(int32));
    CFileMgr::Read(fd, (char *)m_iSectionSize, m_iNumSections * sizeof(int32));

    CFileMgr::Read(fd, (char *)m_iplDefs, MAX_IPLDEFS * sizeof(IplDef));

    CFileMgr::Read(fd, (char *)&m_iNumColBounds, sizeof(int32));
    CFileMgr::Read(fd, (char *)m_colBounds, m_iNumColBounds * sizeof(CColDefAccelItem));

    CFileMgr::Read(fd, (char *)&m_iNumIPLItems, sizeof(int32));
    mp_caccIPLItems = new CIplAccelItem[m_iNumIPLItems];
    CFileMgr::Read(fd, (char *)mp_caccIPLItems, m_iNumIPLItems * sizeof(CIplAccelItem));

    m_iNumSections = 0;
    m_iNumIPLItems = 0;
    m_iNumColBounds = 0;
    CFileMgr::CloseFile(fd);
    m_iCacheState = STATE_LOADING;
}

bool CColAccel::isCacheLoading()
{
    return m_iCacheState == STATE_LOADING;
}

// The PS2's (58c3c0) saves nothing
void CColAccel::endCache()
{
    delete[] mp_caccIPLItems;
    mp_caccIPLItems = NULL;
    delete[] mp_caccColItems;
    mp_caccColItems = NULL;

    delete[] m_iSectionSize;
    m_iSectionSize = NULL;
    delete[] m_iplDefs;
    m_iplDefs = NULL;
    delete[] m_colBounds;
    m_colBounds = NULL;

    m_iCacheState = STATE_NONE;
}

void CColAccel::addCacheCol(int32 iModelIndex, const CColModel &r_colModel)
{
    if (m_iCacheState == STATE_SAVING)
    {
        mp_caccColItems[m_iNumColItems].m_iModelIndex = iModelIndex;
        mp_caccColItems[m_iNumColItems].m_bounds = (CBoundingBox)r_colModel;
        mp_caccColItems[m_iNumColItems].m_level = r_colModel.m_level;
        mp_caccColItems[m_iNumColItems].m_hasCollisionVols = r_colModel.m_hasCollisionVolumes;

        m_iNumColItems++;
    }
}

void CColAccel::cacheLoadCol()
{
    CBaseModelInfo *pModel;

    if (m_iCacheState == STATE_LOADING)
    {
        for (int32 i = 0; i < m_iNumColItems; i++)
        {
            pModel = CModelInfo::GetModelInfo(mp_caccColItems[i].m_iModelIndex);

            CColModel *pColModel = new CColModel;

            *(CBoundingBox *)pColModel = mp_caccColItems[i].m_bounds;
            pColModel->SetLevel(mp_caccColItems[i].m_level);
            pColModel->m_hasCollisionVolumes = mp_caccColItems[i].m_hasCollisionVols;

            pModel->SetColModel(pColModel, true);

            CColStore::IncludeModelIndex(mp_caccColItems[i].m_level, mp_caccColItems[i].m_iModelIndex);
        }
    }
}

void CColAccel::addColDef(ColDef colDef)
{
    m_colBounds[m_iNumColBounds].bb = colDef.bb;
    m_colBounds[m_iNumColBounds].firstModel = colDef.firstModel;
    m_colBounds[m_iNumColBounds].lastModel = colDef.lastModel;
    m_colBounds[m_iNumColBounds].inMemoryAlways = colDef.inMemoryAlways;
    m_colBounds[m_iNumColBounds].interior = colDef.interior;

    m_iNumColBounds++;
}

void CColAccel::getColDef(ColDef &colDef)
{
    CColDefAccelItem ret = m_colBounds[m_iNumColBounds];

    colDef.bb = ret.bb;
    colDef.firstModel = ret.firstModel;
    colDef.lastModel = ret.lastModel;
    colDef.inMemoryAlways = ret.inMemoryAlways;
    colDef.interior = ret.interior;

    m_iNumColBounds++;
}

void CColAccel::setIplDef(int32 index, IplDef rect)
{
    m_iplDefs[index] = rect;
}

IplDef CColAccel::getIplDef(int32 index)
{
    return m_iplDefs[index];
}

void CColAccel::cacheIPLSection(CEntity **ppListIn, int32 iListSize)
{
    if (m_iCacheState == STATE_LOADING)
    {
        for (; m_iNumIPLItems < m_iSectionSize[m_iNumSections]; m_iNumIPLItems++)
        {
            if (mp_caccIPLItems[m_iNumIPLItems].m_iActions & IPLACTION_UNDERWATER)
                ppListIn[mp_caccIPLItems[m_iNumIPLItems].m_iLodIndex]->m_nFlags.bUnderwater = true;

            if (mp_caccIPLItems[m_iNumIPLItems].m_iActions & IPLACTION_IS_LOD)
            {
                CModelInfo::GetModelInfo(mp_caccIPLItems[m_iNumIPLItems].m_iModelIndex)->SetIsLod(true);
            }

            if (mp_caccIPLItems[m_iNumIPLItems].m_iActions & IPLACTION_LOD_DISTANCE)
            {
                CModelInfo::GetModelInfo(mp_caccIPLItems[m_iNumIPLItems].m_iModelIndex)
                    ->SetLodDistance(IPL_LOD_CHILD_DRAW_DISTANCE);
            }

            if (mp_caccIPLItems[m_iNumIPLItems].m_iActions & IPLACTION_SHARE_LOD_COL)
            {
                CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(mp_caccIPLItems[m_iNumIPLItems].m_iModelIndex);
                CBaseModelInfo *pLodModelInfo = CModelInfo::GetModelInfo(mp_caccIPLItems[m_iNumIPLItems].m_iLodModelIndex);

                pLodModelInfo->DeleteCollisionModel();
                pLodModelInfo->SetColModel(&pModelInfo->GetColModel(), false);
            }
        }
        m_iNumSections++;
    }
    // nothing saved here on the PS2 (58c900 returns)
}

// empty on the PS2 (58cb00), which doesn't save the cache
void CColAccel::addIPLEntity(CEntity **ppListIn, int32 iListSize, int32 iEntityIndex)
{
}
