#ifndef MPEG_DECODER_CALLBACKS_H
#define MPEG_DECODER_CALLBACKS_H

#include <libmpeg.h>

int _sceMpegDispatchMpegCallback(sceMpeg *mpeg, sceMpegCbData *payload);
int _sceMpegDispatchMpegCbNodata(sceMpeg *mpeg);

#endif
