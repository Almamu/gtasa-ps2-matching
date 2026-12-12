#include "jpeglib.h"

#include <stdio.h>
#include <stdlib.h>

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
    JERR_BAD_POOL_ID = 14,
    JERR_BAD_VIRTUAL_ACCESS = 22,
    JERR_NO_BACKING_STORE = 49,
    JERR_OUT_OF_MEMORY = 54,
    JERR_VIRTUAL_BUG = 69,
    JERR_WIDTH_OVERFLOW = 70,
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

typedef short JBLOCK[64];
typedef JBLOCK **JBLOCKARRAY;

struct jvirt_sarray_control;
struct jvirt_barray_control;
struct jpeg_pool_header;

typedef jvirt_sarray_control *jvirt_sarray_ptr;
typedef jvirt_barray_control *jvirt_barray_ptr;

extern "C"
{

void *jpeg_alloc_small(j_common_ptr, int, size_t);
void *jpeg_alloc_large(j_common_ptr, int, size_t);
JSAMPARRAY func_008A0280(j_common_ptr, int, JDIMENSION, JDIMENSION);
JBLOCKARRAY func_008A03D0(j_common_ptr, int, JDIMENSION, JDIMENSION);
jvirt_sarray_ptr jpeg_request_virt_sarray(j_common_ptr, int, boolean, JDIMENSION, JDIMENSION, JDIMENSION);
jvirt_barray_ptr jpeg_request_virt_barray(j_common_ptr, int, boolean, JDIMENSION, JDIMENSION, JDIMENSION);
void func_008A06D0(j_common_ptr);
JSAMPARRAY func_008A0C90(j_common_ptr, jvirt_sarray_ptr, JDIMENSION, JDIMENSION, boolean);
JBLOCKARRAY func_008A0F00(j_common_ptr, jvirt_barray_ptr, JDIMENSION, JDIMENSION, boolean);
}

struct jpeg_memory_mgr
{
    void *(*alloc_small)(j_common_ptr, int, size_t);
    void *(*alloc_large)(j_common_ptr, int, size_t);
    JSAMPARRAY (*alloc_sarray)(j_common_ptr, int, JDIMENSION, JDIMENSION);
    JBLOCKARRAY (*alloc_barray)(j_common_ptr, int, JDIMENSION, JDIMENSION);
    jvirt_sarray_ptr (*request_virt_sarray)(j_common_ptr, int, boolean, JDIMENSION, JDIMENSION, JDIMENSION);
    jvirt_barray_ptr (*request_virt_barray)(j_common_ptr, int, boolean, JDIMENSION, JDIMENSION, JDIMENSION);
    void (*realize_virt_arrays)(j_common_ptr);
    JSAMPARRAY (*access_virt_sarray)(j_common_ptr, jvirt_sarray_ptr, JDIMENSION, JDIMENSION, boolean);
    JBLOCKARRAY (*access_virt_barray)(j_common_ptr, jvirt_barray_ptr, JDIMENSION, JDIMENSION, boolean);
    void (*free_pool)(j_common_ptr, int);
    void (*self_destruct)(j_common_ptr);
    long max_memory_to_use;
    long max_alloc_chunk;
};

struct jpeg_memory_manager
{
    jpeg_memory_mgr pub;
    jpeg_pool_header *small_list[2];
    jpeg_pool_header *large_list[2];
    jvirt_sarray_ptr virt_sarray_list;
    jvirt_barray_ptr virt_barray_list;
    long total_space_allocated;
    JDIMENSION last_rowsperchunk;
};

struct backing_store_struct
{
    void (*read_backing_store)(j_common_ptr, backing_store_struct *, void *, long, long);
    void (*write_backing_store)(j_common_ptr, backing_store_struct *, void *, long, long);
    void (*close_backing_store)(j_common_ptr, backing_store_struct *);
    FILE *temp_file;
    char temp_name[64];
};

