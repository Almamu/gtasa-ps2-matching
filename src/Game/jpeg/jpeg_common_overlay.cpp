#include "jpeglib.h"

// the routines the compressor and decompressor share (libjpeg's jcomapi.c), between the compressor's master
// control and its parameter setup (0x00895100)

struct jpeg_common_struct
{
    jpeg_error_mgr *err;
    jpeg_memory_mgr *mem;
    jpeg_progress_mgr *progress;
    void *client_data;
    boolean is_decompressor;
    int global_state;
};

extern "C" void jpeg_abort(j_common_ptr cinfo)
{
    enum
    {
        CSTATE_START = 100,
        DSTATE_START = 200,
        JPOOL_IMAGE = 1,
    };

    if (!cinfo->mem)
        return;

    cinfo->mem->free_pool(cinfo, JPOOL_IMAGE);
    if (cinfo->is_decompressor)
    {
        cinfo->global_state = DSTATE_START;
        reinterpret_cast<j_decompress_ptr>(cinfo)->marker_list = NULL;
    }
    else
    {
        cinfo->global_state = CSTATE_START;
    }
}

extern "C" void jpeg_destroy(j_common_ptr cinfo)
{
    if (cinfo->mem)
        cinfo->mem->self_destruct(cinfo);
    cinfo->mem = NULL;
    cinfo->global_state = 0;
}

extern "C" JQUANT_TBL *jpeg_alloc_quant_table(j_common_ptr cinfo)
{
    JQUANT_TBL *table = static_cast<JQUANT_TBL *>(cinfo->mem->alloc_small(cinfo, 0, sizeof(JQUANT_TBL)));
    table->sent_table = FALSE;
    return table;
}

extern "C" JHUFF_TBL *jpeg_alloc_huff_table(j_common_ptr cinfo)
{
    JHUFF_TBL *table = static_cast<JHUFF_TBL *>(cinfo->mem->alloc_small(cinfo, 0, sizeof(JHUFF_TBL)));
    table->sent_table = FALSE;
    return table;
}
