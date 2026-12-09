#include "EventSources.h"
#include "Events.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"

// Who the event's source is to the ped it acts on: a ped threatening it, a friendly ped, any other player
// (IsPlayer's 1 is EVENT_SOURCE_PLAYER), or EVENT_SOURCE_UNDEFINED for any other ped or no ped at all
int CEventSource::ComputeEventSourceType(const CEvent &event, const CPed &pedActedOnByEvent)
{
    int iSourceType = EVENT_SOURCE_UNDEFINED;

    const CEntity *pEntityCreatedEvent = event.GetSourceEntity();
    // PS2: the null test is an if of its own, and the chain ends in an else: both stores of 0 go, their jumps stay
    // (0x4CE2B8, 0x4CE330)
    if (pEntityCreatedEvent == NULL)
        iSourceType = EVENT_SOURCE_UNDEFINED;
    else if (pEntityCreatedEvent->GetType() == ENTITY_TYPE_PED)
    {
        const CPed *pPedCreatedEvent = (const CPed *)pEntityCreatedEvent;

        const CPedIntelligence *pPedIntelligence = pedActedOnByEvent.GetPedIntelligence();

        if (pPedIntelligence->IsThreatenedBy(*pPedCreatedEvent))
            iSourceType = EVENT_SOURCE_THREAT;
        else if (pPedIntelligence->IsFriendlyWith(*pPedCreatedEvent))
            iSourceType = EVENT_SOURCE_FRIEND;
        else if (pPedCreatedEvent->IsPlayer())
            iSourceType = EVENT_SOURCE_PLAYER;
        else
            iSourceType = EVENT_SOURCE_UNDEFINED;
    }
    return iSourceType;
}
