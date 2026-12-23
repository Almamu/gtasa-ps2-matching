#include "CustomCarPlateMgr.h"

#include <stdlib.h>
#include <string.h>

#include "weather.h"
#include "../Core/FileLoader.h"
#include "../Core/FileMgr.h"
#include "../Core/General.h"
#include "../RwStuff/TxdStore.h"
#include "color.h"
#include "../RwStuff/MemoryMgr.h"

#include "../RwStuff/handy.h"

// The numbers left bare in this file (PC #4452) are Android's literals too: the plate text's layout (explained at
// GeneratePlateText), getCharPXPY's charset cells, and platecharset.dat's palette lines (3 components clamped to 255,
// alpha 128)

// in the original's .bss and .sbss order
RwTexture *CCustomCarPlateMgr::pPlatebackTexTab[CARPLATEMGR_PLATEDESIGN_NUM];
uint16 *CCustomCarPlateMgr::pPalette1555Tab[CARPLATEMGR_PLATEDESIGN_NUM];
RwTexture *CCustomCarPlateMgr::pCharsetTex;
static uint8 *pLockedCharsetRaster;
static RpMaterial *pPlateMaterial;
static uint8 currentCarPlateDesign;

// The four 16-entry PS2 palettes begin at 0x00851580. Storage names are inferred.
static uint16 aCharsetPalette[16];
static uint16 aSfPalette[16];
static uint16 aVegasPalette[16];
static uint16 aLaPalette[16];

static void getCharPXPY(uint8 letter, int32 *PX, int32 *PY);
static bool8 drawPlateTextEE(char *TheText, RwRaster *pCharsetRaster, uint16 *pPalette1555, RwRaster *pPlateRaster);

bool8 CCustomCarPlateMgr::Initialise()
{
    int32 particleTxdId = CTxdStore::FindTxdSlot("vehicle");

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(particleTxdId);

    {
        RwTexture *texture;
        texture = RwTextureRead("platecharset", NULL);
        RwTextureSetFilterMode(texture, rwFILTERNEAREST);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        pCharsetTex = texture;

        texture = RwTextureRead("plateback1", NULL);
        RwTextureSetFilterMode(texture, rwFILTERLINEAR);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        pPlatebackTexTab[CARPLATE_DESIGN_SF] = texture;

        texture = RwTextureRead("plateback2", NULL);
        RwTextureSetFilterMode(texture, rwFILTERLINEAR);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        pPlatebackTexTab[CARPLATE_DESIGN_VEGAS] = texture;

        texture = RwTextureRead("plateback3", NULL);
        RwTextureSetFilterMode(texture, rwFILTERLINEAR);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        pPlatebackTexTab[CARPLATE_DESIGN_LA] = texture;
    }

    CTxdStore::PopCurrentTxd();

    RwUInt32 palette[CARPLATEMGR_PLATEDESIGN_NUM][16] = {};
    if (!LoadPlatecharsetDat("NUMPLATE.DAT", (uint8 *)palette, CARPLATEMGR_PLATEDESIGN_NUM, 16))
        return FALSE;

    pPalette1555Tab[CARPLATE_DESIGN_SF] = aSfPalette;
    pPalette1555Tab[CARPLATE_DESIGN_VEGAS] = aVegasPalette;
    pPalette1555Tab[CARPLATE_DESIGN_LA] = aLaPalette;

    for (int32 design = 0; design < CARPLATEMGR_PLATEDESIGN_NUM; design++)
    {
        RwUInt32 *source = palette[design];
        uint16 *dest = pPalette1555Tab[design];
        for (int32 color = 0; color < 16; color++)
        {
            RwUInt32 src = source[color];
            uint16 packed;
            // TODO(#1168) Replace the EE ppac5 color conversion with an intrinsic.
            asm volatile
            {
                ppac5 t0, src
                andi packed, t0, 0xffff
            }
            dest[color] = packed;
        }
    }

    RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);
    RwInt32 format = RwRasterGetFormat(pCharsetRaster) & rwRASTERFORMATPIXELFORMATMASK;
    pLockedCharsetRaster = RwRasterLock(pCharsetRaster, 0, rwRASTERLOCKREAD);
    if (!pLockedCharsetRaster)
        return FALSE;

    RwUInt8 *charsetPalette = RwRasterLockPalette(pCharsetRaster, rwRASTERLOCKREAD);
    if (!charsetPalette)
        return FALSE;

    if (format == rwRASTERFORMAT8888)
    {
        for (int32 color = 0; color < 16; color++)
        {
            RwUInt32 src = ((RwUInt32 *)charsetPalette)[color];
            uint16 packed;
            // TODO(#1168) Replace the EE ppac5 color conversion with an intrinsic.
            asm volatile
            {
                ppac5 t0, src
                andi packed, t0, 0xffff
            }
            aCharsetPalette[color] = packed;
        }
    }
    else if (format == rwRASTERFORMAT1555)
    {
        for (int32 color = 0; color < 16; color++)
            aCharsetPalette[color] = ((uint16 *)charsetPalette)[color];
    }

    RwRasterUnlockPalette(pCharsetRaster);
    return TRUE;
}