struct jvirt_sarray_control
{
    JSAMPARRAY mem_buffer;
    JDIMENSION rows_in_array, samplesperrow, maxaccess, rows_in_mem;
    JDIMENSION rowsperchunk, cur_start_row, first_undef_row;
    boolean pre_zero, dirty, b_s_open;
    jvirt_sarray_ptr next;
    backing_store_struct backing_store;
};

struct jvirt_barray_control
{
    JBLOCKARRAY mem_buffer;
    JDIMENSION rows_in_array, blocksperrow, maxaccess, rows_in_mem;
    JDIMENSION rowsperchunk, cur_start_row, first_undef_row;
    boolean pre_zero, dirty, b_s_open;
    jvirt_barray_ptr next;
    backing_store_struct backing_store;
};

struct jpeg_pool_header
{
    jpeg_pool_header *next;
    size_t bytes_used;
    size_t bytes_left;
    unsigned int reserved;
};

static const size_t firstPoolSlack[2] = {1600, 16000};
static const size_t laterPoolSlack[2] = {0, 5000};

extern "C" void *jpeg_alloc_small(j_common_ptr cinfo, int pool, size_t bytes)
{
    jpeg_memory_manager *mem = reinterpret_cast<jpeg_memory_manager *>(cinfo->mem);
    if (bytes > 1000000000 - sizeof(jpeg_pool_header))
    {
        cinfo->err->msg_code = JERR_OUT_OF_MEMORY;
        cinfo->err->msg_parm.i[0] = 1;
        cinfo->err->error_exit(cinfo);
    }

    const size_t remainder = bytes % 8;
    if (remainder)
        bytes += 8 - remainder;

    if (pool < 0 || pool >= 2)
    {
        cinfo->err->msg_code = JERR_BAD_POOL_ID;
        cinfo->err->msg_parm.i[0] = pool;
        cinfo->err->error_exit(cinfo);
    }

    jpeg_pool_header *previous = NULL;
    jpeg_pool_header *header;
    for (header = mem->small_list[pool]; header != NULL; header = header->next)
    {
        if (header->bytes_left >= bytes)
            break;
        previous = header;
    }

    if (!header)
    {
        const size_t minimum = bytes + sizeof(jpeg_pool_header);
        size_t slack;
        if (previous == NULL)
            slack = firstPoolSlack[pool];
        else
            slack = laterPoolSlack[pool];

        const size_t maxSlack = 1000000000L - minimum;
        if (slack > maxSlack)
            slack = maxSlack;

        size_t allocation;
        for (;;)
        {
            allocation = minimum + slack;
            header = static_cast<jpeg_pool_header *>(jpeg_get_small(cinfo, allocation));
            if (header)
                break;
            slack /= 2;
            if (slack < 50)
            {
                cinfo->err->msg_code = JERR_OUT_OF_MEMORY;
                cinfo->err->msg_parm.i[0] = 2;
                cinfo->err->error_exit(cinfo);
            }
        }

        mem->total_space_allocated += allocation;
        header->next = NULL;
        header->bytes_used = 0;
        header->bytes_left = bytes + slack;
        if (!previous)
            mem->small_list[pool] = header;
        else
            previous->next = header;
    }

    char *result = reinterpret_cast<char *>(header + 1);
    result += header->bytes_used;
    header->bytes_used += bytes;
    header->bytes_left -= bytes;
    return result;
}

