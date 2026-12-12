// The PS2 libjpeg ABI used by the game wrappers and compressor lifecycle code.
// Fields are named where the game reads or writes them.
#pragma once


#include <stddef.h>

// returned in al and tested with test al, al: Windows' unsigned char, not an int
typedef unsigned char boolean;
typedef unsigned char JSAMPLE;
typedef JSAMPLE *JSAMPROW;
typedef JSAMPROW *JSAMPARRAY;
typedef JSAMPARRAY *JSAMPIMAGE;
typedef unsigned int JDIMENSION;
typedef unsigned char JOCTET;

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

#define JPEG_LIB_VERSION 62
#define JPEG_HEADER_OK 1

enum J_COLOR_SPACE
{
    JCS_UNKNOWN = 0,
    JCS_GRAYSCALE = 1,
    JCS_RGB = 2,
    JCS_YCbCr = 3,
    JCS_CMYK = 4,
    JCS_YCCK = 5,
};

enum J_DCT_METHOD
{
    JDCT_ISLOW = 0,
    JDCT_IFAST = 1,
    JDCT_FLOAT = 2,
};

enum J_DITHER_MODE
{
    JDITHER_NONE = 0,
    JDITHER_ORDERED = 1,
    JDITHER_FS = 2,
};

struct jpeg_common_struct;
struct JQUANT_TBL;
// 0x54-byte stride in jpeg_set_colorspace at 0x00895CC0.
struct jpeg_component_info
{
    int component_id;
    int component_index;
    int h_samp_factor;
    int v_samp_factor;
    int quant_tbl_no;
    int dc_tbl_no;
    int ac_tbl_no;
    JDIMENSION width_in_blocks;
    JDIMENSION height_in_blocks;
    int DCT_scaled_size;
    JDIMENSION downsampled_width;
    JDIMENSION downsampled_height;
    boolean component_needed;
    char pad31[3];
    int MCU_width;
    int MCU_height;
    int MCU_blocks;
    int MCU_sample_width;
    int last_col_width;
    int last_row_height;
    JQUANT_TBL *quant_table;
    void *dct_table;
};

struct jpeg_scan_info;
struct jpeg_marker_struct;
struct jpeg_c_prep_controller;
struct jpeg_color_converter;
typedef jpeg_common_struct *j_common_ptr;

struct jpeg_compress_struct;
struct jpeg_decompress_struct;
typedef jpeg_compress_struct *j_compress_ptr;
typedef jpeg_decompress_struct *j_decompress_ptr;

struct jpeg_input_controller
{
    int (*consume_input)(j_decompress_ptr);
    void (*reset_input_controller)(j_decompress_ptr);
    void (*start_input_pass)(j_decompress_ptr);
    void (*finish_input_pass)(j_decompress_ptr);
    boolean has_multiple_scans;
    boolean eoi_reached;
};

struct jpeg_downsampler
{
    void (*start_pass)(j_compress_ptr);
    void (*downsample)(j_compress_ptr, JSAMPIMAGE, JDIMENSION, JSAMPIMAGE, JDIMENSION);
    boolean need_context_rows;
};

typedef short JBLOCK[64];
typedef JBLOCK **JBLOCKARRAY;

struct jvirt_sarray_control;
struct jvirt_barray_control;

typedef jvirt_sarray_control *jvirt_sarray_ptr;
typedef jvirt_barray_control *jvirt_barray_ptr;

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

struct jpeg_d_coef_controller
{
    void (*start_input_pass)(j_decompress_ptr);
    int (*consume_data)(j_decompress_ptr);
    void (*start_output_pass)(j_decompress_ptr);
    int (*decompress_data)(j_decompress_ptr, JSAMPIMAGE);
    jvirt_barray_ptr *coef_arrays;
};

struct jpeg_entropy_decoder
{
    void (*start_pass)(j_decompress_ptr);
    boolean (*decode_mcu)(j_decompress_ptr, JBLOCK **);
    boolean insufficient_data;
};

typedef void (*InverseDct)(j_decompress_ptr, jpeg_component_info *, short *, JSAMPARRAY, JDIMENSION);

struct jpeg_inverse_dct
{
    void (*start_pass)(j_decompress_ptr);
    InverseDct inverse_DCT[4];
};

struct jpeg_d_main_controller
{
    void (*start_pass)(j_decompress_ptr, int);
    void (*process_data)(j_decompress_ptr, JSAMPARRAY, JDIMENSION *, JDIMENSION);
};

