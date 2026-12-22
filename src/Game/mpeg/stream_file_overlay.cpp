#include "Game/Core/FileMgr.h"
#include "Game/IOP/cdstream/CdStream.h"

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
extern "C" int DelayThread(int usec);
int gMovieStreamSectorOffset;  // (in main's .sbss)

extern "C" int strFileOpen(MovieStreamFile *file, const char *filename)
{
    gMovieStreamSectorOffset = 0;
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

extern "C" int strFileRead(MovieStreamFile *file, void *buffer, int size)
{
    const int movieChannel = 4;
    const int retryDelay = 1000000;
    int sectors = (size + CDSTREAM_SECTOR_SIZE - 1) / CDSTREAM_SECTOR_SIZE;
    int queued;
    int firstSector = file->record.lsn + gMovieStreamSectorOffset;
    queued = CdStreamRead(movieChannel, buffer, firstSector, sectors);
    while (CdStreamSync(movieChannel) || !queued)
    {
        DelayThread(retryDelay);
        queued = CdStreamRead(movieChannel, buffer, firstSector, sectors);
    }
    gMovieStreamSectorOffset += sectors;
    return sectors * CDSTREAM_SECTOR_SIZE;
}
