#include <rwcore.h>
#include <eetypes.h>
#include <eeregs.h>
#include <libdma.h>
#include <libgraph.h>

extern RwBool D_00667A1C;
extern RwBool D_0066C330;
extern RwRaster *D_00667A64;
extern RwRaster *D_00667A60;
extern "C" void func_0034F510();
extern RwInt32 D_00667A7C;
extern sceGsDBuffDc D_008299A0;
extern RwUInt128 D_0082A300[];
extern "C" void func_00357C90();
extern "C" RwBool func_0034F3E0();
void FlushTextureCache();

struct SkyDisplayMode
{
    RwUInt8 modeData[0x24];
    RwUInt32 flags;
    RwUInt8 fieldData[0xA];
    RwUInt8 gsMode;
};

extern SkyDisplayMode D_0082A3D0;

RwBool ResumeGameGraphics()
{
    if (!D_00667A1C)
        return FALSE;

    sceGsSyncV(0);
    if (D_0082A3D0.gsMode == SCE_GS_DTV480P)
        sceGsResetGraph(0, SCE_GS_NOINTERLACE, SCE_GS_DTV480P, SCE_GS_FRAME);
    else if (D_0082A3D0.flags & rwVIDEOMODEFFINTERLACE)
        sceGsResetGraph(0, SCE_GS_INTERLACE, D_0082A3D0.gsMode, SCE_GS_FRAME);
    else if (D_0082A3D0.flags & rwVIDEOMODEINTERLACE)
        sceGsResetGraph(0, SCE_GS_INTERLACE, D_0082A3D0.gsMode, SCE_GS_FIELD);
    else if (D_0082A3D0.flags & 0x100)
        sceGsResetGraph(0, SCE_GS_INTERLACE, D_0082A3D0.gsMode, SCE_GS_FRAME);
    else
        sceGsResetGraph(0, SCE_GS_NOINTERLACE, D_0082A3D0.gsMode, SCE_GS_FRAME);

    sceGsSwapDBuffDc(&D_008299A0, D_00667A7C++);
    sceDmaSendN(sceDmaGetChan(SCE_DMA_GIF), D_0082A300, 13);
    while (sceGsSyncPath(1, 0))
    {
    }

    DPUT_D_STAT((1u << SCE_DMA_VIF1) | (1u << SCE_DMA_GIF));
    FlushTextureCache();
    func_00357C90();
    D_00667A1C = !func_0034F3E0();
    return D_00667A1C;
}

RwBool SuspendGameGraphics()
{
    if (D_00667A1C)
        return FALSE;

    func_0034F510();
    D_00667A1C = TRUE;
    return TRUE;
}

// Inferred name. This releases both Sky gallery rasters.
RwBool DestroyGalleryRasters()
{
    const RwBool deviceOpen = D_0066C330;
    if (deviceOpen)
    {
        if (D_00667A64)
        {
            RwRasterDestroy(D_00667A64);
            D_00667A64 = NULL;
        }
        if (D_00667A60)
        {
            RwRasterDestroy(D_00667A60);
            D_00667A60 = NULL;
        }
    }

    return deviceOpen;
}
