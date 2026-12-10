// The PS2's power-off handling (0x584C00-0x584D20), as Sony's samples have it: the console's reset button (held) or
// power button calls libcdvd's power-off callback, which wakes a thread that turns off the expansion bay's device
// (dev9) and then the console. File and function names are the samples' (invented here); the game's start-up
// (0x245820) runs PreparePowerOff after the IOP modules are loaded

// libkernl's, libcdvd's and the IOP file system's (eekernel.h, libcdvd.h, sifdev.h)
struct SemaParam
{
    int currentCount;
    int maxCount;
    int initCount;
    int numWaitThreads;
    unsigned int attr;
    unsigned int option;
};
struct ThreadParam
{
    int status;
    void (*entry)(void *);
    void *stack;
    int stackSize;
    void *gpReg;
    int initPriority;
    int currentPriority;
    unsigned int attr;
    unsigned int option;
    int waitType;
    int waitId;
    int wakeupCount;
};
extern "C" int CreateSema(struct SemaParam *);
extern "C" int WaitSema(int);
extern "C" int iSignalSema(int);
extern "C" int CreateThread(struct ThreadParam *);
extern "C" int StartThread(int, void *arg);
extern "C" int GetThreadId(void);
extern "C" int ChangeThreadPriority(int, int);
extern "C" int sceDevctl(const char *name, int cmd, const void *arg, unsigned int arglen, void *buf,
                         unsigned int buflen);
extern "C" int sceCdPowerOff(int *result);
extern "C" void *sceCdPOffCallback(void (*func)(void *), void *addr);

#define DDIOC_OFF 0x4402  // dev9's power-off devctl (SDK's dev9 header)
#define POWER_OFF_STACK_SIZE 0x800  // name invented

// 0x88C870 (name invented): the power-off thread's stack
static unsigned char PowerOffThreadStack[POWER_OFF_STACK_SIZE];

// 0x584C00: waits for the callback, then powers off dev9 and the console
static void PowerOffThread(void *pSema)
{
    int Result;

    while (true)
    {
        WaitSema((int)pSema);
        while (sceDevctl("dev9x:", DDIOC_OFF, 0, 0, 0, 0) < 0)
            ;
        while (!sceCdPowerOff(&Result) || Result)
            ;
    }
}

// 0x584C70: libcdvd's power-off callback, in its interrupt handler
static void PowerOffHandler(void *pSema)
{
    iSignalSema((int)pSema);
}

// 0x584C80: the semaphore and the thread (at the highest priority but this one, which drops to 2)
void PreparePowerOff()
{
    struct ThreadParam thread;
    struct SemaParam sema;
    int SemaId;

    sema.maxCount = 1;
    sema.initCount = 0;
    sema.option = 0;
    SemaId = CreateSema(&sema);

    ChangeThreadPriority(GetThreadId(), 2);

    thread.stackSize = POWER_OFF_STACK_SIZE;
    thread.gpReg = 0;
    thread.entry = PowerOffThread;
    thread.stack = PowerOffThreadStack;
    thread.initPriority = 1;
    StartThread(CreateThread(&thread), (void *)SemaId);

    sceCdPOffCallback(PowerOffHandler, (void *)SemaId);
}
