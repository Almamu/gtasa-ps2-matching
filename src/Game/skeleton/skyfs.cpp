// The PS2's file system for RenderWare (0x112210-0x1130B8, between camera.cpp's and CDraw's code): RenderWare's sky
// skeleton's skyfs.c (its message names the file), which Rockstar reads the disc with through CdStream's channel 4,
// and a table of the files' sectors the init overlay fills (0x88DA60) so that most opens needn't search the disc.
// RenderWare's file functions' names are the skeleton's, as RenderWare's file interface names them (unconfirmed); the
// rest are invented. No PC source has any of it.
#include <rwcore.h>
#include <stdio.h>
#include <string.h>
#include "../Core/KeyGen.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/loadingscreen.h"
#include "../IOP/cdstream/CdStream.h"

// libcdvd's (libcdvd.h)
struct sceCdlFILE
{
    unsigned int lsn;
    unsigned int size;
    char name[16];
    unsigned char date[8];
    unsigned int flag;
};
extern "C" int sceCdDiskReady(int mode);
extern "C" int sceCdLayerSearchFile(sceCdlFILE *fp, const char *name, int layer);
// libkernl's (eekernel.h, sifdev.h)
extern "C" int DelayThread(int usec);
extern "C" void SyncDCache(void *start, void *end);
extern "C" int sceWrite(int fd, const void *buf, int nbyte);

// the disc's files: names invented
#define SKYFS_MAX_CD_FILES 280
#define SKYFS_BUFFER_SIZE 0x4000  // a file's read buffer: 8 sectors
#define SKYFS_SECTOR_SIZE 2048
#define SKYFS_CDSTREAM_CHANNEL 4

// an open file: names invented
struct SkyFile
{
    RwUInt8 buffer[SKYFS_BUFFER_SIZE];
    RwInt32 lsn;  // the file's first sector (and the descriptor fflush writes to)
    RwInt32 pos;
    RwInt32 size;
    RwUInt32 bufPos;  // where pos is in the buffer: SKYFS_BUFFER_SIZE when it holds nothing
    RwInt32 numToWrite;
};

// the file table's entries: names invented
struct SkyCdFileInfo
{
    RwUInt32 key;  // the name's CKeyGen::GetUppercaseKey
    RwUInt32 lsn;
    RwUInt32 size;
};

// the plugin's globals: RenderWare's file functions as they were, and the open files' free list
struct SkyFSGlobals
{
    RwFileFunctions oldFS;
    RwFreeList *fileFreeList;
};

#define SKYFSGLOBAL(var) (((SkyFSGlobals *)((RwUInt8 *)RwEngineInstance + SkyFSModule.globalsOffset))->var)

// names invented (0x66B2CC-0x66B2DC, 0x664C54, 0x679620, 0x679660)
static RwInt32 numOpenFiles;
static RwModuleInfo SkyFSModule;
static RwBool skyFSInstalled;
static RwInt32 numCdFiles;
static RwUInt32 skyFSPluginID = 0x430;
static char cdCurrentDirectory[64];
static SkyCdFileInfo cdFileTable[SKYFS_MAX_CD_FILES];

static int skyfflush(void *fptr);

// 0x112210: the file's place from the table (inlined in skyOpenCdFile)
#pragma auto_inline on
int CdSearchFileTable(sceCdlFILE *pFile, const char *pFilename)
{
    int i;

    for (i = 0; i < numCdFiles; i++)
    {
        if (cdFileTable[i].key == CKeyGen::GetUppercaseKey(pFilename))
        {
            pFile->size = cdFileTable[i].size;
            pFile->lsn = cdFileTable[i].lsn;
            return 1;
        }
    }

    return 0;
}
#pragma auto_inline reset

// 0x1122E0, which the init overlay calls (88da60)
void CdAddFileToTable(const char *pFilename, RwUInt32 lsn, RwUInt32 size)
{
    if (numCdFiles == SKYFS_MAX_CD_FILES)
    {
        printf("skyfs.c : Ran out of space in cd info array\n");
        return;
    }

    cdFileTable[numCdFiles].size = size;
    cdFileTable[numCdFiles].lsn = lsn;
    cdFileTable[numCdFiles].key = CKeyGen::GetUppercaseKey(pFilename);
    numCdFiles++;
}

