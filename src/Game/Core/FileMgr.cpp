#include "FileMgr.h"
#include <rwcore.h>
#include <unistd.h>  // the PC's direct.h: chdir, getcwd
#include <stdio.h>
#include <string.h>

// InitUserDirectories, the PC's own, which isn't on Android
#include "../win/osw.h"

// libcdvd's (libcdvd.h)
struct sceCdlFILE
{
    unsigned int lsn;
    unsigned int size;
    char name[16];
    unsigned char date[8];
    unsigned int flag;
};
extern "C" int sceCdInit(int init_mode);
extern "C" int sceCdMmode(int media);
extern "C" int sceCdReadDvdDualInfo(int *on_dual, unsigned int *layer1_start);
extern "C" int sceCdDiskReady(int mode);
extern "C" int sceCdStandby(void);
extern "C" int sceCdSync(int mode);
// real name unknown (invented): the PS2's search of the disc's file table by name, which CFileMgr::GetCdFile calls
// in place of sceCdSearchFile (112210, ahead of chdir)
int CdSearchFileTable(sceCdlFILE *pFile, const char *pFilename);

#define FILE_HANDLE(fp) ((s_native)(fp))
#define HANDLE_FILE(id) ((FILE *)(id))

// Android defines ms_dualLayer and ms_layerStart after the two names: the .bss has them after the names, which with the
// precompiled header means defined ahead of them (b71b60, b71b64)
uint32 CFileMgr::ms_layerStart;
int32 CFileMgr::ms_dualLayer;
char CFileMgr::ms_rootDirName[FILEMGR_DIR_NAME_SIZE] = "\\";  // the PS2's is set (5f9cb0)
char CFileMgr::ms_dirName[FILEMGR_DIR_NAME_SIZE];

// the PS2's root is "\\" from the start (233000)
void CFileMgr::Initialise()
{
    chdir(ms_rootDirName);
}

void CFileMgr::ChangeDir(const char *pDirName)
{
    if (*pDirName == '\\')
    {
        strcpy(ms_dirName, ms_rootDirName);
        pDirName++;
    }

    if (*pDirName != '\0')
    {
        strcat(ms_dirName, pDirName);
        if (pDirName[strlen(pDirName) - 1] != '\\')
            strcat(ms_dirName, "\\");
    }

    chdir(ms_dirName);
}

void CFileMgr::SetDir(const char *pDirName)
{
    strcpy(ms_dirName, ms_rootDirName);
    if (*pDirName != '\0')
    {
        strcat(ms_dirName, pDirName);
        if (pDirName[strlen(pDirName) - 1] != '\\')
            strcat(ms_dirName, "\\");
    }

    chdir(ms_dirName);
}

void CFileMgr::SetDirMyDocuments()
{
    strcpy(ms_dirName, InitUserDirectories());
    chdir(ms_dirName);
}

int32 CFileMgr::LoadFile(const char *pFilename, uint8 *pBuffer, int32 bufferSize, const char *pReadString)
{
    // through RenderWare's file interface on the PS2 (0x233140)
    int32 numRead;
    RwFileFunctions *pFileFuncs;
    int32 total;
    void *fp;
    pFileFuncs = RwOsGetFileInterface();
    fp = pFileFuncs->rwfopen(pFilename, pReadString);
    if (fp == NULL)
        return -1;

    total = 0;
    do
    {
        numRead = (int32)pFileFuncs->rwfread(&pBuffer[total], 1, FILEMGR_READ_CHUNK_SIZE, fp);
        if (numRead < 0)
            return -1;
        total += numRead;
    } while (numRead == FILEMGR_READ_CHUNK_SIZE);

    pBuffer[total] = 0;
    pFileFuncs->rwfclose(fp);
    return total;
}

// The PS2's file functions go through RenderWare's file interface (0x233210-0x2333A0)
s_native CFileMgr::OpenFile(const char *pFilename, const char *pReadString)
{
    return FILE_HANDLE(RwOsGetFileInterface()->rwfopen(pFilename, pReadString));
}

s_native CFileMgr::OpenFileForWriting(const char *pFilename)
{
    return OpenFile(pFilename, "wb");
}

s_native CFileMgr::OpenFileForAppending(const char *pFilename)
{
    return OpenFile(pFilename, "a");
}

int32 CFileMgr::Read(s_native id, char *pData, int32 size)
{
    return (int32)RwOsGetFileInterface()->rwfread(pData, 1, size, HANDLE_FILE(id));
}

int32 CFileMgr::Write(s_native id, char *pData, int32 size)
{
    return (int32)fwrite(pData, 1, size, HANDLE_FILE(id));
}

bool CFileMgr::Seek(s_native id, int32 offset, int32 origin)
{
    return RwOsGetFileInterface()->rwfseek(HANDLE_FILE(id), offset, origin);
}

bool CFileMgr::ReadLine(s_native id, char *pLine, int32 maxLen)
{
    pLine = RwOsGetFileInterface()->rwfgets(pLine, maxLen, HANDLE_FILE(id));  // into pLine on the PS2 (0x233348)
    return pLine != NULL;
}

int32 CFileMgr::CloseFile(s_native id)
{
    return RwOsGetFileInterface()->rwfclose(HANDLE_FILE(id));
}

int32 CFileMgr::GetTotalSize(s_native id)
{
    int32 pos = RwOsGetFileInterface()->rwftell(HANDLE_FILE(id));
    RwOsGetFileInterface()->rwfseek(HANDLE_FILE(id), 0, SEEK_END);
    int32 size = RwOsGetFileInterface()->rwftell(HANDLE_FILE(id));
    RwOsGetFileInterface()->rwfseek(HANDLE_FILE(id), pos, SEEK_SET);
    return size;
}

int32 CFileMgr::Tell(s_native id)
{
    return RwOsGetFileInterface()->rwftell(HANDLE_FILE(id));
}

// the PS2's (2333a0, 2333d0)
void CFileMgr::InitCdSystem()
{
    sceCdInit(0);  // SCECdINIT
    sceCdMmode(2);  // SCECdMmodeDvd
    sceCdReadDvdDualInfo(&ms_dualLayer, &ms_layerStart);
}

void CFileMgr::InitCd()
{
    sceCdDiskReady(0);
    sceCdStandby();
    sceCdSync(0);
}

int CFileMgr::GetErrorReadWrite(s_native FileHandle)
{
    return ferror(HANDLE_FILE(FileHandle));
}

int32 CFileMgr::GetCdError()
{
    return 0;
}

const char *CFileMgr::GetCdErrorString(int32 err)
{
    return NULL;
}

// the PS2's (233400)
bool CFileMgr::GetCdFile(const char *pFilename, uint32 &posn, uint32 &size)
{
    sceCdlFILE file;

    if (CdSearchFileTable(&file, pFilename))
    {
        posn = file.lsn;
        size = file.size;
        return true;
    }

    return false;
}

int32 CFileMgr::ReadCd(uint32 sector, char *pData, uint32 size)
{
    return 0;
}

bool CFileMgr::SyncCd()
{
    return false;
}