extern "C" void *jpeg_alloc_large(j_common_ptr cinfo, int pool, size_t bytes)
{
    jpeg_memory_manager *mem = reinterpret_cast<jpeg_memory_manager *>(cinfo->mem);
    if (bytes > 1000000000 - sizeof(jpeg_pool_header))
    {
        cinfo->err->msg_code = JERR_OUT_OF_MEMORY;
        cinfo->err->msg_parm.i[0] = 3;
        cinfo->err->error_exit(cinfo);
    }

    const size_t remainder = bytes % 8;
    if (remainder)
        bytes += 8 - remainder;

    if (pool < 0 || pool >= 2)
    {
        cinfo->err->msg_code = JERR_BAD_POOL_ID;
        cinfo->err->msg_parm.i[0] = pool;
        cinfo->err->error_exit(cinfo);
    }

    jpeg_pool_header *header = static_cast<jpeg_pool_header *>(jpeg_get_large(cinfo, bytes + sizeof(jpeg_pool_header)));
    if (!header)
    {
        cinfo->err->msg_code = JERR_OUT_OF_MEMORY;
        cinfo->err->msg_parm.i[0] = 4;
        cinfo->err->error_exit(cinfo);
    }

    mem->total_space_allocated += bytes + sizeof(jpeg_pool_header);
    header->next = mem->large_list[pool];
    header->bytes_used = bytes;
    header->bytes_left = 0;
    mem->large_list[pool] = header;
    return header + 1;
}

// libjpeg alloc_sarray. The overlay still references this symbol by address.
extern "C" JSAMPARRAY func_008A0280(j_common_ptr cinfo, int pool, JDIMENSION columns, JDIMENSION rows)
{
    jpeg_memory_manager *mem = reinterpret_cast<jpeg_memory_manager *>(cinfo->mem);
    long maxRows = (1000000000L - sizeof(jpeg_pool_header)) / ((long)columns * sizeof(JSAMPLE));
    if (maxRows <= 0)
    {
        cinfo->err->msg_code = JERR_WIDTH_OVERFLOW;
        cinfo->err->error_exit(cinfo);
    }

    JDIMENSION rowsPerChunk;
    if (maxRows < (long)rows)
        rowsPerChunk = (JDIMENSION)maxRows;
    else
        rowsPerChunk = rows;
    mem->last_rowsperchunk = rowsPerChunk;

    JSAMPARRAY result = static_cast<JSAMPARRAY>(jpeg_alloc_small(cinfo, pool, rows * sizeof(*result)));
    JDIMENSION row = 0;
    while (row < rows)
    {
        rowsPerChunk = rowsPerChunk < rows - row ? rowsPerChunk : rows - row;
        JSAMPROW samples = static_cast<JSAMPROW>(jpeg_alloc_large(cinfo, pool, rowsPerChunk * columns * sizeof(JSAMPLE)));
        for (JDIMENSION left = rowsPerChunk; left > 0; --left)
        {
            result[row++] = samples;
            samples += columns;
        }
    }
    return result;
}

// libjpeg alloc_barray. The overlay still references this symbol by address.
extern "C" JBLOCKARRAY func_008A03D0(j_common_ptr cinfo, int pool, JDIMENSION columns, JDIMENSION rows)
{
    jpeg_memory_manager *mem = reinterpret_cast<jpeg_memory_manager *>(cinfo->mem);
    long maxRows = (1000000000L - sizeof(jpeg_pool_header)) / ((long)columns * sizeof(JBLOCK));
    if (maxRows <= 0)
    {
        cinfo->err->msg_code = JERR_WIDTH_OVERFLOW;
        cinfo->err->error_exit(cinfo);
    }

    JDIMENSION rowsPerChunk;
    if (maxRows < (long)rows)
        rowsPerChunk = (JDIMENSION)maxRows;
    else
        rowsPerChunk = rows;
    mem->last_rowsperchunk = rowsPerChunk;

    JBLOCKARRAY result = static_cast<JBLOCKARRAY>(jpeg_alloc_small(cinfo, pool, rows * sizeof(*result)));
    JDIMENSION row = 0;
    while (row < rows)
    {
        rowsPerChunk = rowsPerChunk < rows - row ? rowsPerChunk : rows - row;
        JBLOCK * samples = static_cast<JBLOCK *>(jpeg_alloc_large(cinfo, pool, rowsPerChunk * columns * sizeof(JBLOCK)));
        for (JDIMENSION left = rowsPerChunk; left > 0; --left)
        {
            result[row++] = samples;
            samples += columns;
        }
    }
    return result;
}

