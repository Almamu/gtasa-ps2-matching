#include <rwcore.h>
#include <string.h>

#include "RenderWare/src/plcore/baerr.h"

// The SDK Sky reader calls _rwStringStreamFindAndRead here (0x00357B08).
extern RwChar *_rwStringStreamFindAndRead(RwChar *string, RwStream *stream);
extern RwRaster *readTEXFromStream(RwStream *stream, RwUInt32 length);
extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);

#define _rwerror func_003331D8
#define RwErrorSet func_003332A0

struct SkyNativeTextureReadHeader
{
    RwUInt32 platform;
    RwInt32 filterAddressing;
};

enum
{
    skyNativeTexturePlatform = 0x00325350, // The PS2 tag is read as a word at 0x00357AF0.
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwID_COREPLUGIN = 1,
    rwTEXTURESTREAMNAMELENGTH = 128,
    E_RW_BADVERSION = 0x80000004
};

RwBool SkyNativeTextureRead(void *streamIn, void *textureOut, RwInt32 unused)
{
    RwStream *stream = (RwStream *)streamIn;
    RwTexture **texture = (RwTexture **)textureOut;
    RwUInt32 length, version;
    RwBool success;

    *texture = NULL;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
        return FALSE;

    success = version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION;
    if (success)
    {
        struct SkyNativeTextureReadHeader header;
        RwChar name[rwTEXTURESTREAMNAMELENGTH];
        RwChar mask[rwTEXTURESTREAMNAMELENGTH];
        RwRaster *raster;
        RwTexture *result;
        RwInt32 u, v;

        memset(&header, 0, sizeof(header));
        if (RwStreamRead(stream, &header, length) != length)
            return FALSE;
        if (header.platform != skyNativeTexturePlatform)
            return FALSE;
        if (!_rwStringStreamFindAndRead(name, stream))
            return FALSE;
        if (!_rwStringStreamFindAndRead(mask, stream))
            return FALSE;
        if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
            return FALSE;

        if (version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION)
        {
            raster = readTEXFromStream(stream, length);
            if (!raster)
                return FALSE;
        }
        else
        {
            RwError error;
            error.pluginID = rwID_COREPLUGIN;
            error.errorCode = func_003331D8(E_RW_BADVERSION);
            func_003332A0(&error);
            return FALSE;
        }

        *texture = RwTextureCreate(raster);
        if (!*texture)
        {
            RwRasterDestroy(raster);
            return FALSE;
        }

        RwTextureSetName(*texture, name);
        RwTextureSetMaskName(*texture, mask);
        result = *texture;
        RwTextureSetFilterMode(result, header.filterAddressing & rwTEXTUREFILTERMODEMASK);
        u = (header.filterAddressing >> 8) & 0xF;
        v = (header.filterAddressing >> 12) & 0xF;
        if (v == 0)
            v = u;
        RwTextureSetAddressingU(result, u);
        RwTextureSetAddressingV(result, v);
    }
    else
    {
        RWERRORCORE((E_RW_BADVERSION));
    }

    return success;
}