// a plate's text: two letters and two digits (its first 4 characters), then groups of a space, a digit and two letters
bool8 CCustomCarPlateMgr::GeneratePlateText(char *pDestBuf, int32 maxNumChars)
{
    int32 index = 0;
    if (maxNumChars < 4)
        return FALSE;

    pDestBuf[0] = 'A' + static_cast<uint8>(CGeneral::GetRandomNumberInRange(0, 'X' - 'A'));
    pDestBuf[1] = 'A' + static_cast<uint8>(CGeneral::GetRandomNumberInRange(0, 'X' - 'A'));
    pDestBuf[2] = '0' + static_cast<uint8>(CGeneral::GetRandomNumberInRange(0, '9' - '0'));
    pDestBuf[3] = '0' + static_cast<uint8>(CGeneral::GetRandomNumberInRange(0, '9' - '0'));
    index += 4;

    while (index < maxNumChars)
    {
        char *pGroup = pDestBuf + index;
        pGroup[0] = ' ';
        pGroup[1] = '0' + static_cast<uint8>(CGeneral::GetRandomNumberInRange(0, '9' - '0'));
        pGroup[2] = 'A' + static_cast<uint8>(CGeneral::GetRandomNumberInRange(0, 'X' - 'A'));
        pGroup[3] = 'A' + static_cast<uint8>(CGeneral::GetRandomNumberInRange(0, 'X' - 'A'));
        index += 4;
    }

    return TRUE;
}

static RpMaterial *SetCarPlateMatCB(RpMaterial *pMaterial, void *pData)
{
    char *pText = (char *)pData;

    RwTexture *pTexture = RpMaterialGetTexture(pMaterial);
    char *pName;
    if (pTexture && (pName = RwTextureGetName(pTexture)) != NULL)
    {

        if (!_stricmp("carplate", pName))
        {
            pPlateMaterial = pMaterial;
            CCustomCarPlateMgr::SetupMaterialPlateTexture(pMaterial, pText, currentCarPlateDesign);
        }
        else if (!_stricmp("carpback", pName))
        {
            CCustomCarPlateMgr::SetupMaterialPlatebackTexture(pMaterial, currentCarPlateDesign);
        }
    }

    return pMaterial;
}

static RpAtomic *SetCustomCarPlateCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    RpGeometryForAllMaterials(pGeom, SetCarPlateMatCB, pData);

    return pAtomic;
}

RpMaterial *CCustomCarPlateMgr::SetupClump(RpClump *pClump, char *pText, uint8 plateDesign)
{
    currentCarPlateDesign = plateDesign;
    pPlateMaterial = NULL;

    RpClumpForAllAtomics(pClump, SetCustomCarPlateCB, pText);

    return pPlateMaterial;
}

void CCustomCarPlateMgr::Shutdown()
{
    if (pCharsetTex)
    {
        RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);
        RwRasterUnlock(pCharsetRaster);
        pLockedCharsetRaster = NULL;

        RwTextureDestroy(pCharsetTex);
        pCharsetTex = NULL;
    }

    for (int32 i = 0; i < CARPLATEMGR_PLATEDESIGN_NUM; i++)
    {
        if (pPlatebackTexTab[i])
        {
            RwTextureDestroy(pPlatebackTexTab[i]);
            pPlatebackTexTab[i] = NULL;
        }
    }

    int32 vehicleTxdSlot = CTxdStore::FindTxdSlot("vehicle");
    if (vehicleTxdSlot != -1)
        CTxdStore::RemoveTxd(vehicleTxdSlot);
}