extern "C" jvirt_sarray_ptr jpeg_request_virt_sarray(j_common_ptr cinfo, int pool, boolean preZero,
                                                         JDIMENSION samplesPerRow, JDIMENSION rows, JDIMENSION maxAccess)
{
    jpeg_memory_manager *mem = reinterpret_cast<jpeg_memory_manager *>(cinfo->mem);
    if (pool != 1)
    {
        cinfo->err->msg_code = JERR_BAD_POOL_ID;
        cinfo->err->msg_parm.i[0] = pool;
        cinfo->err->error_exit(cinfo);
    }

    jvirt_sarray_ptr result = static_cast<jvirt_sarray_ptr>(jpeg_alloc_small(cinfo, pool, sizeof(jvirt_sarray_control)));
    result->mem_buffer = NULL;
    result->rows_in_array = rows;
    result->samplesperrow = samplesPerRow;
    result->maxaccess = maxAccess;
    result->pre_zero = preZero;
    result->b_s_open = FALSE;
    result->next = mem->virt_sarray_list;
    mem->virt_sarray_list = result;
    return result;
}

extern "C" jvirt_barray_ptr jpeg_request_virt_barray(j_common_ptr cinfo, int pool, boolean preZero,
                                                         JDIMENSION blocksPerRow, JDIMENSION rows, JDIMENSION maxAccess)
{
    jpeg_memory_manager *mem = reinterpret_cast<jpeg_memory_manager *>(cinfo->mem);
    if (pool != 1)
    {
        cinfo->err->msg_code = JERR_BAD_POOL_ID;
        cinfo->err->msg_parm.i[0] = pool;
        cinfo->err->error_exit(cinfo);
    }

    jvirt_barray_ptr result = static_cast<jvirt_barray_ptr>(jpeg_alloc_small(cinfo, pool, sizeof(jvirt_barray_control)));
    result->mem_buffer = NULL;
    result->rows_in_array = rows;
    result->blocksperrow = blocksPerRow;
    result->maxaccess = maxAccess;
    result->pre_zero = preZero;
    result->b_s_open = FALSE;
    result->next = mem->virt_barray_list;
    mem->virt_barray_list = result;
    return result;
}

extern "C" void jpeg_sarray_io(j_common_ptr cinfo, jvirt_sarray_ptr array, boolean writing)
{
    const long bytesPerRow = (long)array->samplesperrow * sizeof(JSAMPLE);
    long offset = (long)array->cur_start_row * bytesPerRow;
    long bytes;
    long row = 0;
    long rowsInMemory = array->rows_in_mem;
    while (row < rowsInMemory)
    {
        const long available = rowsInMemory - row;
        const long chunk = array->rowsperchunk;
        long rows = chunk < available ? chunk : available;
        const long first = array->cur_start_row + row;
        const long initialized = array->first_undef_row - first;
        rows = rows < initialized ? rows : initialized;
        const long remaining = array->rows_in_array - first;
        rows = rows < remaining ? rows : remaining;
        if (rows <= 0)
            break;

        bytes = rows * bytesPerRow;
        if (writing)
            array->backing_store.write_backing_store(cinfo, &array->backing_store, array->mem_buffer[(int)row], offset, bytes);
        else
            array->backing_store.read_backing_store(cinfo, &array->backing_store, array->mem_buffer[(int)row], offset, bytes);
        offset += bytes;
        row += array->rowsperchunk;
        rowsInMemory = array->rows_in_mem;
    }
}

