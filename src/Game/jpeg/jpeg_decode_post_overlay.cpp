#include "jpeglib.h"

enum { JPOOL_IMAGE = 1, JERR_BAD_BUFFER_MODE = 4 };

struct jpeg_post_controller
{
    jpeg_d_post_controller pub;
    jvirt_sarray_ptr whole_image;
    JSAMPARRAY buffer;
    JDIMENSION strip_height;
    JDIMENSION starting_row;
    JDIMENSION next_row;
};

extern "C" void post_process_1pass(j_decompress_ptr, JSAMPIMAGE, JDIMENSION *, JDIMENSION,
                              JSAMPARRAY, JDIMENSION *, JDIMENSION);

extern "C" void start_pass_dpost(j_decompress_ptr cinfo, int mode)
{
    jpeg_post_controller *post = reinterpret_cast<jpeg_post_controller *>(cinfo->post);
    switch (mode)
    {
    case 0:
        if (cinfo->quantize_colors)
        {
            post->pub.post_process_data = post_process_1pass;
            if (post->buffer == NULL)
                post->buffer = cinfo->mem->access_virt_sarray(reinterpret_cast<j_common_ptr>(cinfo),
                                                           post->whole_image, 0, post->strip_height, TRUE);
        }
        else
            post->pub.post_process_data = cinfo->upsample->upsample;
        break;
    default:
        cinfo->err->msg_code = JERR_BAD_BUFFER_MODE;
        cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        break;
    }
    post->next_row = 0;
    post->starting_row = 0;
}

extern "C" void post_process_1pass(j_decompress_ptr cinfo, JSAMPIMAGE input, JDIMENSION *in_rows,
                              JDIMENSION input_available, JSAMPARRAY output, JDIMENSION *out_rows,
                              JDIMENSION output_available)
{
    jpeg_post_controller *post = reinterpret_cast<jpeg_post_controller *>(cinfo->post);
    JDIMENSION rows = output_available - *out_rows;
    JDIMENSION produced;
    if (rows > post->strip_height)
        rows = post->strip_height;
    produced = 0;
    cinfo->upsample->upsample(cinfo, input, in_rows, input_available, post->buffer, &produced, rows);
    cinfo->cquantize->color_quantize(cinfo, post->buffer, output + *out_rows, produced);
    *out_rows += produced;
}

extern "C" void jinit_d_post_controller(j_decompress_ptr cinfo, boolean need_full_buffer)
{
    jpeg_post_controller *post = static_cast<jpeg_post_controller *>(cinfo->mem->alloc_small(
        reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE, sizeof(jpeg_post_controller)));
    cinfo->post = &post->pub;
    post->pub.start_pass = start_pass_dpost;
    post->whole_image = NULL;
    post->buffer = NULL;
    if (cinfo->quantize_colors)
    {
        post->strip_height = cinfo->max_v_samp_factor;
        if (need_full_buffer)
        {
            cinfo->err->msg_code = JERR_BAD_BUFFER_MODE;
            cinfo->err->error_exit(reinterpret_cast<j_common_ptr>(cinfo));
        }
        else
            post->buffer = cinfo->mem->alloc_sarray(reinterpret_cast<j_common_ptr>(cinfo), JPOOL_IMAGE,
                         cinfo->output_width * cinfo->out_color_components, post->strip_height);
    }
}
