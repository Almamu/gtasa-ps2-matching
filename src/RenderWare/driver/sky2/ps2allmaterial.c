#include <rwcore.h>

typedef struct SkyMaterialPipeData
{
    RwUInt32 reserved[2];
    void *sourceObject;
} SkyMaterialPipeData;

extern RwBool func_00392DF0(SkyMaterialPipeData *data);
extern RwBool func_00396018(SkyMaterialPipeData *data);

/* The node uses the low byte of RpWorldSector::type (-1) to distinguish sectors from atomics (0x00393EBC). */
RwBool SkyMaterialInstance(SkyMaterialPipeData *data)
{
    if (*(const RwUInt8 *)data->sourceObject == (RwUInt8)-1)
        return func_00396018(data);
    return func_00392DF0(data);
}