// 0x112380
extern "C" void chdir(const char *pDirectory)
{
    strcpy(cdCurrentDirectory, pDirectory);
}

// 0x112390: the name in the current directory, as the disc has it: upper case, back slashes and a version
void MakeCdFileName(char *pDest, const char *pFilename)
{
    int i;

    strcpy(pDest, cdCurrentDirectory);
    strcat(pDest, pFilename);

    i = strlen(pDest);
    while (i--)
    {
        if (pDest[i] >= 'a' && pDest[i] <= 'z')
            pDest[i] -= 'a' - 'A';
        else if (pDest[i] == '/')
            pDest[i] = '\\';
        else if (pDest[i] == ':')
            break;
    }

    strcat(pDest, ";1");
}

// 0x112450: looks the file up in the table, else on the disc until it's there
static SkyFile *skyOpenCdFile(const char *pFilename)
{
    sceCdlFILE file;
    char name[256];
    SkyFile *fp;

    MakeCdFileName(name, pFilename);

    // RwFreeListAlloc
    fp = (SkyFile *)RWSRCGLOBAL(memoryAlloc)(SKYFSGLOBAL(fileFreeList), 0);
    if (fp == NULL)
        return NULL;

    if (!CdSearchFileTable(&file, name))
    {
        while (TRUE)
        {
            sceCdDiskReady(0);
            if (sceCdLayerSearchFile(&file, name, 0))
                break;
            if (sceCdLayerSearchFile(&file, name, 1))
                break;
            printf("Cannot find %s on CD\n", name);
            DelayThread(1000000);
        }
    }

    fp->lsn = file.lsn;
    fp->pos = 0;
    fp->size = file.size;
    fp->bufPos = SKYFS_BUFFER_SIZE;
    fp->numToWrite = 0;
    numOpenFiles++;

    return fp;
}

// 0x1125F0
static void *skyfopen(const char *name, const char *access)
{
    SkyFile *fp = skyOpenCdFile(name);

    if (fp)
        return fp;

    return NULL;
}

// 0x112620
static int skyfclose(void *fptr)
{
    skyfflush(fptr);

    if (fptr && numOpenFiles)
    {
        // RwFreeListFree
        RWSRCGLOBAL(memoryFree)(SKYFSGLOBAL(fileFreeList), fptr);
        numOpenFiles--;
        return 0;
    }

    return -1;
}

// 0x1126A0
static RwBool skyfexist(const char *name)
{
    void *fptr = RwOsGetFileInterface()->rwfopen(name, "r");

    if (fptr)
    {
        RwOsGetFileInterface()->rwfclose(fptr);
        return TRUE;
    }

    return FALSE;
}

// 0x112710: reads again until the disc reads, with the front end's message for what's wrong on the loading screen
static void skyRetryCdRead(void *pBuffer, RwUInt32 sector, RwUInt32 numSectors)
{
    int status = CdStreamGetStatus(SKYFS_CDSTREAM_CHANNEL);

    if (status)
        CLoadingScreen::Pause();

    while (status)
    {
        if (status == 0xFD || status == 0x12)
            FrontEndMenuManager.MessageScreen("NOCD", true, false);
        else if (status == 0xFB || status == 0x31)
            FrontEndMenuManager.MessageScreen("OPENCD", true, false);
        else if (status == 0xFC)
            FrontEndMenuManager.MessageScreen("WRONGCD", true, false);
        else
            FrontEndMenuManager.MessageScreen("CDERROR", true, false);

        if (CdStreamRead(SKYFS_CDSTREAM_CHANNEL, pBuffer, sector, numSectors))
            status = CdStreamSync(SKYFS_CDSTREAM_CHANNEL);
    }

    CLoadingScreen::Continue();
}

