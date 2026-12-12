#include <rwplcore.h>

extern const char fileReadMode[];

extern void *fopen(const char *name, const char *mode);
extern int fclose(void *file);
extern size_t fread(void *buffer, size_t size, size_t count, void *file);
extern size_t fwrite(const void *buffer, size_t size, size_t count, void *file);
extern char *fgets(char *buffer, int count, void *file);
extern int fputs(const char *buffer, void *file);
extern int feof(void *file);
extern int fseek(void *file, long offset, int mode);
extern int fflush(void *file);
extern int ftell(void *file);

RwFileFunctions *RwOsGetFileInterface(void)
{
    return &RWSRCGLOBAL(fileFuncs);
}

static RwBool rwfexist(const char *name)
{
    void *handle = RWSRCGLOBAL(fileFuncs).rwfopen(name, fileReadMode);
    RwBool fileExists = handle != NULL;

    if (handle)
        RWSRCGLOBAL(fileFuncs).rwfclose(handle);
    return fileExists;
}

RwBool _rwFileSystemOpen(void)
{
    RWSRCGLOBAL(fileFuncs).rwfexist = rwfexist;
    RWSRCGLOBAL(fileFuncs).rwfopen = fopen;
    RWSRCGLOBAL(fileFuncs).rwfclose = fclose;
    RWSRCGLOBAL(fileFuncs).rwfread = fread;
    RWSRCGLOBAL(fileFuncs).rwfwrite = fwrite;
    RWSRCGLOBAL(fileFuncs).rwfgets = fgets;
    RWSRCGLOBAL(fileFuncs).rwfputs = fputs;
    RWSRCGLOBAL(fileFuncs).rwfeof = feof;
    RWSRCGLOBAL(fileFuncs).rwfseek = fseek;
    RWSRCGLOBAL(fileFuncs).rwfflush = fflush;
    RWSRCGLOBAL(fileFuncs).rwftell = ftell;
    return TRUE;
}

void _rwFileSystemClose(void)
{
}
