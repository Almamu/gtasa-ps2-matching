typedef struct MpegExtensionState MpegExtensionState;

extern void _sceMpegError(MpegExtensionState *, const char *);

static const char sequenceScalableError[] = "_sequenceScalableExtension() is not implemented";
static const char unknownExtensionError[] = "Unknown Extension";
static const char pictureSpatialScalableError[] = "_pictureSpatialScalableExtension is not supported";
static const char pictureTemporalScalableError[] = "_pictureTemporalScalableExtension is not supported";

void _sequenceScalableExtension(MpegExtensionState *state)
{
    _sceMpegError(state, sequenceScalableError);
}

void _unknown_extension(MpegExtensionState *state)
{
    _sceMpegError(state, unknownExtensionError);
}

void _pictureSpatialScalableExtension(MpegExtensionState *state)
{
    _sceMpegError(state, pictureSpatialScalableError);
}

void _pictureTemporalScalableExtension(MpegExtensionState *state)
{
    _sceMpegError(state, pictureTemporalScalableError);
}
