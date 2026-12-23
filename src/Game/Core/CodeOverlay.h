#pragma once

// PS2 only, real names unknown: the PS2 loads some code (the cutscene player's "cutscene.pm", the credits'
// "credits.pm", the front end's...) as overlays at _overlay_load (just past the executable's bss), one at a time.
// LoadCodeOverlay (0x3C6A80) prints "Loading code overlay %s\n" and loads the named one unless it's the one in memory
// (it keeps its name at 0x83D410 and a flag at 0x66C4A0); ForgetCodeOverlay (0x3C6B90) clears both, so that the next
// load reads it again (CCutsceneMgr::DeleteCutsceneData, CClothes' rebuilds and the front end call it once they've
// used the memory)
int LoadCodeOverlay(const char *pName, void *pAddress);
void ForgetCodeOverlay();

extern "C" char _overlay_load[];  // the LCF's (link/SLES_525.41.lcf): where the overlays load