// 0x112860: whole sectors straight into addr when it's aligned for the DMA, else through the file's buffer
static size_t skyfread(void *addr, size_t size, size_t count, void *fptr)
{
    RwUInt8 *pDest = (RwUInt8 *)addr;
    SkyFile *fp = (SkyFile *)fptr;
    size_t numBytes = size * count;
    size_t numRead = 0;
    size_t numToRead;
    RwInt32 lastSector;
    RwInt32 sector;  // the first sector to read, or how many straight into addr
    RwInt32 numSectors;
    int result;

    if (fp->pos + (RwInt32)numBytes > fp->size)
        numBytes = fp->size - fp->pos;

    if (fp->bufPos < SKYFS_BUFFER_SIZE && (RwInt32)numRead < (RwInt32)numBytes)
    {
        numRead = SKYFS_BUFFER_SIZE - fp->bufPos;
        numRead = numBytes < numRead ? numBytes : numRead;

        memcpy(pDest, &fp->buffer[fp->bufPos], numRead);
        pDest += numRead;
        fp->bufPos += numRead;
        fp->pos += numRead;
    }

    while (numBytes > numRead)
    {
        lastSector = (fp->size - 1) / SKYFS_SECTOR_SIZE + 1;
        numToRead = numBytes - numRead;

        if (numToRead >= SKYFS_BUFFER_SIZE && ((RwUInt32)pDest & 0x3F) == 0 && fp->pos % SKYFS_SECTOR_SIZE == 0)
        {
            sector = (RwInt32)numToRead / SKYFS_SECTOR_SIZE;
            numToRead = sector * SKYFS_SECTOR_SIZE;
            SyncDCache(pDest, pDest + numToRead);
            result = CdStreamRead(SKYFS_CDSTREAM_CHANNEL, pDest, fp->lsn + fp->pos / SKYFS_SECTOR_SIZE, sector);
            while (CdStreamSync(SKYFS_CDSTREAM_CHANNEL) || !result)
                skyRetryCdRead(pDest, fp->lsn + fp->pos / SKYFS_SECTOR_SIZE, sector);
        }
        else
        {
            sector = fp->pos / SKYFS_SECTOR_SIZE;
            fp->bufPos = fp->pos - sector * SKYFS_SECTOR_SIZE;
            if (numToRead + fp->bufPos > SKYFS_BUFFER_SIZE)
                numToRead = SKYFS_BUFFER_SIZE - fp->bufPos;

            SyncDCache(fp->buffer, &fp->buffer[SKYFS_BUFFER_SIZE]);
            numSectors = SKYFS_BUFFER_SIZE / SKYFS_SECTOR_SIZE;
            if (lastSector - sector < SKYFS_BUFFER_SIZE / SKYFS_SECTOR_SIZE)
                numSectors = lastSector - sector;

            result = CdStreamRead(SKYFS_CDSTREAM_CHANNEL, fp->buffer, fp->lsn + sector, numSectors);
            while (CdStreamSync(SKYFS_CDSTREAM_CHANNEL) || !result)
                skyRetryCdRead(fp->buffer, fp->lsn + sector, numSectors);

            memcpy(pDest, &fp->buffer[fp->bufPos], numToRead);
            fp->bufPos += numToRead;
        }

        pDest += numToRead;
        numRead += numToRead;
        fp->pos += numToRead;
    }

    return numRead / size;
}

// 0x112B30: the disc can't be written
static size_t skyfwrite(const void *addr, size_t size, size_t count, void *fptr)
{
    return count;
}

// 0x112B40
static int skyfseek(void *fptr, long offset, int origin)
{
    SkyFile *fp = (SkyFile *)fptr;
    RwBool bBufferEmpty = FALSE;
    RwInt32 oldPos;
    RwInt32 bufferStart;

    skyfflush(fptr);

    oldPos = fp->pos;
    bufferStart = oldPos - fp->bufPos;
    if (fp->bufPos == SKYFS_BUFFER_SIZE)
        bBufferEmpty = TRUE;

    switch (origin)
    {
    case SEEK_CUR:
        fp->pos += offset;
        break;
    case SEEK_END:
        fp->pos = fp->size + offset;
        break;
    case SEEK_SET:
        fp->pos = offset;
        break;
    default:
        return -1;
    }

    if (fp->pos < 0 || fp->pos > fp->size)
        fp->pos = -1;

    if (fp->pos >= bufferStart && fp->pos < bufferStart + SKYFS_BUFFER_SIZE)
        fp->bufPos = fp->pos - bufferStart;
    else
        fp->bufPos = SKYFS_BUFFER_SIZE;

    if (bBufferEmpty)
        fp->bufPos = SKYFS_BUFFER_SIZE;

    if (fp->pos == -1)
    {
        fp->pos = oldPos;
        fp->bufPos = SKYFS_BUFFER_SIZE;
        return -1;
    }

    return 0;
}

