#pragma auto_inline on  // the PS2's file was compiled with auto-inlining (CEntryInfoList::Flush)
#include "EntryInfoNode.h"
#include "EntryInfoList.h"
#include "Pools.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84dc30-84dcd0, PC #383)
#include "Camera.h"
#include "../Vehicles/handlingMgr.h"

void *CEntryInfoNode::operator new(size_t nSize)
{
    return CPools::GetEntryInfoNodePool().New();
}

void CEntryInfoNode::operator delete(void *pVoid)
{
    CPools::GetEntryInfoNodePool().Delete((CEntryInfoNode *)pVoid);
}

void CEntryInfoList::Flush()
{
    CEntryInfoNode *pNode = m_pHead;
    while (pNode)
    {
        CEntryInfoNode *pOldNode = pNode;
        pNode = pNode->GetNextPtr();
        pOldNode->Remove(*this);
        delete pOldNode;
    }
}
