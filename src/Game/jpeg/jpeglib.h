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
struct jpeg_memory_mgr;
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
    char pad1c[0x38];
};

struct jpeg_scan_info;
struct jpeg_marker_struct;
typedef jpeg_common_struct *j_common_ptr;

struct jpeg_compress_struct;
struct jpeg_decompress_struct;
typedef jpeg_compress_struct *j_compress_ptr;
typedef jpeg_decompress_struct *j_decompress_ptr;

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

struct jpeg_progress_mgr
{
    void (*progress_monitor)(j_common_ptr cinfo);
    long long pass_counter;
    long long pass_limit;
};

struct jpeg_comp_master
{
    void (*prepare_for_pass)(j_compress_ptr cinfo);
    void (*pass_startup)(j_compress_ptr cinfo);
    void (*finish_pass)(j_compress_ptr cinfo);
    boolean call_pass_startup;
    boolean is_last_pass;
};

struct jpeg_c_coef_controller
{
    char pad0[4];
    boolean (*compress_data)(j_compress_ptr cinfo, JSAMPIMAGE input_buf);
};

struct jpeg_marker_writer
{
    char pad0[0xc];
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
    char pad38[4];
    int num_components;
    J_COLOR_SPACE jpeg_color_space;
    jpeg_component_info *comp_info;
    JQUANT_TBL *quant_tbl_ptrs[NUM_QUANT_TBLS];
    JHUFF_TBL *dc_huff_tbl_ptrs[NUM_HUFF_TBLS];
    JHUFF_TBL *ac_huff_tbl_ptrs[NUM_HUFF_TBLS];
    char pad78[0x40];
    J_DCT_METHOD dct_method;
    char padbc[8];
    boolean write_JFIF_header;
    char padc5[7];
    boolean write_Adobe_marker;
    char padcd[3];
    JDIMENSION next_scanline;
    char padd4[0xc];
    JDIMENSION total_iMCU_rows;
    char pade4[0x58];
    jpeg_comp_master *master;
    char pad140[8];
    jpeg_c_coef_controller *coef;
    jpeg_marker_writer *marker;
    char pad150[0x10];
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
    char pad5b[5];
    JDIMENSION output_height;
    char pad64[0x10];
    JSAMPARRAY colormap;
    JDIMENSION output_scanline;
    int input_scan_number;
    JDIMENSION input_iMCU_row;
    int output_scan_number;
    char pad88[8];
    JQUANT_TBL *quant_tbl_ptrs[NUM_QUANT_TBLS];
    JHUFF_TBL *dc_huff_tbl_ptrs[NUM_HUFF_TBLS];
    JHUFF_TBL *ac_huff_tbl_ptrs[NUM_HUFF_TBLS];
    char padc0[4];
    jpeg_component_info *comp_info;
    char padc8[0x38];
    boolean saw_JFIF_marker;
    char pad101[7];
    boolean saw_Adobe_marker;
    unsigned char Adobe_transform;
    char pad10a[2];
    jpeg_marker_struct *marker_list;  // 0x10c, cleared by jpeg_abort at 0x00895138
    char pad110[0x70];
    struct jpeg_decomp_master *master;
    struct jpeg_d_main_controller *main;
    char pad188[8];
    struct jpeg_input_controller *inputctl;
    char pad194[0x1c];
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

