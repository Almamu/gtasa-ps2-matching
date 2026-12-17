#include "jpeglib.h"

#include <stdio.h>
#include <stdlib.h>

struct jpeg_common_struct
{
    jpeg_error_mgr *err;
    jpeg_memory_mgr *mem;
    jpeg_progress_mgr *progress;
    void *client_data;
    boolean is_decompressor;
    int global_state;
};

extern "C" void func_00895160(j_common_ptr cinfo);

const int JpegErrorMessageCapacity = 200;

// The output format string lives in main small data at 0x0066A8A8.
extern char jpegErrorOutputFormat[4];

extern "C" void jpeg_error_exit(j_common_ptr cinfo)
{
    cinfo->err->output_message(cinfo);
    func_00895160(cinfo);
    exit(EXIT_FAILURE);
}

extern "C" void jpeg_output_message(j_common_ptr cinfo)
{
    char message[JpegErrorMessageCapacity];
    cinfo->err->format_message(cinfo, message);
    fprintf(stderr, jpegErrorOutputFormat, message);
}

extern "C" void jpeg_emit_message(j_common_ptr cinfo, int level)
{
    jpeg_error_mgr *error = cinfo->err;
    if (level < 0)
    {
        if (error->num_warnings == 0 || error->trace_level >= 3)
            error->output_message(cinfo);
        ++error->num_warnings;
    }
    else if (error->trace_level >= level)
        error->output_message(cinfo);
}

extern "C" void jpeg_format_message(j_common_ptr cinfo, char *message)
{
    jpeg_error_mgr *error = cinfo->err;
    int code = error->msg_code;
    const char *format = NULL;

    if (code > 0 && code <= error->last_jpeg_message)
        format = error->jpeg_message_table[code];
    else if (error->addon_message_table && code >= error->first_addon_message && code <= error->last_addon_message)
        format = error->addon_message_table[code - error->first_addon_message];

    if (!format)
    {
        error->msg_parm.i[0] = code;
        format = error->jpeg_message_table[0];
    }

    unsigned char character;
    const char *cursor = format;
    bool usesString = false;
    while ((character = *cursor++) != '\0')
    {
        if (character == '%')
        {
            if (*cursor == 's')
                usesString = true;
            break;
        }
    }

    if (usesString)
        sprintf(message, format, error->msg_parm.s);
    else
        sprintf(message, format, error->msg_parm.i[0], error->msg_parm.i[1], error->msg_parm.i[2],
                error->msg_parm.i[3], error->msg_parm.i[4], error->msg_parm.i[5], error->msg_parm.i[6],
                error->msg_parm.i[7]);
}

extern "C" void jpeg_reset_error_mgr(j_common_ptr cinfo)
{
    cinfo->err->num_warnings = 0;
    cinfo->err->msg_code = 0;
}

// the PS2's message table: only the first of libjpeg's messages (jerror.h's JMSG_NOMESSAGE is "Bogus message code
// %d"), and the NULL that ends it
extern const char *const jpegMessageTable[2] = {"No errors", NULL};

jpeg_error_mgr *jpeg_std_error(jpeg_error_mgr *error)
{
    error->error_exit = jpeg_error_exit;
    error->emit_message = jpeg_emit_message;
    error->output_message = jpeg_output_message;
    error->format_message = jpeg_format_message;
    error->reset_error_mgr = jpeg_reset_error_mgr;
    error->trace_level = 0;
    error->num_warnings = 0;
    error->msg_code = 0;
    error->jpeg_message_table = jpegMessageTable;
    error->last_jpeg_message = 1;
    error->addon_message_table = NULL;
    error->first_addon_message = 0;
    error->last_addon_message = 0;
    return error;
}
