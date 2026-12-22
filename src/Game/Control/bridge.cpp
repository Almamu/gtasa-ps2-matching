#include "bridge.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (8496e0-849780, PC #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// Android's (bridge.cpp:4-13): nothing on PC reads them, and the original's .bss keeps them ahead of the file's
// constants (969018-969040)
UInt32 CBridge::TimeOfBridgeBecomingOperational;
Int32 CBridge::State;
Int32 CBridge::OldState;
float CBridge::OldLift;
CEntity *CBridge::pLiftPart;
CEntity *CBridge::pLiftRoad;
CEntity *CBridge::pWeight;
float CBridge::DefaultZLiftPart;
float CBridge::DefaultZLiftRoad;
float CBridge::DefaultZLiftWeight;

// The PS2 bridge lifecycle and its two queries are stubs (0x00322850–0x00322888).
void CBridge::Init()
{
}

void CBridge::Update()
{
}

bool CBridge::ShouldLightsBeFlashing()
{
    return false;
}

void CBridge::FindBridgeEntities()
{
}

bool CBridge::ThisIsABridgeObjectMovingUp(UInt32 MI)
{
    return false;
}
