#include "Crime.h"
#include "localisation.h"
#include "player.h"
#include "Wanted.h"
#include "World.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Text/text.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84d930-84d9d0, PC #383)
#include "../Vehicles/handlingMgr.h"

#include "../Text/messages.h"

// The numbers left bare in this file (PC #4452), Android's literals too: the immediate detection ranges (60, 30 and 14
// m by crime), and a good citizen's 5000 ms message and 50 points

float CCrime::FindImmediateDetectionRange(eCrimeType CrimeType)
{
    switch (CrimeType)
    {
    case CRIME_DESTROY_HELI:
    case CRIME_DESTROY_PLANE:
    case CRIME_CAUSE_EXPLOSION:
        return 60.0f;
    case CRIME_DESTROY_VEHICLE:
        return 30.0f;
    default:
        return 14.0f;
    }
}

void CCrime::ReportCrime(eCrimeType CrimeType, CEntity *pVictim, CPed *pCommitedby)
{
    bool bPoliceDontCare = false;
    CPlayerPed *pPlayerPed = (CPlayerPed *)pCommitedby;
    // one test on the PS2 (22d1d4), and the cops' wanted levels in two ifs (22d430)
    if (!pCommitedby || (pCommitedby->GetPedType() != PEDTYPE_PLAYER1 && pCommitedby->GetPedType() != PEDTYPE_PLAYER2))
        return;
    if (pVictim && pVictim->GetIsTypePed())
    {
        Int32 PedType = ((CPed *)pVictim)->GetPedType();
        bPoliceDontCare = CPedType::PoliceDontCareAboutCrimesAgainstPedType(PedType);
    }
    if (CrimeType == CRIME_HIT_PED && pVictim->GetIsTypePed() && IsPedPointerValid((CPed *)pVictim) &&
        ((CPlayerPed *)pCommitedby)->GetWantedLevel() == 0 && ((CPed *)pVictim)->m_nPedFlags.bBeingChasedByPolice)
    {
        CPed *pVictimPed = (CPed *)pVictim;
        if (pVictimPed->GetPedState() != PED_DIE && pVictimPed->GetPedState() != PED_DEAD)
        {
            CMessages::AddBigMessage(TheText.Get("GOODBOY"), 5000, 0);
            CWorld::Players[CWorld::PlayerInFocus].Score += 50;
        }
        return;
    }
    if (CrimeType == CRIME_NONE)
        return;
    {
        CVector Temp = pPlayerPed->GetPosition();
        if (FindPlayerPed()->GetPlayerData()->m_Wanted->m_fMultiplier >= 0.0f)
        {
            if (CWanted::WorkOutPolicePresence(pPlayerPed->GetPosition(), FindImmediateDetectionRange(CrimeType)) ||
                ((CrimeType == CRIME_SHOOT_PED || CrimeType == CRIME_SHOOT_COP || CrimeType == CRIME_PED_SET_ON_FIRE ||
                  CrimeType == CRIME_COP_SET_ON_FIRE) &&
                 CLocalisation::GermanGame()))
            {
                FindPlayerPed()->GetPlayerData()->m_Wanted->RegisterCrime_Immediately(CrimeType, Temp, (s_native)pVictim,
                                                                                         bPoliceDontCare);
                FindPlayerPed()->GetPlayerData()->m_Wanted->SetWantedLevelNoDrop(1);
            }
            else
                FindPlayerPed()->GetPlayerData()->m_Wanted->RegisterCrime(CrimeType, Temp, (s_native)pVictim,
                                                                             bPoliceDontCare);
        }
    }
    if (CrimeType == CRIME_HIT_COP)
        FindPlayerPed()->SetWantedLevelNoDrop(1);
    if (CrimeType == CRIME_SHOOT_COP || CrimeType == CRIME_STAB_COP)
        FindPlayerPed()->SetWantedLevelNoDrop(2);
}
