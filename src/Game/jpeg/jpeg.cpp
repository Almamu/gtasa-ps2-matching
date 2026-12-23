#include "jpeg.h"

#include <stdio.h>
#include <string.h>

#include "../Core/FileMgr.h"
#include "../SaveLoad/MemoryCardCalls.h"
#include "../FrontEnd/Frontend.h"
#include "../skeleton/skeleton.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (850560-850600, PC #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// libgraph's transfer packet occupies seven quadwords (0x008A3A00–0x008A3A70).
struct sceGsLoadImage
{
    RwUInt128 packet[7];
};

// The first word in each DMA channel is its control register.
struct sceDmaChan
{
    volatile uint32 chcr;
};

enum
{
    SCE_DMA_VIF1 = 1,
    SCE_DMA_GIF = 2,
    D_CHCR_STR_O = 8
};
char **g_tmp_buffer;

unsigned int g_tmp_buffer_size;

extern "C" void SyncDCache(void *start, void *end);

extern "C" int sceGsSyncPath(int mode, unsigned short timeout);

extern "C" sceDmaChan *sceDmaGetChan(int id);

extern "C" int sceGsSetDefLoadImage(sceGsLoadImage *pPacket, short basePointer, short bufferWidth, short pixelFormat,
                                     short x, short y, short width, short height);

extern "C" int sceGsExecLoadImage(sceGsLoadImage *pPacket, RwUInt128 *pPixels);

extern "C" void _rwDMAForceBufferSwap();

extern "C" int32 GetRasterGsBufferInfo(RwRaster *pRaster, int32 *pBufferWidth, int32 *pPixelFormat);

// defined last to first of the original's .bss (bd0160-c02b84): the precompiled header lays out the last defined first
unsigned int g_tmp_buffer_offset;
static unsigned char jpegBuffer[JPEG_BUFFER_SIZE];
static s_native gFileId;
static int32 gBufferId;
static __declspec(align(16)) uint8 gJPegScanline[JPEG_SCANLINE_BUFFER_SIZE];
// libgraph's store packet occupies seven quadwords (0x008A3980–0x008A39F0).
struct sceGsStoreImage
{
    RwUInt128 packet[7];
};
extern "C" int sceGsSetDefStoreImage(sceGsStoreImage *, short, short, short, short, short, short, short);
extern "C" int sceGsExecStoreImage(sceGsStoreImage *, RwUInt128 *);
#include <sky2.h>
// the GS transfer packets, on cache lines as the original's are (gJpegLoadImage 0x10 past gJpegStoreImage's end):
// they go to the GS by DMA, as basky.c's skyStoreImage does
static sceGsStoreImage gJpegStoreImage __attribute__((aligned(64)));  // 0x008A3980, invented name
static sceGsLoadImage gJpegLoadImage __attribute__((aligned(64)));  // 0x008A3A00, invented name

uint32 *pDst;

void InitSource(j_decompress_ptr cinfo)
{
}

void TermSource(j_decompress_ptr cinfo)
{
}

boolean BufferFillInputBuffer(j_decompress_ptr cinfo)
{
    int32 bytes = sizeof(jpegBuffer);  // unused: libGTASA's DWARF (190, const 204800)

    memcpy(jpegBuffer, FrontEndMenuManager.gallery_image_buffer + gBufferId, sizeof(jpegBuffer));

    cinfo->src->next_input_byte = jpegBuffer;
    cinfo->src->bytes_in_buffer = sizeof(jpegBuffer);

    gBufferId += sizeof(jpegBuffer);

    return TRUE;
}

void BufferSkipInputData(j_decompress_ptr cinfo, long int numBytes)
{
}

// the PS2's reads the memory card (JPEG.PM, 0x8A1B1C), and its skip seeks there (0x8A1B7C)
boolean HDFillInputBuffer(j_decompress_ptr cinfo)
{
    int32 bytes = McRead(gFileId, jpegBuffer, sizeof(jpegBuffer));

    if (bytes <= 0)
        return FALSE;

    cinfo->src->next_input_byte = jpegBuffer;
    cinfo->src->bytes_in_buffer = bytes;
    return TRUE;
}

void HDSkipInputData(j_decompress_ptr cinfo, long int numBytes)
{
    McSeek(gFileId, numBytes, SEEK_CUR);
}

