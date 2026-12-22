#include "PlayerRelationships.h"
#include "TaskTypes.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include <stddef.h>
// the original's file works out Camera.h and handlingMgr.h's constants at startup (851cf0-851d90, PC #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

CPlayerRelationshipRecorder *GetPlayerRelationshipRecorder()
{
    static CPlayerRelationshipRecorder *pRecorder;

    if (pRecorder == NULL)
        pRecorder = new CPlayerRelationshipRecorder;

    return pRecorder;
}

CPlayerRelationshipRecorder::CPlayerRelationshipRecorder()
{
    Flush();
}

CPlayerRelationshipRecorder::~CPlayerRelationshipRecorder()
{
    Flush();
}

void CPlayerRelationshipRecorder::Flush()
{
    int i;
    for (i = 0; i < MAX_PLAYER_RELATIONSHIPS; i++)
    {
        m_records[i].m_pPed = NULL;
        m_records[i].m_iType = 0;
    }
}

// RecordRelationshipWithPlayer (476540) has both of these inlined
#pragma auto_inline on
void CPlayerRelationshipRecorder::ClearRelationshipWithPlayer(const CPed *pPed)
{
    int i;
    for (i = 0; i < MAX_PLAYER_RELATIONSHIPS; i++)
    {
        if (m_records[i].m_pPed == pPed)
        {
            m_records[i].m_pPed = NULL;
            m_records[i].m_iType = 0;
            return;
        }
    }
}

void CPlayerRelationshipRecorder::AddRelationship(const CPed *pPed, const int iType)
{
    // the loop RecordRelationshipWithPlayer's inlined copies have (4765c8): the first record's test, then i = MAX
    int i = 0;
    while (i < MAX_PLAYER_RELATIONSHIPS && m_records[i].m_pPed)
    {
        m_records[i].m_pPed = pPed;
        m_records[i].m_iType = iType;
        i = MAX_PLAYER_RELATIONSHIPS;
    }
}
#pragma auto_inline reset

uint8 CPlayerRelationshipRecorder::GetRelationshipWithPlayer(const CPed *pPed) const
{
    uint8 iType = 0;
    int i;

    for (i = 0; i < MAX_PLAYER_RELATIONSHIPS; i++)
    {
        if (m_records[i].m_pPed == pPed)
        {
            iType = m_records[i].m_iType;
            break;
        }
    }

    return iType;
}

void CPlayerRelationshipRecorder::RecordRelationshipWithPlayer(const CPed *pPed)
{
    ClearRelationshipWithPlayer(pPed);

    const CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
    if (pTaskActive == NULL)
        return;

    bool bIsKillPedTask = false;
    bool bIsKillPlayerTask = false;
    CTaskCategories::IsKillPedTask(pTaskActive, bIsKillPedTask, bIsKillPlayerTask);
    if (bIsKillPlayerTask)
    {
        AddRelationship(pPed, PLAYER_RELATIONSHIP_KILL_OR_FOLLOW);
        return;
    }

    bool bIsFollowPedTask = false;
    bool bIsFollowPlayerTask = false;
    CTaskCategories::IsFollowPedTask(pTaskActive, bIsFollowPedTask, bIsFollowPlayerTask);
    if (bIsFollowPlayerTask)
    {
        AddRelationship(pPed, PLAYER_RELATIONSHIP_KILL_OR_FOLLOW);
        return;
    }

    bool bIsFleePedTask = false;
    bool bIsFleePlayerTask = false;
    // the original asks IsKillPedTask again here, not IsFleePedTask
    CTaskCategories::IsKillPedTask(pTaskActive, bIsFleePedTask, bIsFleePlayerTask);
    if (bIsFleePlayerTask)
    {
        AddRelationship(pPed, PLAYER_RELATIONSHIP_FLEE);
        return;  // its branch to the end (4766d8)
    }
}