struct jpeg_d_post_controller
{
    void (*start_pass)(j_decompress_ptr, int);
    void (*post_process_data)(j_decompress_ptr, JSAMPIMAGE, JDIMENSION *, JDIMENSION,
                              JSAMPARRAY, JDIMENSION *, JDIMENSION);
};

struct jpeg_upsampler
{
    void (*start_pass)(j_decompress_ptr);
    void (*upsample)(j_decompress_ptr, JSAMPIMAGE, JDIMENSION *, JDIMENSION,
                     JSAMPARRAY, JDIMENSION *, JDIMENSION);
    boolean need_context_rows;
};

struct jpeg_marker_reader
{
    void (*reset_marker_reader)(j_decompress_ptr);
    int (*read_markers)(j_decompress_ptr);
    boolean (*read_restart_marker)(j_decompress_ptr);
    boolean saw_SOI;
    boolean saw_SOF;
    int next_restart_num;
    unsigned int discarded_bytes;
};

// The PS2 jpeg_std_error at 0x0089F810 initializes fields through offset 0x88.
struct jpeg_error_mgr
{
    void (*error_exit)(j_common_ptr cinfo);
    void (*emit_message)(j_common_ptr cinfo, int messageLevel);
    void (*output_message)(j_common_ptr cinfo);
    void (*format_message)(j_common_ptr cinfo, char *buffer);
    void (*reset_error_mgr)(j_common_ptr cinfo);
    int msg_code;
    union
    {
        int i[8];
        char s[80];
    } msg_parm;
    int trace_level;
    long num_warnings;
    const char *const *jpeg_message_table;
    int last_jpeg_message;
    const char *const *addon_message_table;
    int first_addon_message;
    int last_addon_message;
};

struct jpeg_destination_mgr
{
    JOCTET *next_output_byte;
    size_t free_in_buffer;
    void (*init_destination)(j_compress_ptr cinfo);
    boolean (*empty_output_buffer)(j_compress_ptr cinfo);
    void (*term_destination)(j_compress_ptr cinfo);
};

struct jpeg_source_mgr
{
    const JOCTET *next_input_byte;
    size_t bytes_in_buffer;
    void (*init_source)(j_decompress_ptr cinfo);
    boolean (*fill_input_buffer)(j_decompress_ptr cinfo);
    void (*skip_input_data)(j_decompress_ptr cinfo, long num_bytes);
    boolean (*resync_to_restart)(j_decompress_ptr cinfo, int desired);
    void (*term_source)(j_decompress_ptr cinfo);
};

struct jpeg_decomp_master
{
    void (*prepare_for_output_pass)(j_decompress_ptr);
    void (*finish_output_pass)(j_decompress_ptr);
    boolean is_dummy_pass;
};

struct jpeg_color_deconverter
{
    void (*start_pass)(j_decompress_ptr);
    void (*color_convert)(j_decompress_ptr, JSAMPIMAGE, JDIMENSION, JSAMPARRAY, int);
};

struct jpeg_color_quantizer
{
    void (*start_pass)(j_decompress_ptr, boolean);
    void (*color_quantize)(j_decompress_ptr, JSAMPARRAY, JSAMPARRAY, int);
    void (*finish_pass)(j_decompress_ptr);
};

struct jpeg_progress_mgr
{
    void (*progress_monitor)(j_common_ptr cinfo);
    long long pass_counter;
    long long pass_limit;
    int completed_passes;
    int total_passes;
};

struct jpeg_comp_master
{
    void (*prepare_for_pass)(j_compress_ptr cinfo);
    void (*pass_startup)(j_compress_ptr cinfo);
    void (*finish_pass)(j_compress_ptr cinfo);
    boolean call_pass_startup;
    boolean is_last_pass;
};

enum J_BUF_MODE
{
    JBUF_PASS_THRU,
    JBUF_SAVE_SOURCE,
    JBUF_CRANK_DEST,
    JBUF_SAVE_AND_PASS,
};

struct jpeg_c_prep_controller
{
    void (*start_pass)(j_compress_ptr, J_BUF_MODE);
    void (*pre_process_data)(j_compress_ptr, JSAMPARRAY, JDIMENSION *, JDIMENSION, JSAMPIMAGE, JDIMENSION *, JDIMENSION);
};

struct jpeg_color_converter
{
    void (*start_pass)(j_compress_ptr);
    void (*color_convert)(j_compress_ptr, JSAMPARRAY, JSAMPIMAGE, JDIMENSION, int);
};

struct jpeg_c_main_controller
{
    void (*start_pass)(j_compress_ptr, J_BUF_MODE);
    void (*process_data)(j_compress_ptr, JSAMPARRAY, JDIMENSION *, JDIMENSION);
};