// 0x112CB0
static int skyftell(void *fptr)
{
    return fptr ? ((SkyFile *)fptr)->pos : 0;
}

// 0x112CD0: a line, without its \r, and the file left just after it
static char *skyfgets(char *buffer, int maxLen, void *fptr)
{
    int i = 0;
    int numRead = skyfread(buffer, 1, maxLen - 1, fptr);

    buffer[numRead] = '\0';
    if (numRead == 0)
        return NULL;

    while (i < numRead)
    {
        if (buffer[i] == '\n')
        {
            buffer[i] = '\0';
            i++;
            i -= numRead;
            skyfseek(fptr, i, SEEK_CUR);
            return buffer;
        }
        else if (buffer[i] == '\r')
        {
            if (i < numRead - 1 && buffer[i + 1] == '\n')
            {
                memcpy(&buffer[i], &buffer[i + 1], numRead - i - 1);
                numRead--;
            }
            else
                i++;
        }
        else
            i++;
    }

    return buffer;
}

// 0x112DE0
static int skyfputs(const char *buffer, void *fptr)
{
    return strlen(buffer);
}

// 0x112DF0
static int skyfeof(void *fptr)
{
    return ((SkyFile *)fptr)->pos >= ((SkyFile *)fptr)->size;
}

// 0x112E10
static int skyfflush(void *fptr)
{
    SkyFile *fp = (SkyFile *)fptr;

    if (fp->numToWrite > 0)
    {
        sceWrite(fp->lsn, fp->buffer, fp->numToWrite);
        fp->numToWrite = 0;
    }

    return 0;
}

// 0x112E50
static void *SkyFSOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    RwFileFunctions *fs;

    SkyFSModule.globalsOffset = offset;

    SKYFSGLOBAL(fileFreeList) = RwFreeListCreate(sizeof(SkyFile), 4, 64, 0);
    if (SKYFSGLOBAL(fileFreeList) == NULL)
        return NULL;

    // (RwFreeList's flags)
    *(RwUInt32 *)((RwUInt8 *)SKYFSGLOBAL(fileFreeList) + 0x18) &= ~2;

    fs = RwOsGetFileInterface();
    SKYFSGLOBAL(oldFS) = *fs;

    fs->rwfexist = skyfexist;
    fs->rwfopen = skyfopen;
    fs->rwfclose = skyfclose;
    fs->rwfread = skyfread;
    fs->rwfwrite = skyfwrite;
    fs->rwfgets = skyfgets;
    fs->rwfputs = skyfputs;
    fs->rwfeof = skyfeof;
    fs->rwfseek = skyfseek;
    fs->rwfflush = skyfflush;
    fs->rwftell = skyftell;

    skyFSInstalled = TRUE;
    SkyFSModule.numInstances++;

    return instance;
}

// 0x112FD0
static void *SkyFSClose(void *instance, RwInt32 offset, RwInt32 size)
{
    RwFileFunctions *fs = RwOsGetFileInterface();

    *fs = SKYFSGLOBAL(oldFS);
    RwFreeListDestroy(SKYFSGLOBAL(fileFreeList));

    skyFSInstalled = FALSE;
    SkyFSModule.numInstances--;

    return instance;
}

// 0x113080
RwBool SkyInstallFileSystem()
{
    return RwEngineRegisterPlugin(sizeof(SkyFSGlobals), skyFSPluginID, SkyFSOpen, SkyFSClose) >= 0;
}

// The DMA channels' register blocks, VIF0's (D0) to toSPR's (D9), which AnimBlendUpdate.cpp and the init overlay wait
// on: in .data right after this file's strings and before Shadows.cpp's, so not const here (invented name, owner
// uncertain: CDraw's file is linked between the two)
struct DmaChannelRegisters;
DmaChannelRegisters *gDmaChannelRegisters[10] = {
    (DmaChannelRegisters *)0x10008000, (DmaChannelRegisters *)0x10009000, (DmaChannelRegisters *)0x1000A000,
    (DmaChannelRegisters *)0x1000B000, (DmaChannelRegisters *)0x1000B400, (DmaChannelRegisters *)0x1000C000,
    (DmaChannelRegisters *)0x1000C400, (DmaChannelRegisters *)0x1000C800, (DmaChannelRegisters *)0x1000D000,
    (DmaChannelRegisters *)0x1000D400,
};
