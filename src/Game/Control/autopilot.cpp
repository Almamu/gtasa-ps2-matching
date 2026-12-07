#include "autopilot.h"
#include "curves.h"
#include "pathfind.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
// for LANE_WIDTH, in the place of Android's LANEWIDTH (below)
#include "carctrl.h"

#if defined(GTA_FIXES)
// ModifySpeed's TimeToLeaveLink (#4956): truncated as PC's once in this many milliseconds of the game clock, PC's 25 fps
// frame
#define RAILS_LEAVE_TRUNCATE_MS 40
#endif

// ModifySpeed's lane offsets use carctrl.h's LANE_WIDTH: libGTASA's columns give them a 10-character name (their `*`
// at column 35), the length of LANE_WIDTH, the same 5.4f (was Android's LANEWIDTH)

// As in the original, FindLinkPointer is called again for each OneWayLaneOffset. Unlike Android, each DirXb * 0.01f
// goes through pathfind.h's link-direction macro, whose brackets cl needs (without them it multiplies by the Int8
// before the 0.01f): libGTASA's rows put the whole product at the macro's one column
void CAutoPilot::ModifySpeed(float NewSpeed)
{
    float Interp;
    float OldDirX, OldDirY, NewDirX, NewDirY;

    NewSpeed = MAX(NewSpeed, AUTOPILOT_MIN_SPEED);

    Interp = (float)(CTimer::GetTimeInMilliseconds() - TimeToLeaveLink) / (float)TimeToGetToNextLink;

    ActualSpeed = NewSpeed;

    if (!ThePaths.IsRegionLoaded(OldLink))
        return;
    if (!ThePaths.IsRegionLoaded(NewLink))
        return;

    CCarPathLink *pOldLink = ThePaths.FindLinkPointer(OldLink);
    CCarPathLink *pNewLink = ThePaths.FindLinkPointer(NewLink);

    OldDirX = DIRB_TO_FLT(pOldLink->DirXb) * InvertDirOldLink;
    OldDirY = DIRB_TO_FLT(pOldLink->DirYb) * InvertDirOldLink;
    NewDirX = DIRB_TO_FLT(pNewLink->DirXb) * InvertDirNewLink;
    NewDirY = DIRB_TO_FLT(pNewLink->DirYb) * InvertDirNewLink;

    float OldLaneOffset = LANE_WIDTH * (OldLane + ThePaths.FindLinkPointer(OldLink)->OneWayLaneOffset());
    float NewLaneOffset = LANE_WIDTH * (NewLane + ThePaths.FindLinkPointer(NewLink)->OneWayLaneOffset());

    TimeToGetToNextLink = (1000.0f / ActualSpeed) *
                          CCurves::CalcSpeedScaleFactor(
                              CVector(pOldLink->GetCoorsX() + OldLaneOffset * OldDirY,
                                      pOldLink->GetCoorsY() - OldLaneOffset * OldDirX, 0.0f),
                              CVector(pNewLink->GetCoorsX() + NewLaneOffset * NewDirY,
                                      pNewLink->GetCoorsY() - NewLaneOffset * NewDirX, 0.0f),
                              DIRB_TO_FLT(pOldLink->DirXb) * InvertDirOldLink,
                              DIRB_TO_FLT(pOldLink->DirYb) * InvertDirOldLink,
                              DIRB_TO_FLT(pNewLink->DirXb) * InvertDirNewLink,
                              DIRB_TO_FLT(pNewLink->DirYb) * InvertDirNewLink);

#if defined(GTA_FIXES)
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). TimeToLeaveLink is whole
    // milliseconds and PC truncates the exact time, which puts the car up to a millisecond of its link further on.
    // SlowCarOnRailsDownForTrafficAndLights calls this every frame while an on-rails car speeds up or slows down, so
    // the higher the frame rate the further such a car got ahead of its own speed: speeding up from a stop it covered
    // 5% more ground at 300 fps than at 25 fps and 8-9% more uncapped. The time is rounded to the nearest
    // millisecond instead, and truncated as PC's only on a frame that starts a new RAILS_LEAVE_TRUNCATE_MS of the game
    // clock (PC's 25 fps frame): every frame at 25 fps, so 25 fps is unchanged and other rates get 25 fps's share
    if (CTimer::GetTimeInMilliseconds() / RAILS_LEAVE_TRUNCATE_MS !=
        CTimer::GetPreviousTimeInMilliseconds() / RAILS_LEAVE_TRUNCATE_MS)
        TimeToLeaveLink = CTimer::GetTimeInMilliseconds() - Interp * TimeToGetToNextLink;
    else
        TimeToLeaveLink = CMaths::Floor(CTimer::GetTimeInMilliseconds() - Interp * TimeToGetToNextLink + 0.5f);
#else
    TimeToLeaveLink = CTimer::GetTimeInMilliseconds() - Interp * TimeToGetToNextLink;
#endif
}

void CAutoPilot::RemoveOnePathNode()
{
    Int16 C;

    NumPathNodes--;
    for (C = 0; C < NumPathNodes; C++)
        aPathNodeList[C] = aPathNodeList[C + 1];
}