struct jpeg_forward_dct
{
    void (*start_pass)(j_compress_ptr);
    void (*forward_DCT)(j_compress_ptr, jpeg_component_info *, JSAMPARRAY, JBLOCK *, JDIMENSION, JDIMENSION, JDIMENSION);
};

struct jpeg_entropy_encoder
{
    void (*start_pass)(j_compress_ptr, boolean);
    boolean (*encode_mcu)(j_compress_ptr, JBLOCK **);
    void (*finish_pass)(j_compress_ptr);
};

struct jpeg_c_coef_controller
{
    void (*start_pass)(j_compress_ptr, J_BUF_MODE);
    boolean (*compress_data)(j_compress_ptr cinfo, JSAMPIMAGE input_buf);
};

struct jpeg_marker_writer
{
    void (*write_file_header)(j_compress_ptr);
    void (*write_frame_header)(j_compress_ptr);
    void (*write_scan_header)(j_compress_ptr);
    void (*write_file_trailer)(j_compress_ptr cinfo);
};

enum
{
    NUM_QUANT_TBLS = 4,
    NUM_HUFF_TBLS = 4,
};

struct JQUANT_TBL
{
    unsigned short quantval[64];
    boolean sent_table;
};

struct JHUFF_TBL
{
    unsigned char bits[17];
    unsigned char huffval[256];
    boolean sent_table;
};

// 0x168 bytes
struct jpeg_compress_struct
{
    jpeg_error_mgr *err;
    jpeg_memory_mgr *mem;
    jpeg_progress_mgr *progress;
    void *client_data;
    boolean is_decompressor;
    char pad11[3];
    int global_state;
    jpeg_destination_mgr *dest;
    JDIMENSION image_width;
    JDIMENSION image_height;
    int input_components;
    J_COLOR_SPACE in_color_space;
    char pad2c[4];
    double input_gamma;
    int data_precision;
    int num_components;
    J_COLOR_SPACE jpeg_color_space;
    jpeg_component_info *comp_info;
    JQUANT_TBL *quant_tbl_ptrs[NUM_QUANT_TBLS];
    JHUFF_TBL *dc_huff_tbl_ptrs[NUM_HUFF_TBLS];
    JHUFF_TBL *ac_huff_tbl_ptrs[NUM_HUFF_TBLS];
    unsigned char arith_dc_L[16];
    unsigned char arith_dc_U[16];
    unsigned char arith_ac_K[16];
    int num_scans;
    const struct jpeg_scan_info *scan_info;
    boolean raw_data_in;
    boolean arith_code;
    boolean optimize_coding;
    boolean CCIR601_sampling;
    int smoothing_factor;
    J_DCT_METHOD dct_method;
    unsigned int restart_interval;
    int restart_in_rows;
    boolean write_JFIF_header;
    unsigned char JFIF_major_version;
    unsigned char JFIF_minor_version;
    unsigned char density_unit;
    unsigned short X_density;
    unsigned short Y_density;
    boolean write_Adobe_marker;
    char padcd[3];
    JDIMENSION next_scanline;
    boolean progressive_mode;
    char padd5[3];
    int max_h_samp_factor;
    int max_v_samp_factor;
    JDIMENSION total_iMCU_rows;
    int comps_in_scan;
    jpeg_component_info *cur_comp_info[4];
    JDIMENSION MCUs_per_row;
    JDIMENSION MCU_rows_in_scan;
    int blocks_in_MCU;
    int MCU_membership[10];
    int Ss, Se, Ah, Al;
    jpeg_comp_master *master;
    jpeg_c_main_controller *main;
    jpeg_c_prep_controller *prep;
    jpeg_c_coef_controller *coef;
    jpeg_marker_writer *marker;
    jpeg_color_converter *cconvert;
    jpeg_downsampler *downsample;
    jpeg_forward_dct *fdct;
    jpeg_entropy_encoder *entropy;
    jpeg_scan_info *script_space;
    char pad164[4];
};

