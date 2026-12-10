// The PS2's memory card calls (MemoryCardCalls.cpp): invented names, no PC source has them.
#pragma once

#include "../Core/dma.h"

// libmc's (the SDK's libmc.h)
#define sceMcFuncNoCardInfo (1)
#define sceMcFuncNoOpen (2)
#define sceMcFuncNoClose (3)
#define sceMcFuncNoSeek (4)
#define sceMcFuncNoRead (5)
#define sceMcFuncNoWrite (6)
#define sceMcFuncNoMkdir (11)
#define sceMcFuncNoChDir (12)
#define sceMcFuncNoGetDir (13)
#define sceMcFuncNoDelete (15)
#define sceMcFuncNoFormat (16)
#define sceMcFuncNoEntSpace (18)
#define sceMcTypeNoCard (0)
#define sceMcTypePS2 (2)
// sceMcOpen's modes (the SDK's sifdev.h)
#define SCE_RDONLY 0x0001
#define SCE_WRONLY 0x0002
#define SCE_RDWR 0x0003
#define SCE_CREAT 0x0200
#define sceMcResSucceed (0)
#define sceMcResChangedCard (-1)
#define sceMcResNoFormat (-2)
#define sceMcResFullDevice (-3)
#define sceMcResNoEntry (-4)
#define sceMcResDeniedPermit (-5)
#define sceMcResNotEmpty (-6)
#define sceMcResUpLimitHandle (-7)
#define sceMcResFailReplace (-8)

struct sceMcTblGetDir;

extern "C" {
int sceMcInit(void);
int sceMcGetInfo(int, int, int *, int *, int *);
int sceMcOpen(int, int, const char *, int);
int sceMcClose(int);
int sceMcSeek(int, int, int);
int sceMcRead(int, void *, int);
int sceMcWrite(int, const void *, int);
int sceMcMkdir(int, int, const char *);
int sceMcChdir(int, int, const char *, char *);
int sceMcSync(int, int *, int *);
int sceMcGetDir(int, int, const char *, unsigned int, int, sceMcTblGetDir *);
int sceMcDelete(int, int, const char *);
int sceMcFormat(int, int);
int sceMcGetEntSpace(int, int, const char *);
}

int32 McCheckCard(int32 Port);
int32 McInit();
int32 McChangeDirectory(int32 Port, const char *pDirectory);
int32 McCreateDirectory(int32 Port, const char *pDirectory);
int32 McOpenFile(int32 Port, const char *pName, int32 Mode);
int32 McRead(int32 File, void *pBuffer, int32 Size);
int32 McWrite(int32 File, const void *pBuffer, int32 Size);
int32 McSeek(int32 File, int32 Offset, int32 Mode);
int32 McCloseFile(int32 File);
