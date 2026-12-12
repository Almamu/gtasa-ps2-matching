#include <rpmatfx.h>

extern "C" RwStream *func_00332F40(RwStream *stream, const RwInt32 *data, RwUInt32 numBytes);
extern "C" RwStream *func_00332FE0(RwStream *stream, void *data, RwUInt32 numBytes);
extern "C" const RwTexture *RwTextureStreamWrite(const RwTexture *texture, RwStream *stream);
extern "C" RwUInt32 RwTextureStreamGetSize(const RwTexture *texture);
extern "C" RwTexture *func_0033BA40(RwStream *stream);
extern "C" RwError *func_003332A0(RwError *error);

enum { rwCHUNKHEADERSIZE = 12 };
const RwInt32 E_RW_NOERROR = 0x80000000;
const RwInt32 E_RW_READTEXMASK = 0x16;

RwStream *_rpMatFXStreamWriteTexture(RwStream *stream, const RwTexture *texture)
{
    RwBool present;

    present = (texture != NULL);

    if (!func_00332F40(stream, &present, sizeof(RwBool)))
        return NULL;

    if (present)
    {
        if (!RwTextureStreamWrite(texture, stream))
            return NULL;
    }

    return stream;
}

RwStream *_rpMatFXStreamReadTexture(RwStream *stream, RwTexture **texture)
{
    RwBool present;

    if (!func_00332FE0(stream, &present, sizeof(RwBool)))
        return NULL;

    if (present)
    {
        RwError err;

        if (!RwStreamFindChunk(stream, rwID_TEXTURE, NULL, NULL))
            return NULL;

        RwErrorGet(&err);

        *texture = func_0033BA40(stream);

        /* a texture that isn't found (or whose mask couldn't be read) isn't an error: the effect goes on without it */
        if (*texture == NULL)
        {
            RwErrorGet(&err);

            if (err.errorCode != E_RW_NOERROR && err.errorCode != E_RW_READTEXMASK)
            {
                func_003332A0(&err);
                return NULL;
            }
        }
    }
    else
    {
        *texture = NULL;
    }

    return stream;
}

RwUInt32 _rpMatFXStreamSizeTexture(const RwTexture *texture)
{
    RwUInt32 size;

    size = sizeof(RwBool);

    if (texture)
        size += rwCHUNKHEADERSIZE + RwTextureStreamGetSize(texture);

    return size;
}