// 0x1b0 bytes
struct jpeg_decompress_struct
{
    jpeg_error_mgr *err;
    jpeg_memory_mgr *mem;
    jpeg_progress_mgr *progress;
    void *client_data;
    boolean is_decompressor;
    char pad11[3];
    int global_state;
    jpeg_source_mgr *src;
    JDIMENSION image_width;
    JDIMENSION image_height;
    int num_components;
    J_COLOR_SPACE jpeg_color_space;
    J_COLOR_SPACE out_color_space;
    unsigned int scale_num;
    unsigned int scale_denom;
    double output_gamma;
    boolean buffered_image;
    boolean raw_data_out;
    char pad42[2];
    J_DCT_METHOD dct_method;
    boolean do_fancy_upsampling;
    boolean do_block_smoothing;
    boolean quantize_colors;
    char pad4b;
    J_DITHER_MODE dither_mode;
    boolean two_pass_quantize;
    char pad51[3];
    int desired_number_of_colors;
    boolean enable_1pass_quant;
    boolean enable_external_quant;
    boolean enable_2pass_quant;
    char pad5b;
    JDIMENSION output_width;
    JDIMENSION output_height;
    int out_color_components;
    int output_components;
    int rec_outbuf_height;
    char pad70[4];
    JSAMPARRAY colormap;
    JDIMENSION output_scanline;
    int input_scan_number;
    JDIMENSION input_iMCU_row;
    int output_scan_number;
    JDIMENSION output_iMCU_row;
    int (*coef_bits)[64];
    JQUANT_TBL *quant_tbl_ptrs[NUM_QUANT_TBLS];
    JHUFF_TBL *dc_huff_tbl_ptrs[NUM_HUFF_TBLS];
    JHUFF_TBL *ac_huff_tbl_ptrs[NUM_HUFF_TBLS];
    int data_precision;
    jpeg_component_info *comp_info;
    boolean progressive_mode;
    boolean arith_code;
    unsigned char arith_dc_L[16];
    unsigned char arith_dc_U[16];
    unsigned char arith_ac_K[16];
    char padfa[2];
    unsigned int restart_interval;
    boolean saw_JFIF_marker;
    unsigned char JFIF_major_version;
    unsigned char JFIF_minor_version;
    unsigned char density_unit;
    unsigned short X_density;
    unsigned short Y_density;
    boolean saw_Adobe_marker;
    unsigned char Adobe_transform;
    boolean CCIR601_sampling;
    char pad10b;
    jpeg_marker_struct *marker_list;  // 0x10c, cleared by jpeg_abort at 0x00895138
    int max_h_samp_factor;
    int max_v_samp_factor;
    int min_DCT_scaled_size;
    JDIMENSION total_iMCU_rows;
    JSAMPLE *sample_range_limit;
    int comps_in_scan;
    jpeg_component_info *cur_comp_info[4];
    JDIMENSION MCUs_per_row;
    JDIMENSION MCU_rows_in_scan;
    int blocks_in_MCU;
    int MCU_membership[10];
    int Ss, Se, Ah, Al;
    int unread_marker;
    struct jpeg_decomp_master *master;
    jpeg_d_main_controller *main;
    jpeg_d_coef_controller *coef;
    jpeg_d_post_controller *post;
    struct jpeg_input_controller *inputctl;
    jpeg_marker_reader *marker;
    jpeg_entropy_decoder *entropy;
    jpeg_inverse_dct *idct;
    jpeg_upsampler *upsample;
    struct jpeg_color_deconverter *cconvert;
    jpeg_color_quantizer *cquantize;
    char pad1ac[4];
};

jpeg_error_mgr *jpeg_std_error(jpeg_error_mgr *err);
void jpeg_CreateCompress(j_compress_ptr cinfo, int version, size_t structsize);
void jpeg_CreateDecompress(j_decompress_ptr cinfo, int version, size_t structsize);
void jpeg_destroy_compress(j_compress_ptr cinfo);
void jpeg_suppress_tables(j_compress_ptr cinfo, boolean suppress);
void jpeg_destroy_decompress(j_decompress_ptr cinfo);
void jpeg_set_defaults(j_compress_ptr cinfo);
void jpeg_start_compress(j_compress_ptr cinfo, boolean write_all_tables);
JDIMENSION jpeg_write_scanlines(j_compress_ptr cinfo, JSAMPARRAY scanlines, JDIMENSION num_lines);
void jpeg_finish_compress(j_compress_ptr cinfo);
int jpeg_read_header(j_decompress_ptr cinfo, boolean require_image);
int jpeg_start_decompress(j_decompress_ptr cinfo);
JDIMENSION jpeg_read_scanlines(j_decompress_ptr cinfo, JSAMPARRAY scanlines, JDIMENSION max_lines);
boolean jpeg_finish_decompress(j_decompress_ptr cinfo);
boolean jpeg_resync_to_restart(j_decompress_ptr cinfo, int desired);

#define jpeg_create_compress(cinfo) jpeg_CreateCompress((cinfo), JPEG_LIB_VERSION, sizeof(jpeg_compress_struct))
#define jpeg_create_decompress(cinfo) jpeg_CreateDecompress((cinfo), JPEG_LIB_VERSION, sizeof(jpeg_decompress_struct))