extern "C" void jpeg_barray_io(j_common_ptr cinfo, jvirt_barray_ptr array, boolean writing)
{
    const long bytesPerRow = (long)array->blocksperrow * sizeof(JBLOCK);
    long offset = (long)array->cur_start_row * bytesPerRow;
    long bytes;
    long row = 0;
    long rowsInMemory = array->rows_in_mem;
    while (row < rowsInMemory)
    {
        const long available = rowsInMemory - row;
        const long chunk = array->rowsperchunk;
        long rows = chunk < available ? chunk : available;
        const long first = array->cur_start_row + row;
        const long initialized = array->first_undef_row - first;
        rows = rows < initialized ? rows : initialized;
        const long remaining = array->rows_in_array - first;
        rows = rows < remaining ? rows : remaining;
        if (rows <= 0)
            break;

        bytes = rows * bytesPerRow;
        if (writing)
            array->backing_store.write_backing_store(cinfo, &array->backing_store, array->mem_buffer[(int)row], offset, bytes);
        else
            array->backing_store.read_backing_store(cinfo, &array->backing_store, array->mem_buffer[(int)row], offset, bytes);
        offset += bytes;
        row += array->rowsperchunk;
        rowsInMemory = array->rows_in_mem;
    }
}

// libjpeg realize_virt_arrays. The existing overlay symbol is used by callers.
extern "C" void func_008A06D0(j_common_ptr cinfo)
{
    jpeg_memory_manager *mem = reinterpret_cast<jpeg_memory_manager *>(cinfo->mem);
    long minimum = 0;
    long maximum = 0;
    long heights;
    jvirt_sarray_ptr sampleArray;
    jvirt_barray_ptr blockArray;

    for (sampleArray = mem->virt_sarray_list; sampleArray != NULL; sampleArray = sampleArray->next)
    {
        if (!sampleArray->mem_buffer)
        {
            minimum += (long)sampleArray->maxaccess * (long)sampleArray->samplesperrow;
            maximum += (long)sampleArray->rows_in_array * (long)sampleArray->samplesperrow;
        }
    }
    for (blockArray = mem->virt_barray_list; blockArray != NULL; blockArray = blockArray->next)
    {
        if (!blockArray->mem_buffer)
        {
            minimum += (long)blockArray->maxaccess * (long)blockArray->blocksperrow * sizeof(JBLOCK);
            maximum += (long)blockArray->rows_in_array * (long)blockArray->blocksperrow * sizeof(JBLOCK);
        }
    }

    if (minimum <= 0)
        return;

    long available = jpeg_mem_available(cinfo, minimum, maximum, mem->total_space_allocated);
    long maxHeights;
    if (available >= maximum)
        maxHeights = 1000000000L;
    else
    {
        maxHeights = available / minimum;
        if (maxHeights <= 0)
            maxHeights = 1;
    }

    for (sampleArray = mem->virt_sarray_list; sampleArray != NULL; sampleArray = sampleArray->next)
    {
        if (!sampleArray->mem_buffer)
        {
            heights = ((long)sampleArray->rows_in_array - 1) / (long)sampleArray->maxaccess + 1;
            if (heights <= maxHeights)
                sampleArray->rows_in_mem = sampleArray->rows_in_array;
            else
            {
                sampleArray->rows_in_mem = (JDIMENSION)(maxHeights * (long)sampleArray->maxaccess);
                jpeg_open_backing_store(cinfo, &sampleArray->backing_store,
                                        (long)sampleArray->rows_in_array * (long)sampleArray->samplesperrow * sizeof(JSAMPLE));
                sampleArray->b_s_open = TRUE;
            }
            sampleArray->mem_buffer = func_008A0280(cinfo, 1, sampleArray->samplesperrow, sampleArray->rows_in_mem);
            sampleArray->rowsperchunk = mem->last_rowsperchunk;
            sampleArray->cur_start_row = 0;
            sampleArray->first_undef_row = 0;
            sampleArray->dirty = FALSE;
        }
    }
    for (blockArray = mem->virt_barray_list; blockArray != NULL; blockArray = blockArray->next)
    {
        if (!blockArray->mem_buffer)
        {
            heights = ((long)blockArray->rows_in_array - 1) / (long)blockArray->maxaccess + 1;
            if (heights <= maxHeights)
                blockArray->rows_in_mem = blockArray->rows_in_array;
            else
            {
                blockArray->rows_in_mem = (JDIMENSION)(maxHeights * (long)blockArray->maxaccess);
                jpeg_open_backing_store(cinfo, &blockArray->backing_store,
                                        (long)blockArray->rows_in_array * (long)blockArray->blocksperrow * sizeof(JBLOCK));
                blockArray->b_s_open = TRUE;
            }
            blockArray->mem_buffer = func_008A03D0(cinfo, 1, blockArray->blocksperrow, blockArray->rows_in_mem);
            blockArray->rowsperchunk = mem->last_rowsperchunk;
            blockArray->cur_start_row = 0;
            blockArray->first_undef_row = 0;
            blockArray->dirty = FALSE;
        }
    }
}