void BufferInitDestination(j_compress_ptr cinfo)
{
    cinfo->dest->next_output_byte = jpegBuffer;
    cinfo->dest->free_in_buffer = sizeof(jpegBuffer);
}

// The buffer destination appends each full jpegBuffer to *g_tmp_buffer; once the caller's buffer would overflow,
// the data is dropped (the JPEG comes out truncated) rather than failing
boolean BufferEmptyOutputBuffer(j_compress_ptr cinfo)
{
    if (g_tmp_buffer_offset + sizeof(jpegBuffer) < g_tmp_buffer_size)
    {
        memcpy(*g_tmp_buffer + g_tmp_buffer_offset, jpegBuffer, sizeof(jpegBuffer));
        g_tmp_buffer_offset += sizeof(jpegBuffer);
    }

    cinfo->dest->next_output_byte = jpegBuffer;
    cinfo->dest->free_in_buffer = sizeof(jpegBuffer);
    return TRUE;
}

void BufferTermDestination(j_compress_ptr cinfo)
{
    int32 size = (int32)(cinfo->dest->next_output_byte - jpegBuffer);

    if (g_tmp_buffer_offset + size < g_tmp_buffer_size)
    {
        memcpy(*g_tmp_buffer + g_tmp_buffer_offset, jpegBuffer, size);
        // original bug: advances by the whole buffer, not the size bytes copied, so the size the caller gets back
        // is rounded up to a multiple of sizeof(jpegBuffer)
        g_tmp_buffer_offset += sizeof(jpegBuffer);
    }
}

void InitDestination(j_compress_ptr cinfo)
{
    cinfo->dest->next_output_byte = jpegBuffer;
    cinfo->dest->free_in_buffer = sizeof(jpegBuffer);
}

boolean HDEmptyOutputBuffer(j_compress_ptr cinfo)
{
    CFileMgr::Write(gFileId, (char *)jpegBuffer, sizeof(jpegBuffer));

    cinfo->dest->next_output_byte = jpegBuffer;
    cinfo->dest->free_in_buffer = sizeof(jpegBuffer);
    return TRUE;
}

void HDTermDestination(j_compress_ptr cinfo)
{
    int32 size = (int32)(cinfo->dest->next_output_byte - jpegBuffer);

    if (size > 0)
        CFileMgr::Write(gFileId, (char *)jpegBuffer, size);
}

// Read the framebuffer dimensions together before setting up the compressor. Helper name invented.
static inline void GetRasterDimensions(RwRaster *raster, int32 &width, int32 &height)
{
    width = RwRasterGetWidth(raster);
    height = RwRasterGetHeight(raster);
}

void JPegCompressScreen(RwCamera *pCamera, jpeg_destination_mgr &dest_mgr)
{
    int32 width, height;
    jpeg_compress_struct cinfo;
    jpeg_error_mgr jerr;

    RwRaster *pFrameBuffer = RwCameraGetRaster(pCamera);
    RwRaster *pGalleryRaster = GetGalleryRaster();
    GetRasterDimensions(pFrameBuffer, width, height);

    cinfo.err = jpeg_std_error(&jerr);
    jpeg_create_compress(&cinfo);

    cinfo.in_color_space = JCS_RGB;
    jpeg_set_defaults(&cinfo);

    cinfo.image_width = width;
    cinfo.image_height = height;
    cinfo.input_components = JPEG_BYTES_PER_PIXEL;
    cinfo.dct_method = JDCT_FLOAT;
    cinfo.dest = &dest_mgr;

    jpeg_start_compress(&cinfo, TRUE);

    _rwDMAForceBufferSwap();
    _rwDMAForceBufferSwap();

    int32 scanline = 0;
    int32 y;
    int32 basePointer;
    if (cinfo.next_scanline < cinfo.image_height)
    {
        sceGsStoreImage *pStoreImageEnd = &gJpegStoreImage + 1;
        do
        {
            uint8 *pScanBuffer;
            int32 rasterWidth;
            int32 pixelFormat;
            y = scanline++;
            basePointer = GetRasterGsBufferInfo(pGalleryRaster, &rasterWidth, &pixelFormat);

            sceGsSyncPath(0, 0xFFFF);
            SyncDCache(gJPegScanline, gJPegScanline + sizeof(gJPegScanline));
            sceGsSetDefStoreImage(&gJpegStoreImage, basePointer, rasterWidth >> 6, pixelFormat, 0, y, rasterWidth, 1);
            SyncDCache(&gJpegStoreImage, pStoreImageEnd);

            while ((sceDmaGetChan(SCE_DMA_VIF1)->chcr & (1 << D_CHCR_STR_O)))
            {
            }
            while ((sceDmaGetChan(SCE_DMA_GIF)->chcr & (1 << D_CHCR_STR_O)))
            {
            }
            sceGsSyncPath(0, 0xFFFF);

            if (sceGsExecStoreImage(&gJpegStoreImage, reinterpret_cast<RwUInt128 *>(gJPegScanline)) == -1)
                sceGsExecStoreImage(&gJpegStoreImage, reinterpret_cast<RwUInt128 *>(gJPegScanline));

            pScanBuffer = gJPegScanline;
            if (jpeg_write_scanlines(&cinfo, &pScanBuffer, 1) != 1)
                break;
        } while (cinfo.next_scanline < cinfo.image_height);
    }

    jpeg_finish_compress(&cinfo);
    jpeg_destroy_compress(&cinfo);
}

