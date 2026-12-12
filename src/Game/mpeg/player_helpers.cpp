extern "C" int printf(const char *, ...);
extern "C" int RotateThreadReadyQueue(int priority);

extern "C" void defMain(void *)
{
    const int defaultThreadPriority = 2;
    for (;;)
        RotateThreadReadyQueue(defaultThreadPriority);
}

extern "C" void ErrMessage(const char *message)
{
    printf("[ Error ] %s\n", message);
}