static RpMaterial *SetCarPlateMatAfterUpgradeCB(RpMaterial *pMaterial, void *pData)
{
    RwTexture *pTexture = RpMaterialGetTexture(pMaterial);
    char *pName;
    if (pTexture && (pName = RwTextureGetName(pTexture)) != NULL)
    {

        if (!_stricmp("carplate", pName))
        {
            RpGeometryReplaceOldMaterialWithNewMaterial((RpGeometry *)pData, pMaterial, pPlateMaterial);
        }
        else if (!_stricmp("carpback", pName))
        {
            CCustomCarPlateMgr::SetupMaterialPlatebackTexture(pMaterial, currentCarPlateDesign);
        }
    }

    return pMaterial;
}

static RpAtomic *SetCustomCarPlateAfterUpgradeCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    RpGeometryForAllMaterials(pGeom, SetCarPlateMatAfterUpgradeCB, pGeom);

    return pAtomic;
}

bool8 CCustomCarPlateMgr::SetupClumpAfterVehicleUpgrade(RpClump *pClump, RpMaterial *pCarPlateMaterial,
                                                        uint8 plateDesign)
{
    if (!pCarPlateMaterial)
        return FALSE;

    // the PS2 counts the plates under memory id 7 (0x4A46B0)
    CMemoryMgr::PushMemId(7);
    currentCarPlateDesign = plateDesign;
    pPlateMaterial = pCarPlateMaterial;

    RpClumpForAllAtomics(pClump, SetCustomCarPlateAfterUpgradeCB, NULL);
    CMemoryMgr::PopMemId();

    return TRUE;
}

RpMaterial *CCustomCarPlateMgr::SetupMaterialPlatebackTexture(RpMaterial *pMaterial, uint8 plateDesign)
{
    if (plateDesign == CARPLATE_DESIGN_DEFAULT)
        plateDesign = GetMapRegionPlateDesign();

    RpMaterialSetTexture(pMaterial, pPlatebackTexTab[plateDesign]);

    return pMaterial;
}

RpMaterial *CCustomCarPlateMgr::SetupMaterialPlateTexture(RpMaterial *pMaterial, char *PlateText, uint8 plateDesign)
{
    if (!pMaterial)
        return NULL;

    RwTexture *newPlateTex = CreatePlateTexture(PlateText, plateDesign);
    if (!newPlateTex)
        return NULL;

    RpMaterialSetTexture(pMaterial, newPlateTex);
    RwTextureDestroy(newPlateTex);

    return pMaterial;
}

// here, after SetupMaterialPlatebackTexture, which calls it, as the PS2 has them (4a4700, 4a47d0): inlined in
// CreatePlateTexture (4a4850)
#pragma push
#pragma auto_inline on
uint8 CCustomCarPlateMgr::GetMapRegionPlateDesign()
{
    // the PS2 compares for every region (4a47d0), the SF and default ones sharing the default's case
    uint8 plateDesign;
    switch (CWeather::WeatherRegion)
    {
    case WEATHERREGION_LA:
        plateDesign = CARPLATE_DESIGN_LA;
        break;
    case WEATHERREGION_VEGAS:
    case WEATHERREGION_DESERT:
        plateDesign = CARPLATE_DESIGN_VEGAS;
        break;
    case WEATHERREGION_SF:
    case WEATHERREGION_DEFAULT:
    default:
        plateDesign = CARPLATE_DESIGN_SF;
        break;
    }

    return plateDesign;
}
#pragma pop

// PC's picks the region's design itself, makes a 24-bit raster and has no flag 0x1000
RwTexture *CCustomCarPlateMgr::CreatePlateTexture(char *PlateText, uint8 plateDesign)
{
    if (plateDesign == CARPLATE_DESIGN_DEFAULT)
        plateDesign = GetMapRegionPlateDesign();

    RwRaster *plateRaster;
    // the PS2's plate is 16 bits a pixel, and each failure destroys the raster if it's there (4a48c0)
    const uint32 BPP = 16;
    const uint32 flags = rwRASTERTYPETEXTURE | rwRASTERFORMAT1555;

    plateRaster = RwRasterCreate(CARPLATE_NUM_CHARS * CARPLATE_CHAR_WIDTH, CARPLATE_CHAR_HEIGHT, BPP, flags);
    if (!plateRaster)
    {
        if (plateRaster)
            RwRasterDestroy(plateRaster);
        return NULL;
    }

    RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);
    if (!pCharsetRaster)
    {
        if (plateRaster)
            RwRasterDestroy(plateRaster);
        return NULL;
    }

    if (!drawPlateTextEE(PlateText, pCharsetRaster, pPalette1555Tab[plateDesign], plateRaster))
    {
        if (plateRaster)
            RwRasterDestroy(plateRaster);
        return NULL;
    }

    RwTexture *pTex = RwTextureCreate(plateRaster);
    if (!pTex)
        return NULL;

    RwTextureSetName(pTex, PlateText);
    RwTextureSetFilterMode(pTex, rwFILTERNEAREST);

    return pTex;
}