bool CopyCameraRasterScanlineToTexture(RwRaster *pRaster, int32 scanline, uint32 start_x, uint32 end_x)
{
    for (uint32 i = start_x; i < end_x; i++)
    {
        // RV: libGTASA declares rgb as a CRGBA (DWARF line 739; Android's CRGBA rgb(r, g, b, 255)); declared so, it
        // calls PC's out-of-line CRGBA::CRGBA(r, g, b, a) (7170c0), and PC's function makes no such call, so PC's
        // source didn't have it
        RwRGBA rgb = {gJPegScanline[i * JPEG_BYTES_PER_PIXEL], gJPegScanline[i * JPEG_BYTES_PER_PIXEL + 1],
                      gJPegScanline[i * JPEG_BYTES_PER_PIXEL + 2], 255};
        *pDst = RwRGBAToPixel(&rgb, RwRasterGetFormat(pRaster));
        pDst++;
    }

    return true;
}

void JPegCompressScreenToBuffer(RwCamera *pCamera, char **buffer, unsigned int *size)
{
    g_tmp_buffer = buffer;
    g_tmp_buffer_size = *size;
    g_tmp_buffer_offset = 0;

    jpeg_destination_mgr dest_mgr;

    dest_mgr.init_destination = BufferInitDestination;
    dest_mgr.empty_output_buffer = BufferEmptyOutputBuffer;
    dest_mgr.term_destination = BufferTermDestination;

    JPegCompressScreen(pCamera, dest_mgr);

    *size = g_tmp_buffer_offset;
}

