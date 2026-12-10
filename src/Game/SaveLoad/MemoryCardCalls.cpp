// The PS2's memory card calls (0x3D7890-0x3D7AEC, between LodAtomicModelInfo's and QuadBike's code): each wraps
// one libmc call and waits for it. No PC source has them: their names are invented (the strings each passes, unused,
// are the game's).
#include "MemoryCardCalls.h"

static int32 McWaitForResult(int32 Command, const char *pFunctionName);

// 0x3D7890: 0 when the card in Port is a formatted PS2 card, 1 when it's unformatted, 2 otherwise
int32 McCheckCard(int32 Port)
{
    int32 Result;
    int32 Command = 1;
    int32 Type = 0;

    sceMcInit();
    sceMcGetInfo(Port, 0, &Type, NULL, NULL);
    sceMcSync(Port, &Command, &Result);
    if (Type == sceMcTypePS2)
    {
        if (Result == 0 || Result == -1)
            return 0;
        else if (Result == -2)
            return 1;
        else if (Result != -2)  // tested again: an empty block at 0x3D7920
            return 2;
    }
    return 2;
}

// 0x3D7940
int32 McInit()
{
    return sceMcInit();
}

// 0x3D7950
int32 McChangeDirectory(int32 Port, const char *pDirectory)
{
    sceMcChdir(Port, 0, pDirectory, NULL);
    return McWaitForResult(sceMcFuncNoChDir, "ChangeDirectory");
}

// 0x3D7990
int32 McCreateDirectory(int32 Port, const char *pDirectory)
{
    sceMcMkdir(Port, 0, pDirectory);
    return McWaitForResult(sceMcFuncNoMkdir, "CreateDirectory");
}

// 0x3D79C0
int32 McOpenFile(int32 Port, const char *pName, int32 Mode)
{
    sceMcOpen(Port, 0, pName, Mode);
    return McWaitForResult(sceMcFuncNoOpen, "OpenFile");
}

// 0x3D7A00
int32 McRead(int32 File, void *pBuffer, int32 Size)
{
    sceMcRead(File, pBuffer, Size);
    return McWaitForResult(sceMcFuncNoRead, "Read");
}

// 0x3D7A30
int32 McWrite(int32 File, const void *pBuffer, int32 Size)
{
    sceMcWrite(File, pBuffer, Size);
    return McWaitForResult(sceMcFuncNoWrite, "Write");
}

// 0x3D7A60
int32 McSeek(int32 File, int32 Offset, int32 Mode)
{
    sceMcSeek(File, Offset, Mode);
    return McWaitForResult(sceMcFuncNoSeek, "Seek");
}

// 0x3D7A90
int32 McCloseFile(int32 File)
{
    sceMcClose(File);
    return McWaitForResult(sceMcFuncNoClose, "CloseFile");
}

// 0x3D7AC0: waits for the call in progress, whose libmc function number is Command, and returns its result
static int32 McWaitForResult(int32 Command, const char *pFunctionName)
{
    int32 Result;
    sceMcSync(0, &Command, &Result);
    return Result;
}