// PC returns the character's cell in the charset, which the caller scales, where Android returns the byte offsets
// a letter's column and row in platecharset's grid of characters (Android has the literals)
static void getCharPXPY(uint8 letter, int32 *PX, int32 *PY)
{
    int32 px, py;

    switch (letter)
    {
    case 'A':
    case 'a':
        px = 0;
        py = 0;
        break;
    case 'B':
    case 'b':
        px = 1;
        py = 0;
        break;
    case 'C':
    case 'c':
        px = 2;
        py = 0;
        break;
    case 'D':
    case 'd':
        px = 3;
        py = 0;
        break;
    case 'E':
    case 'e':
        px = 0;
        py = 1;
        break;
    case 'F':
    case 'f':
        px = 1;
        py = 1;
        break;
    case 'G':
    case 'g':
        px = 2;
        py = 1;
        break;
    case 'H':
    case 'h':
        px = 3;
        py = 1;
        break;
    case 'I':
    case 'i':
        px = 0;
        py = 2;
        break;
    case 'J':
    case 'j':
        px = 1;
        py = 2;
        break;
    case 'K':
    case 'k':
        px = 2;
        py = 2;
        break;
    case 'L':
    case 'l':
        px = 3;
        py = 2;
        break;
    case 'M':
    case 'm':
        px = 0;
        py = 3;
        break;
    case 'N':
    case 'n':
        px = 1;
        py = 3;
        break;
    case 'O':
    case 'o':
        px = 2;
        py = 3;
        break;
    case 'P':
    case 'p':
        px = 3;
        py = 3;
        break;
    case 'Q':
    case 'q':
        px = 0;
        py = 4;
        break;
    case 'R':
    case 'r':
        px = 1;
        py = 4;
        break;
    case 'S':
    case 's':
        px = 2;
        py = 4;
        break;
    case 'T':
    case 't':
        px = 3;
        py = 4;
        break;
    case 'U':
    case 'u':
        px = 0;
        py = 5;
        break;
    case 'V':
    case 'v':
        px = 1;
        py = 5;
        break;
    case 'W':
    case 'w':
        px = 2;
        py = 5;
        break;
    case 'X':
    case 'x':
        px = 3;
        py = 5;
        break;
    case 'Y':
    case 'y':
        px = 0;
        py = 6;
        break;
    case 'Z':
    case 'z':
        px = 1;
        py = 6;
        break;
    case '0':
        px = 2;
        py = 6;
        break;
    case '1':
        px = 3;
        py = 6;
        break;
    case '2':
        px = 0;
        py = 7;
        break;
    case '3':
        px = 1;
        py = 7;
        break;
    case '4':
        px = 2;
        py = 7;
        break;
    case '5':
        px = 3;
        py = 7;
        break;
    case '6':
        px = 0;
        py = 8;
        break;
    case '7':
        px = 1;
        py = 8;
        break;
    case '8':
        px = 2;
        py = 8;
        break;
    case '9':
        px = 3;
        py = 8;
        break;
    case ' ':
        px = 0;
        py = 9;
        break;
    default:
        px = 0;
        py = 9;
        break;
    }

    *PX = px;
    *PY = py;
}

