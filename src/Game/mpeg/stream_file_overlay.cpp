#include "Game/Core/FileMgr.h"

struct sceCdlFILE
{
    unsigned int lsn;
    unsigned int size;
    char name[16];
    unsigned char date[8];
    unsigned int flag;
};

struct MovieStreamFile
{
    int isOnCD;
    int size;
    sceCdlFILE record;
};

extern "C" int sceCdLayerSearchFile(sceCdlFILE *file, const char *path, int layer);
extern "C" int printf(const char *, ...);
extern int D_0066CC5C;

extern "C" int strFileOpen(MovieStreamFile *file, const char *filename)
{
    D_0066CC5C = 0;
    printf("file: %s\n", filename);

    if (CFileMgr::IsDVDDualLayer())
    {
        if (!sceCdLayerSearchFile(&file->record, filename, 1))
            return 0;
    }
    else
    {
        if (!sceCdLayerSearchFile(&file->record, filename, 0))
            return 0;
    }
    file->size = file->record.size;
    return 1;
}

extern "C" int strFileClose(MovieStreamFile *)
{
    return 1;
}
