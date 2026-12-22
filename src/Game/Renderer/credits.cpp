// FAKEMATCH (PC #4979): TaskAnims.h is read here only for its IL: with Timer.h after tag.h in the one
// precompiled header (PC #4885) this unit's callers of CTimer's inlines would otherwise wait on them to the end of the
// unit
#include "../Task/TaskAnims.h"
#include "credits.h"
#include "../Core/Timer.h"
#include "../Core/CodeOverlay.h"

bool CCredits::bCreditsGoing;
UInt32 CCredits::CreditsStartTime;

// The PS2's (0x322F30) loads the credits' overlay first
void CCredits::Start()
{
    LoadCodeOverlay("credits.pm", _overlay_load);
    bCreditsGoing = true;
    CreditsStartTime = CTimer::GetTimeInMilliseconds();
}

// The PS2's (0x322F70) lets the overlay go
void CCredits::Stop()
{
    bCreditsGoing = false;
    ForgetCodeOverlay();
}