extern "C" void jzero_far(void *, size_t);

// libjpeg access_virt_sarray. The existing overlay symbol is used by callers.
extern "C" JSAMPARRAY func_008A0C90(j_common_ptr cinfo, jvirt_sarray_ptr array,
                                                  JDIMENSION start, JDIMENSION count, boolean writable)
{
    JDIMENSION end = start + count;
    if (end > array->rows_in_array || count > array->maxaccess || array->mem_buffer == NULL)
    {
        cinfo->err->msg_code = JERR_BAD_VIRTUAL_ACCESS;
        cinfo->err->error_exit(cinfo);
    }

    if (start < array->cur_start_row || end > array->cur_start_row + array->rows_in_mem)
    {
        if (!array->b_s_open)
        {
            cinfo->err->msg_code = JERR_VIRTUAL_BUG;
            cinfo->err->error_exit(cinfo);
        }
        if (array->dirty)
        {
            jpeg_sarray_io(cinfo, array, TRUE);
            array->dirty = FALSE;
        }

        if (start > array->cur_start_row)
            array->cur_start_row = start;
        else
        {
            long first = (long)end - array->rows_in_mem;
            if (first < 0)
                first = 0;
            array->cur_start_row = (JDIMENSION)first;
        }
        jpeg_sarray_io(cinfo, array, FALSE);
    }

    if (array->first_undef_row < end)
    {
        JDIMENSION first;
        if (array->first_undef_row < start)
        {
            if (writable)
            {
                cinfo->err->msg_code = JERR_BAD_VIRTUAL_ACCESS;
                cinfo->err->error_exit(cinfo);
            }
            first = start;
        }
        else
            first = array->first_undef_row;

        if (writable)
            array->first_undef_row = end;

        if (array->pre_zero)
        {
            size_t bytesPerRow = array->samplesperrow * sizeof(JSAMPLE);
            first -= array->cur_start_row;
            end -= array->cur_start_row;
            while (first < end)
            {
                jzero_far(array->mem_buffer[first], bytesPerRow);
                ++first;
            }
        }
        else if (!writable)
        {
            cinfo->err->msg_code = JERR_BAD_VIRTUAL_ACCESS;
            cinfo->err->error_exit(cinfo);
        }
    }

    if (writable)
        array->dirty = TRUE;
    return array->mem_buffer + (start - array->cur_start_row);
}

