// Partial: declarations are added as decompiled units need them.
#pragma once

class CEntity;
class CEvent;
class CPed;
class CPedGroup;
class CVector;
class CTask;
template <class T> class SArray;

class CEventGroup
{
public:
    // The DWARF's anonymous enum in CEventGroup (EventGroup.h:23)
    enum
    {
        MAX_NUM_EVENTS = 16,
    };

    CEventGroup(CPed *);
    virtual ~CEventGroup();  // vtable 0
    // after the first virtual function: Metrowerks puts the vtable pointer where the first one is declared, and the
    // PS2's is at 0 (CEventGroup's constructor, 3ed690: sw a1, 4(a0) for m_pPed)
protected:
    CPed *m_pPed;
    int m_iNoOfEvents;
    CEvent *m_events[MAX_NUM_EVENTS];
public:
    CEvent *Add(CEvent &rEvent, const bool bForcePersistence);
    void Remove(CEvent *pEvent);
    bool HasEventOfType(const CEvent *pEvent) const;
    CEvent *GetEventOfType(const int iEventType) const;
    bool HasEvent(const CEvent *pEvent) const;
    void TickEvents();
    void Reorganise();
    void RemoveInvalidEvents(bool bEverythingButScriptEvents);
    CEvent *GetHighestPriorityEvent() const;
    int GetNumEventsInQueue() const { return m_iNoOfEvents; }
    void Flush(const bool bKeepJoinGroupScriptCommands);
    // libGTASA's DWARF declares it (EventGroup.h:45), as Android's EventGroup.h does, and no unit of libGTASA defines
    // it; it pays for the count-fragile units' header moves (PC #3499)
    int CountTasks(SArray<CTask *> &) const;
    int CountEvents() const;
    bool HasScriptCommandOfTaskType(const int iTaskType) const;
    CEvent *GetEvent(int i) { return m_events[i]; }
};

class CEventGlobalGroup : public CEventGroup
{
public:
    virtual ~CEventGlobalGroup();  // vtable 0
    void AddEventsToPed(CPed *pPed);
    void AddEventsToGroup(CPedGroup *pPedGroup);
    float GetSoundLevel(CEntity *pCause, CVector &vecPos);
private:
    CEventGlobalGroup();
    friend CEventGlobalGroup *GetEventGlobalGroup();
};

CEventGlobalGroup *GetEventGlobalGroup();