bool8 JPegDecompressToRaster(RwRaster *pRaster, jpeg_source_mgr &src_mgr)
{
    jpeg_decompress_struct cinfo;
    jpeg_error_mgr jerr;

    cinfo.err = jpeg_std_error(&jerr);
    jpeg_create_decompress(&cinfo);
    cinfo.src = &src_mgr;

    if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK)
    {
        jpeg_destroy_decompress(&cinfo);
        return false;
    }

    cinfo.dct_method = JDCT_FLOAT;
    if (!static_cast<bool8>(jpeg_start_decompress(&cinfo)))
    {
        jpeg_destroy_decompress(&cinfo);
        return false;
    }

    _rwDMAForceBufferSwap();
    _rwDMAForceBufferSwap();

    int32 rasterY = 0;
    uint8 scanlineInBatch = 0;
    bool8 success = false;
    if (cinfo.output_scanline < cinfo.output_height)
    {
        sceGsLoadImage *pLoadImageEnd = &gJpegLoadImage + 1;
        do
        {
            uint8 *pBuffer = gJPegScanline;
            if (jpeg_read_scanlines(&cinfo, &pBuffer, 1) != 1)
            {
                success = false;
                break;
            }
            success = true;
            if (scanlineInBatch == 0)
            {
                int32 width = RwRasterGetWidth(pRaster);
                int32 bufferWidth, pixelFormat;
                int32 basePointer = GetRasterGsBufferInfo(pRaster, &bufferWidth, &pixelFormat);

                sceGsSyncPath(0, 0xFFFF);
                SyncDCache(gJPegScanline, gJPegScanline + sizeof(gJPegScanline));
                sceGsSetDefLoadImage(&gJpegLoadImage, basePointer, bufferWidth >> 6, pixelFormat, 0, rasterY, width, 1);
                SyncDCache(&gJpegLoadImage, pLoadImageEnd);

                while (sceDmaGetChan(SCE_DMA_VIF1)->chcr & (1 << D_CHCR_STR_O))
                {
                }
                while (sceDmaGetChan(SCE_DMA_GIF)->chcr & (1 << D_CHCR_STR_O))
                {
                }
                sceGsSyncPath(0, 0xFFFF);
                if (sceGsExecLoadImage(&gJpegLoadImage, reinterpret_cast<RwUInt128 *>(gJPegScanline)) == -1)
                    sceGsExecLoadImage(&gJpegLoadImage, reinterpret_cast<RwUInt128 *>(gJPegScanline));

                rasterY++;
            }
            if (++scanlineInBatch >= 1)
                scanlineInBatch = 0;
        } while (cinfo.output_scanline < cinfo.output_height);
    }

    if (success)
        jpeg_finish_decompress(&cinfo);

    jpeg_destroy_decompress(&cinfo);
    return success;
}

// The PS2's (JPEG.PM, 0x8A2210; our name): picture Index of the gallery's memory card file pFilename, each in a
// slot of JPEG_CARD_SLOT_SIZE bytes
// the directory, in 0x70 bytes: the game's string runs on in zeros up to the next constant (0x8A2410-0x8A2480; our name).
// Not const: the original has it in .data, after jerror's "No errors" and ahead of every file's .rodata
static char JpegCardDirectory[0x70] = "/BESLES-52541GTA50000";
#define JPEG_CARD_SLOT_SIZE 0x14000  // our name
bool8 JPegDecompressToVramFromMemoryCard(RwRaster *pRaster, const char *pFilename, int32 Index)
{
    jpeg_source_mgr src_mgr;

    if (McChangeDirectory(0, JpegCardDirectory) != sceMcResSucceed)
        return false;

    gFileId = McOpenFile(0, pFilename, SCE_RDONLY);
    if (gFileId < 0)
        return false;

    McSeek(gFileId, Index * JPEG_CARD_SLOT_SIZE, SEEK_SET);

    src_mgr.init_source = InitSource;
    src_mgr.fill_input_buffer = HDFillInputBuffer;
    if (src_mgr.fill_input_buffer == NULL)
    {
        McCloseFile(gFileId);
        return false;
    }
    src_mgr.skip_input_data = HDSkipInputData;
    src_mgr.resync_to_restart = jpeg_resync_to_restart;
    src_mgr.term_source = TermSource;

    if (!JPegDecompressToRaster(pRaster, src_mgr))
    {
        McCloseFile(gFileId);
        return false;
    }

    McCloseFile(gFileId);
    return true;
}

bool8 JPegDecompressToVramFromBuffer(RwRaster *pRaster, char **buffer)
{
    jpeg_source_mgr src_mgr;

    if (buffer == NULL)
        return false;

    gBufferId = 0;

    src_mgr.init_source = InitSource;
    src_mgr.fill_input_buffer = BufferFillInputBuffer;
    src_mgr.skip_input_data = BufferSkipInputData;
    src_mgr.resync_to_restart = jpeg_resync_to_restart;
    src_mgr.term_source = TermSource;

    JPegDecompressToRaster(pRaster, src_mgr);

    return true;
}

void JPegCompressScreenToFile(RwCamera *pCamera, const char *pFilename)
{
    jpeg_destination_mgr dest_mgr;

    gFileId = CFileMgr::OpenFile(pFilename, "wb");
    if (gFileId <= 0)
        return;

    dest_mgr.init_destination = InitDestination;
    dest_mgr.empty_output_buffer = HDEmptyOutputBuffer;
    dest_mgr.term_destination = HDTermDestination;

    JPegCompressScreen(pCamera, dest_mgr);

    CFileMgr::CloseFile(gFileId);
}
