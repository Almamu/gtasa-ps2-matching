#include "jpeglib.h"

#include "../RwStuff/MemoryMgr.h"

struct jpeg_common_struct
{
    jpeg_error_mgr *err;
    jpeg_memory_mgr *mem;
    jpeg_progress_mgr *progress;
    void *client_data;
    boolean is_decompressor;
    int global_state;
};

struct backing_store_struct;

enum
{
    JERR_NO_BACKING_STORE = 49,
};

extern "C"
{
void *jpeg_get_small(j_common_ptr, size_t size)
{
    return CMemoryMgr::Malloc(size, 0);
}

void jpeg_free_small(j_common_ptr, void *memory, size_t)
{
    CMemoryMgr::Free(memory);
}

void *jpeg_get_large(j_common_ptr, size_t size)
{
    return CMemoryMgr::Malloc(size, 0);
}

void jpeg_free_large(j_common_ptr, void *memory, size_t)
{
    CMemoryMgr::Free(memory);
}

long jpeg_mem_available(j_common_ptr, long, long maximum, long)
{
    return maximum;
}

void jpeg_open_backing_store(j_common_ptr cinfo, backing_store_struct *, long)
{
    cinfo->err->msg_code = JERR_NO_BACKING_STORE;
    cinfo->err->error_exit(cinfo);
}

long jpeg_mem_init(j_common_ptr)
{
    return 0;
}

void jpeg_mem_term(j_common_ptr)
{
}
}
