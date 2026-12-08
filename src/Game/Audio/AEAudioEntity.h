#pragma once

#include "AESoundManager.h"
#include "../Core/dma.h"

class CAESound;
class CEntity;

class CAEAudioEntity
{
public:
    static signed char *m_pAudioEventVolumes;
    CAEAudioEntity() {}
    ~CAEAudioEntity() {}
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayPosition);  // vtable 0
    // PS2 only, real name unknown (vtable 1; CAEAudioEntity's, 0x581860, does nothing): hands an entity the sound of a
    // virtual channel it's waiting for (CAETwinLoopSoundEntity's 0x56D060, CAEFireAudioEntity's 0x599950)
    virtual void VirtualChannelSoundAllocated(Int16 VirtualChannel, CAESound *pSound);
    // after the first virtual function: Metrowerks puts the vtable pointer where the first one is declared, and the
    // PS2's is at 0 (a derived entity's destructor, 56ce50, stores CAEAudioEntity's vtable at 0 and destroys
    // ScratchSound at 8)
protected:
    CEntity *m_pGameEntity;
    CAESound ScratchSound;
};