// The parser takes three color components per entry and always sets alpha to 128.
bool8 CCustomCarPlateMgr::LoadPlatecharsetDat(const char *pFilename, uint8 *pDstPal, int32 maxNumPalettes,
                                              int32 maxNumPalColors)
{
    CFileMgr::SetDir("DATA");
    s_native fid = CFileMgr::OpenFile(pFilename, "r");
    CFileMgr::SetDir("");

    uint32 *pDestPal = (uint32 *)pDstPal;

    char *pLine;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (!strcmp(pLine, ";the end"))
            break;

        if (pLine[0] == ';')
            continue;

        uint32 tokenCount = 0;
        char seps[] = " \t";
        char *token = strtok(pLine, seps);
        RwRGBA rgba;

        do
        {
            switch (tokenCount)
            {
            case 0:
            {
                uint16 r = atoi(token);
                rgba.red = r > 255 ? 255 : r;
                break;
            }
            case 1:
            {
                uint16 g = atoi(token);
                rgba.green = g > 255 ? 255 : g;
                break;
            }
            case 2:
            {
                uint16 b = atoi(token);
                rgba.blue = b > 255 ? 255 : b;
                break;
            }
            }

            token = strtok(NULL, seps);
            tokenCount++;
        } while (token);

        if (tokenCount < 3)
            return FALSE;

        rgba.alpha = 128;

        // Pack the palette entry with red in the low byte.
        const uint32 rgb = rgba.red | ((rgba.blue << 16) | (rgba.green << 8));
        *pDestPal++ = rgb | (uint32(rgba.alpha) << 24);
    }

    CFileMgr::CloseFile(fid);

    return TRUE;
}

// The PS2's (4a5090): the charset is 4 bits a pixel and the plate 16 (1555), each row of a letter turned into
// colours through the palette by hand-written MMI code (a nibble's colour fetched for 4 pixels at a time and the
// halves shifted into place with qfsrv). getCharPXPY's registers are known to the compiler, so the charset pointer
// and the locked raster stay in t8 and v0 across its call
static bool8 drawPlateTextEE(char *TheText, RwRaster *pCharsetRaster, uint16 *pPalette1555, RwRaster *pPlateRaster)
{
    uint8 *pDestRaster = RwRasterLock(pPlateRaster, 0, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH);
    if (!pDestRaster)
        return FALSE;

    uint8 *pCharset = pLockedCharsetRaster;
    if (!pCharset)
        return FALSE;

    const int32 srcStride = RwRasterGetStride(pCharsetRaster);
    if (!srcStride)
        return FALSE;

    const int32 dstStride = RwRasterGetStride(pPlateRaster);
    if (!dstStride)
        return FALSE;

    for (int32 LETTER = 0; LETTER < CARPLATE_NUM_CHARS; LETTER++)
    {
        // the original sets both to 1 before the call
        int32 PX = 1, PY = 1;
        getCharPXPY(TheText[LETTER], &PX, &PY);

        uint8 *Dst = &pDestRaster[LETTER * CARPLATE_CHAR_WIDTH * 2];
        // 4 bytes (8 pixels) a row of a letter
        uint8 *Src = pCharset + PY * (CARPLATE_CHAR_HEIGHT * CARPLATE_CHARSET_COLUMNS * 4) + PX * 4;

        asm volatile
        {
            .set noreorder
            daddu t7, zero, zero
            ppacw t1, pPalette1555, pPalette1555
            ppacw a3, t1, t1
            mtsah zero, 2
        loop:
            lwu t0, 0(Src)
            srl t2, t0, 4
            pextlb a1, zero, t0
            pextlb a2, zero, t2
            pextlh t1, zero, a1
            pextlh t2, zero, a2
            psllw a1, t1, 28
            psllw a2, t2, 28
            psrlw t1, a1, 27
            psrlw t2, a2, 27
            paddw a1, t1, a3
            paddw a2, t2, a3
            lhu t1, 0(a1)
            lhu t2, 0(a2)
            qfsrv t1, t1, t1
            qfsrv t2, t2, t2
            qfsrv a1, a1, a1
            qfsrv a2, a2, a2
            lhu t1, 0(a1)
            lhu t2, 0(a2)
            qfsrv t1, t1, t1
            qfsrv t2, t2, t2
            qfsrv a1, a1, a1
            qfsrv a2, a2, a2
            lhu t1, 0(a1)
            lhu t2, 0(a2)
            qfsrv t1, t1, t1
            qfsrv t2, t2, t2
            qfsrv a1, a1, a1
            qfsrv a2, a2, a2
            lhu t3, 0(a1)
            lhu t0, 0(a2)
            qfsrv t1, t3, t1
            qfsrv t2, t0, t2
            pinteh t3, t2, t1
            addiu t7, t7, 1
            addu Src, Src, srcStride
            sq t3, 0(Dst)
            slti t1, t7, 16
            bnez t1, loop
            addu Dst, Dst, dstStride
        }
    }

    RwRasterUnlock(pPlateRaster);

    return TRUE;
}
