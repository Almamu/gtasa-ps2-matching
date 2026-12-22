#include "CodeOverlay.h"
#include "Debug.h"
#include "FileMgr.h"
#include "Game/FrontEnd/loadingscreen.h"
#include "Timer.h"
#include "Game/FrontEnd/Frontend.h"
#include "Game/Renderer/Streaming.h"

#include <stdio.h>
#include <string.h>
// PS2 SDK (sifdev.h and eekernel.h).
extern "C" int sceOpen(const char *filename, int flags, ...);
extern "C" int sceClose(int file);
extern "C" int sceRead(int file, void *buffer, int size);
extern "C" int sceLseek(int file, int offset, int mode);
extern "C" void FlushCache(int mode);
static const int SCE_RDONLY = 1;
static const int SCE_SEEK_SET = 0;
static const int SCE_SEEK_END = 2;
static const int INVALIDATE_ICACHE = 2;

typedef void (*OverlayInitializer)();

// The overlay header stores its zero-fill size and initializer range at 0x14–0x1C.
struct CodeOverlayHeader
{
    UInt32 reserved[5];
    UInt32 bssSize;
    OverlayInitializer *initializers;
    OverlayInitializer *initializersEnd;
};

// real names unknown, ours from their use (were D_0083D410, D_0066C4A0): the name of the overlay loaded, which
// LoadCodeOverlay skips loading again, and a flag ForgetCodeOverlay clears with it (nothing else touches it)
char gLoadedCodeOverlayName[32];
bool gbCodeOverlayLoaded;

extern "C" char *strupr(char *pText);  // the SDK libc's (newlib), next to toupper (was func_00553630)
extern "C" void __initialize_cpp_rts_overlay(OverlayInitializer *begin, OverlayInitializer *end,
    void *exceptionsBegin, void *exceptionsEnd);

Int32 ReadCodeOverlay(const char *pName, void *pAddress)
{
    if (CFileMgr::IsDVDDualLayer())
        sprintf(gString, "cdrom1:\\%s", pName);
    else
        sprintf(gString, "cdrom0:\\%s", pName);
    // Uppercase the relative filename after the device prefix (0x003C6954).
    strupr(gString + sizeof("cdrom0:\\") - 1);

    Int32 file = sceOpen(gString, SCE_RDONLY);
    if (file < 0)
    {
        CLoadingScreen::Pause();
        while (file < 0)
        {
            FrontEndMenuManager.MessageScreen("CDERROR", true, false);
            file = sceOpen(gString, SCE_RDONLY);
        }
        CLoadingScreen::Continue();
    }

    Int32 size = sceLseek(file, 0, SCE_SEEK_END);
    sceLseek(file, 0, SCE_SEEK_SET);
    if (size > 0)
    {
        Int32 bytesRead = sceRead(file, pAddress, size);
        if (bytesRead != size)
        {
            CLoadingScreen::Pause();
            while (bytesRead != size)
            {
                FrontEndMenuManager.MessageScreen("CDERROR", true, false);
                bytesRead = sceRead(file, pAddress, size);
            }
            CLoadingScreen::Continue();
        }
    }
    sceClose(file);
    return size;
}

int LoadCodeOverlay(const char *pName, void *pAddress)
{
    if (!strcmp(pName, gLoadedCodeOverlayName))
        return 1;

    if (CStreaming::IsInitialised())
        CStreaming::FlushChannels();

    printf("Loading code overlay %s\n", pName);
    FlushCache(INVALIDATE_ICACHE);
    CTimer::Suspend();
    Int32 size = ReadCodeOverlay(pName, pAddress);
    CodeOverlayHeader *pHeader = static_cast<CodeOverlayHeader *>(pAddress);
    UInt32 bssSize = pHeader->bssSize;
    FlushCache(INVALIDATE_ICACHE);
    if (bssSize)
    {
        pAddress = static_cast<char *>(pAddress) + size;
        memset(pAddress, 0, bssSize);
    }
    __initialize_cpp_rts_overlay(pHeader->initializers, pHeader->initializersEnd, NULL, NULL);
    strcpy(gLoadedCodeOverlayName, pName);
    CTimer::Resume();
    return 1;
}

void ForgetCodeOverlay()
{
    gbCodeOverlayLoaded = false;
    gLoadedCodeOverlayName[0] = '\0';
}
