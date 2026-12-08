// Partial: declarations are added as decompiled units need them.
#pragma once

#include "AEWeaponAudioEntity.h"
#include "../Core/Physical.h"

class CAEGlobalWeaponAudioEntity : public CAEWeaponAudioEntity
{
    // the PS2's has no m_pGunFirePhysical (ServiceAmbientGunFire's is a static object): CAudioEngine holds the entity
    // itself, 0xa4 bytes (its m_PedlessSpeechAudioEntity is at 0x1a44, 0x581834)
    int8 m_nLastMissileFrequencyIndex;

public:
    // inline as Android's: the original's copies are AudioEngine.cpp's (506c50, 5075b0, among its functions)
    CAEGlobalWeaponAudioEntity() { m_nLastMissileFrequencyIndex = 0; }
    ~CAEGlobalWeaponAudioEntity() {}
    void AddAudioEvent(tAudioEvent AudioEvent, eWeaponType WeaponType, CPhysical *pParentPhysical);
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);
    static void ServiceAmbientGunFire();

private:
    void ProjectileFire(eWeaponType WeaponType, CPhysical *pParentPhysical, tAudioEvent AudioEvent);
    static void PickAmbientGunFire(Int32 &GunShots, eWeaponType &Weapon, Int32 &Delay);
};