// libjpeg access_virt_barray. The existing overlay symbol is used by callers.
extern "C" JBLOCKARRAY func_008A0F00(j_common_ptr cinfo, jvirt_barray_ptr array,
                                                  JDIMENSION start, JDIMENSION count, boolean writable)
{
    JDIMENSION end = start + count;
    if (end > array->rows_in_array || count > array->maxaccess || array->mem_buffer == NULL)
    {
        cinfo->err->msg_code = JERR_BAD_VIRTUAL_ACCESS;
        cinfo->err->error_exit(cinfo);
    }

    if (start < array->cur_start_row || end > array->cur_start_row + array->rows_in_mem)
    {
        if (!array->b_s_open)
        {
            cinfo->err->msg_code = JERR_VIRTUAL_BUG;
            cinfo->err->error_exit(cinfo);
        }
        if (array->dirty)
        {
            jpeg_barray_io(cinfo, array, TRUE);
            array->dirty = FALSE;
        }

        if (start > array->cur_start_row)
            array->cur_start_row = start;
        else
        {
            long first = (long)end - array->rows_in_mem;
            if (first < 0)
                first = 0;
            array->cur_start_row = (JDIMENSION)first;
        }
        jpeg_barray_io(cinfo, array, FALSE);
    }

    if (array->first_undef_row < end)
    {
        JDIMENSION first;
        if (array->first_undef_row < start)
        {
            if (writable)
            {
                cinfo->err->msg_code = JERR_BAD_VIRTUAL_ACCESS;
                cinfo->err->error_exit(cinfo);
            }
            first = start;
        }
        else
            first = array->first_undef_row;

        if (writable)
            array->first_undef_row = end;

        if (array->pre_zero)
        {
            size_t bytesPerRow = array->blocksperrow * sizeof(JBLOCK);
            first -= array->cur_start_row;
            end -= array->cur_start_row;
            while (first < end)
            {
                jzero_far(array->mem_buffer[first], bytesPerRow);
                ++first;
            }
        }
        else if (!writable)
        {
            cinfo->err->msg_code = JERR_BAD_VIRTUAL_ACCESS;
            cinfo->err->error_exit(cinfo);
        }
    }

    if (writable)
        array->dirty = TRUE;
    return array->mem_buffer + (start - array->cur_start_row);
}

extern "C" void jpeg_free_pool(j_common_ptr cinfo, int pool)
{
    jpeg_memory_manager *mem = reinterpret_cast<jpeg_memory_manager *>(cinfo->mem);
    if (pool < 0 || pool >= 2)
    {
        cinfo->err->msg_code = JERR_BAD_POOL_ID;
        cinfo->err->msg_parm.i[0] = pool;
        cinfo->err->error_exit(cinfo);
    }

    if (pool == 1)
    {
        for (jvirt_sarray_ptr array = mem->virt_sarray_list; array != NULL; array = array->next)
        {
            if (array->b_s_open)
            {
                array->b_s_open = FALSE;
                array->backing_store.close_backing_store(cinfo, &array->backing_store);
            }
        }
        mem->virt_sarray_list = NULL;
        for (jvirt_barray_ptr array = mem->virt_barray_list; array != NULL; array = array->next)
        {
            if (array->b_s_open)
            {
                array->b_s_open = FALSE;
                array->backing_store.close_backing_store(cinfo, &array->backing_store);
            }
        }
        mem->virt_barray_list = NULL;
    }

    jpeg_pool_header *large = mem->large_list[pool];
    mem->large_list[pool] = NULL;
    while (large)
    {
        jpeg_pool_header *next = large->next;
        size_t bytes = large->bytes_used + large->bytes_left + sizeof(jpeg_pool_header);
        jpeg_free_large(cinfo, large, bytes);
        mem->total_space_allocated -= bytes;
        large = next;
    }

    jpeg_pool_header *small = mem->small_list[pool];
    mem->small_list[pool] = NULL;
    while (small)
    {
        jpeg_pool_header *next = small->next;
        size_t bytes = small->bytes_used + small->bytes_left + sizeof(jpeg_pool_header);
        jpeg_free_small(cinfo, small, bytes);
        mem->total_space_allocated -= bytes;
        small = next;
    }
}

extern "C" void jpeg_self_destruct(j_common_ptr cinfo)
{
    for (int pool = 1; pool >= 0; --pool)
        jpeg_free_pool(cinfo, pool);
    jpeg_free_small(cinfo, cinfo->mem, sizeof(jpeg_memory_manager));
    cinfo->mem = NULL;
    jpeg_mem_term(cinfo);
}

// The two strings are in main's small-data segment (0x0066A8B0 and 0x0066A8B8).
extern char jpegMemoryEnvName[8];
extern char jpegMemoryEnvFormat[6];

