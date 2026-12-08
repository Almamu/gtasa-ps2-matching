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
    // after the first virtual function: Metrowerks puts the vtable pointer where the first one is declared, and the
    // PS2's is at 0 (a derived entity's destructor, 56ce50, stores CAEAudioEntity's vtable at 0 and destroys
    // ScratchSound at 8)
protected:
    CEntity *m_pGameEntity;
    CAESound ScratchSound;
};