// libjpeg jinit_memory_mgr. Keep the existing overlay symbol used by the decompressor.
extern "C" void func_008A13B0(j_common_ptr cinfo)
{
    cinfo->mem = NULL;
    long memoryLimit = jpeg_mem_init(cinfo);

    jpeg_memory_manager *mem = static_cast<jpeg_memory_manager *>(jpeg_get_small(cinfo, sizeof(jpeg_memory_manager)));
    if (!mem)
    {
        jpeg_mem_term(cinfo);
        cinfo->err->msg_code = JERR_OUT_OF_MEMORY;
        cinfo->err->msg_parm.i[0] = 0;
        cinfo->err->error_exit(cinfo);
    }

    mem->pub.alloc_small = jpeg_alloc_small;
    mem->pub.alloc_large = jpeg_alloc_large;
    mem->pub.alloc_sarray = func_008A0280;
    mem->pub.alloc_barray = func_008A03D0;
    mem->pub.request_virt_sarray = jpeg_request_virt_sarray;
    mem->pub.request_virt_barray = jpeg_request_virt_barray;
    mem->pub.realize_virt_arrays = func_008A06D0;
    mem->pub.access_virt_sarray = func_008A0C90;
    mem->pub.access_virt_barray = func_008A0F00;
    mem->pub.free_pool = jpeg_free_pool;
    mem->pub.self_destruct = jpeg_self_destruct;
    mem->pub.max_alloc_chunk = 1000000000;
    mem->pub.max_memory_to_use = memoryLimit;

    for (int pool = 1; pool >= 0; --pool)
    {
        mem->small_list[pool] = NULL;
        mem->large_list[pool] = NULL;
    }
    mem->virt_sarray_list = NULL;
    mem->virt_barray_list = NULL;
    mem->total_space_allocated = sizeof(jpeg_memory_manager);
    cinfo->mem = &mem->pub;

    const char *limit;
    if ((limit = getenv(jpegMemoryEnvName)) != NULL)
    {
        char suffix = 'x';
        if (sscanf(limit, jpegMemoryEnvFormat, &memoryLimit, &suffix) > 0)
        {
            if (suffix == 'm' || suffix == 'M')
                memoryLimit *= 1000;
            mem->pub.max_memory_to_use = memoryLimit * 1000;
        }
    }
}

// libjpeg jpeg_destroy. Existing overlay callers use this symbol directly.
extern "C" void func_00895160(j_common_ptr cinfo)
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

extern "C" void jpeg_add_quant_table(j_compress_ptr cinfo, int tableIndex, const unsigned int *basicTable,
                                     int scale, boolean forceBaseline)
{
    enum
    {
        CSTATE_START = 100,
        JERR_BAD_STATE = 20,
        JERR_DQT_INDEX = 31,
    };

    if (cinfo->global_state != CSTATE_START)
    {
        cinfo->err->msg_code = JERR_BAD_STATE;
        cinfo->err->msg_parm.i[0] = cinfo->global_state;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }
    if (tableIndex < 0 || tableIndex >= NUM_QUANT_TBLS)
    {
        cinfo->err->msg_code = JERR_DQT_INDEX;
        cinfo->err->msg_parm.i[0] = tableIndex;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
    }

    JQUANT_TBL *&table = cinfo->quant_tbl_ptrs[tableIndex];
    if (!table)
        table = jpeg_alloc_quant_table(reinterpret_cast<j_common_ptr>(cinfo));

    for (int i = 0; i < 64; ++i)
    {
        long value = ((long)basicTable[i] * scale + 50L) / 100L;
        if (value <= 0)
            value = 1;
        if (value > 32767)
            value = 32767;
        if (forceBaseline && value > 255)
            value = 255;
        table->quantval[i] = (unsigned short)value;
    }
    table->sent_table = FALSE;
}

// libjpeg jpeg_abort. Existing overlay callers use this symbol directly.
extern "C" void func_00895100(j_common_ptr cinfo)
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
