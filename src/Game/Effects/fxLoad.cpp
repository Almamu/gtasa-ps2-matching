#include <stdio.h>
#include <string.h>

#include "fxEmitter.h"
#include "fxInfo.h"
#include "fxInterp.h"
#include "fxManager.h"
#include "fxUtils.h"
#include "../Core/KeyGen.h"
#include "../RwStuff/TxdStore.h"
// the original's file works out Camera.h's constants at startup (850540, PC #383)
#include "../Core/Camera.h"

#include "fxUtils.h"

// effects.fxp's version numbers: each `version >` or `>=` test below is the file version a line was added in (100 to
// 109), and FxInfoManager_c::Load's `version >= 0.7f` the version of the info blocks' own layout; they're the format's
// numbers and stay as they are. The text buffers are sized for a line's label (32) and a name or path (128, 64 for a
// texture's mask name). A primitive's textures are textureInfo[0] to [3] (m_texturePtr to m_texturePtr4, the last three
// from version 102), and its matrix the FX_NUM_MATRIX_VALUES values read in order into matTemp; both are written by
// position, as Android's fxLoad.cpp writes them (PC #4452)
bool8 FxSystemBP_c::Load(char *filename, s_native fileId, int32 version)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[32];
    char nameBuff[128];
    char nameBuff2[32];
    int32 intVar;
    float floatVar;

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);

    if (version > 100)
    {
        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %s", charBuff, nameBuff);
    }

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s %s", charBuff, nameBuff2);
    m_hashName = CKeyGen::GetUppercaseKey(nameBuff2);

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s %f", charBuff, &m_length);

    if (version >= 106)
    {
        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %f", charBuff, &m_loopIntervalMin);
        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %f", charBuff, &m_loopIntervalMax);
    }
    else
    {
        m_loopIntervalMin = 0.0f;
        m_loopIntervalMax = 0.0f;
    }

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s %d", charBuff, &intVar);
    m_playMode = intVar;

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s %f", charBuff, &floatVar);
    // Convert through signed fixed point before storing the low 16 bits.
    m_cullDist_ui16 = static_cast<int32>(floatVar * FX_FIXED_SCALE);

    if (version > 103)
    {
        RwV3d center;
        float radius;

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %f %f %f %f", charBuff, &center.x, &center.y, &center.z, &radius);

        m_boundingSphere = NULL;
        SetBoundingSphere(&center, radius);
    }

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s %d", charBuff, &intVar);
    m_numFxPrimBPs = intVar;

    m_fxPrimBPPtrs = (FxPrimBP_c **)g_fxMan.m_fxMemPool.GetMem(m_numFxPrimBPs * sizeof(FxPrimBP_c *), FX_MEM_ALIGN);

    FxName32_t textureInfo[FX_MAX_PRIMS][FX_NUM_PRIM_TEXTURES];

    for (int32 i = 0; i < m_numFxPrimBPs; i++)
    {
        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s", charBuff);

        if (strcmp(charBuff, "FX_PRIM_EMITTER_DATA:") == 0)
        {
            m_fxPrimBPPtrs[i] = new FxEmitterBP_c;
            ((FxEmitterBP_c *)m_fxPrimBPPtrs[i])->m_hasFlatFxInfo = false;
            ((FxEmitterBP_c *)m_fxPrimBPPtrs[i])->m_hasHeatHazeFxInfo = false;

            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            m_fxPrimBPPtrs[i]->Load(fileId, version, textureInfo[i]);

            ((FxEmitterBP_c *)m_fxPrimBPPtrs[i])->m_hasFlatFxInfo =
                ((FxEmitterBP_c *)m_fxPrimBPPtrs[i])->IsFxInfoPresent(FX_INFO_FLAT_DATA);
            ((FxEmitterBP_c *)m_fxPrimBPPtrs[i])->m_hasHeatHazeFxInfo =
                ((FxEmitterBP_c *)m_fxPrimBPPtrs[i])->IsFxInfoPresent(FX_INFO_HEATHAZE_DATA);
        }
    }

    if (version >= 108)
    {
        int32 omit;

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %d", charBuff, &omit);
    }

    if (version >= 109)
    {
        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %s", charBuff, nameBuff);
    }

    for (int32 i = 0; i < m_numFxPrimBPs; i++)
        m_fxPrimBPPtrs[i]->LoadTextures(textureInfo[i], version);

    return false;
}

bool8 FxEmitterBP_c::LoadTextures(FxName32_t *textureInfo, int32 version)
{
    char maskName[64];

    sprintf(maskName, "%sm", textureInfo[0].txt);
    m_texturePtr = RwTextureRead(textureInfo[0].txt, maskName);
    if (m_texturePtr == NULL)
        m_texturePtr = RwTextureRead(textureInfo[0].txt, NULL);

    if (version > 101)
    {
        if (strcmp(textureInfo[1].txt, "NULL") != 0)
        {
            sprintf(maskName, "%sm", textureInfo[1].txt);
            m_texturePtr2 = RwTextureRead(textureInfo[1].txt, maskName);
            if (m_texturePtr2 == NULL)
                m_texturePtr2 = RwTextureRead(textureInfo[1].txt, NULL);
        }

        if (strcmp(textureInfo[2].txt, "NULL") != 0)
        {
            sprintf(maskName, "%sm", textureInfo[2].txt);
            m_texturePtr3 = RwTextureRead(textureInfo[2].txt, maskName);
            if (m_texturePtr3 == NULL)
                m_texturePtr3 = RwTextureRead(textureInfo[2].txt, NULL);
        }

        if (strcmp(textureInfo[3].txt, "NULL") != 0)
        {
            sprintf(maskName, "%sm", textureInfo[3].txt);
            m_texturePtr4 = RwTextureRead(textureInfo[3].txt, maskName);
            if (m_texturePtr4 == NULL)
                m_texturePtr4 = RwTextureRead(textureInfo[3].txt, NULL);
        }
    }

    return true;
}

void FxInfoManager_c::Load(s_native fileId, int32 version)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];
    int32 i;

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s %d", charBuff, &m_numFxInfos);

    m_movementOffset = -1;
    m_renderOffset = -1;

    m_fxInfoPtrs = (FxInfo_c **)g_fxMan.m_fxMemPool.GetMem(m_numFxInfos * sizeof(FxInfo_c *), FX_MEM_ALIGN);

    for (i = 0; i < m_numFxInfos; i++)
    {
        int32 timeMode = 1;

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s", charBuff);

        if (strcmp(charBuff, "FX_INFO_EMRATE_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMRATE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMSIZE_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMSIZE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMSPEED_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMSPEED_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMDIR_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMDIR_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMANGLE_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMANGLE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMLIFE_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMLIFE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMPOS_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMPOS_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMWEATHER_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMWEATHER_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_EMROTATION_DATA:") == 0)
        {
            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_EMROTATION_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_NOISE_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_NOISE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_FORCE_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_FORCE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_FRICTION_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_FRICTION_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_ATTRACTPT_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_ATTRACTPT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_ATTRACTLINE_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_ATTRACTLINE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_GROUNDCOLLIDE_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_GROUNDCOLLIDE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_WIND_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_WIND_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_JITTER_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_JITTER_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_ROTSPEED_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_ROTSPEED_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_FLOAT_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_FLOAT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_UNDERWATER_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_UNDERWATER_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_COLOUR_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_COLOUR_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_SIZE_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_SIZE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_SPRITERECT_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_SPRITERECT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_HEATHAZE_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_HEATHAZE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_TRAIL_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_TRAIL_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_FLAT_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_FLAT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_DIR_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_DIR_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_ANIMTEX_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_ANIMTEX_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_COLOURRANGE_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_COLOURRANGE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_SELFLIT_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_SELFLIT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_COLOURBRIGHT_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_COLOURBRIGHT_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }
        else if (strcmp(charBuff, "FX_INFO_SMOKE_DATA:") == 0)
        {
            if (version >= 0.7f)
            {
                ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
                sscanf(lineBuff, "%s %d", charBuff, &timeMode);
            }

            m_fxInfoPtrs[i] = AddFxInfo(FX_INFO_SMOKE_DATA);
            m_fxInfoPtrs[i]->Load(fileId, version);
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        }

        m_fxInfoPtrs[i]->m_timeModeParticle = timeMode;

        if (m_fxInfoPtrs[i]->m_type & FX_INFO_EMISSION_GROUP)
        {
        }
        else if (m_fxInfoPtrs[i]->m_type & FX_INFO_MOVEMENT_GROUP)
        {
            if (m_movementOffset == -1)
                m_movementOffset = i;
        }
        else if (m_fxInfoPtrs[i]->m_type & FX_INFO_RENDER_GROUP || m_fxInfoPtrs[i]->m_type & FX_INFO_RENDER_GROUP2)
        {
            if (m_renderOffset == -1)
                m_renderOffset = i;
        }
    }

    if (m_renderOffset == -1)
        m_renderOffset = m_numFxInfos;

    if (m_movementOffset == -1)
        m_movementOffset = m_renderOffset;
}

void FxInterpInfoFloat_c::Load(s_native fileId)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];
    int32 intVar;
    float floatVar;

    for (int32 i = 0; i < m_numAttribs; i++)
    {
        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_looped = intVar;

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_numKeys = intVar;

        if (i == 0)
            m_times = (uint16 *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        m_keys[i] = (float *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(float), FX_MEM_ALIGN);

        for (int32 j = 0; j < m_numKeys; j++)
        {
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%s", charBuff);

            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%s %f", charBuff, &floatVar);
            // The PS2 converts to a signed fixed-point value before storing its low 16 bits.
            m_times[j] = static_cast<int32>(floatVar * FX_FIXED_SCALE);

            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%s %f", charBuff, &m_keys[i][j]);
        }
    }
}

// A key's fixed-point conversion (invented name). The three fixed-point loaders (0x89B470, 0x89B6B0, 0x89B8F0 in
// INIT.PM) load a key's float into $f1 and its scale into $f0 and multiply into the scale's register: the key's value
// is numbered ahead of the scale, which the value's copy declared in here gives (CONTRIBUTING.md, register
// allocation), and `scale * value` keeps the scale the first operand. The times' conversion just before each is written
// out: through this it takes the registers the other way round (the times' are $f0 and $f1 in the game).
// TODO(#1522): a copy only the register numbering needs; the original's form is unknown
inline int32 FxKeyToFixed(const float value, const float scale)
{
    float key = value;
    return scale * key;
}

void FxInterpInfoU255_c::Load(s_native fileId)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];
    int32 intVar;
    float floatVar;

    for (int32 i = 0; i < m_numAttribs; i++)
    {
        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_looped = intVar;

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_numKeys = intVar;

        if (i == 0)
            m_times = (uint16 *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        m_keys[i] = (uint16 *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        for (int32 j = 0; j < m_numKeys; j++)
        {
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%s", charBuff);

            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%s %f", charBuff, &floatVar);
            m_times[j] = static_cast<int32>(floatVar * FX_FIXED_SCALE);

            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%s %f", charBuff, &floatVar);
            m_keys[i][j] = FxKeyToFixed(floatVar, FX_FIXED_SCALE);
        }
    }
}

void FxInterpInfo32_c::Load(s_native fileId)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];
    int32 intVar;
    float floatVar;

    for (int32 i = 0; i < m_numAttribs; i++)
    {
        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_looped = intVar;

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_numKeys = intVar;

        if (i == 0)
            m_times = (uint16 *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        m_keys[i] = (int16 *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(int16), 2);

        for (int32 j = 0; j < m_numKeys; j++)
        {
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%s", charBuff);

            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%s %f", charBuff, &floatVar);
            m_times[j] = static_cast<int32>(floatVar * FX_FIXED_SCALE);

            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%s %f", charBuff, &floatVar);
            m_keys[i][j] = FxKeyToFixed(floatVar, FX_KEY32_SCALE);
        }
    }
}

void FxInterpInfo255_c::Load(s_native fileId)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];
    int32 intVar;
    float floatVar;

    for (int32 i = 0; i < m_numAttribs; i++)
    {
        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s", charBuff);

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_looped = intVar;

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %d", charBuff, &intVar);
        m_numKeys = intVar;

        if (i == 0)
            m_times = (uint16 *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(uint16), 2);

        m_keys[i] = (int16 *)g_fxMan.m_fxMemPool.GetMem(m_numKeys * sizeof(int16), 2);

        for (int32 j = 0; j < m_numKeys; j++)
        {
            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%s", charBuff);

            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%s %f", charBuff, &floatVar);
            m_times[j] = static_cast<int32>(floatVar * FX_FIXED_SCALE);

            ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
            sscanf(lineBuff, "%s %f", charBuff, &floatVar);
            m_keys[i][j] = FxKeyToFixed(floatVar, FX_KEY255_SCALE);
        }
    }
}

FxSystemBP_c *FxManager_c::LoadFxSystemBP(char *filename, s_native fileId)
{
    FxSystemBP_c *fxSysBPPtr;
    int32 version;
    char lineBuff[FX_LINE_LENGTH];

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%d", &version);

    fxSysBPPtr = new FxSystemBP_c;
    fxSysBPPtr->Load(filename, fileId, version);

    m_fxSystemBPList.AddItem(fxSysBPPtr);

    return fxSysBPPtr;
}

// fxLoad.cpp's in Android, and the original's is among this file's code (5c2010) and its .rdata (86b2c0)
bool8 FxPrimBP_c::Load(s_native fileId, int32 version, FxName32_t *textureInfo)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];
    int32 intVar;
    float matTemp[FX_NUM_MATRIX_VALUES];

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s", charBuff);

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s %s", charBuff, charBuff);

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s %f %f %f %f %f %f %f %f %f %f %f %f", charBuff, &matTemp[0], &matTemp[1], &matTemp[2],
           &matTemp[3], &matTemp[4], &matTemp[5], &matTemp[6], &matTemp[7], &matTemp[8], &matTemp[9], &matTemp[10],
           &matTemp[11]);

    if (matTemp[0] == 1.0f && matTemp[1] == 0.0f && matTemp[2] == 0.0f && matTemp[3] == 0.0f && matTemp[4] == 1.0f &&
        matTemp[5] == 0.0f && matTemp[6] == 0.0f && matTemp[7] == 0.0f && matTemp[8] == 1.0f && matTemp[9] == 0.0f &&
        matTemp[10] == 0.0f && matTemp[11] == 0.0f)
    {
        m_matVals_i16 = NULL;
    }
    else
    {
        m_matVals_i16 = (int16 *)g_fxMan.m_fxMemPool.GetMem(FX_NUM_MATRIX_VALUES * sizeof(int16), 2);

        for (int32 i = 0; i < FX_NUM_MATRIX_VALUES; i++)
            m_matVals_i16[i] = matTemp[i] * FX_MATRIX_SCALE;
    }

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s %s", charBuff, textureInfo[0].txt);

    if (version > 101)
    {
        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %s", charBuff, textureInfo[1].txt);

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %s", charBuff, textureInfo[2].txt);

        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s %s", charBuff, textureInfo[3].txt);
    }

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s %d", charBuff, &intVar);
    m_alphaOn = intVar;

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s %d", charBuff, &intVar);
    m_srcBlendId = intVar;

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s %d", charBuff, &intVar);
    m_dstBlendId = intVar;

    m_fxInfoMan.Load(fileId, version);

    return true;
}

bool8 FxManager_c::LoadFxProject(char *filename)
{
    char txdFilename[128];

    strcpy(txdFilename, filename);
    int32 len = (int32)strlen(txdFilename);

    // Keep the extension's dot and replace "fxp" with "txd".
    txdFilename[len - 3] = 't';
    txdFilename[len - 2] = 'x';
    txdFilename[len - 1] = 'd';

    m_txdIndex = CTxdStore::AddTxdSlot("fx");
    CTxdStore::LoadTxd(m_txdIndex, txdFilename);
    CTxdStore::AddRef(m_txdIndex);

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(m_txdIndex);

    // the file is opened in the `if` test, as libGTASA has it: fileId's declaration line (DWARF 85) has no code, and
    // row 86 holds OpenFile's call (:16) on the test's own row, `(fileId = ` after the test's column (:6)
    s_native fileId;
    if ((fileId = OpenFile(filename, "r")) <= 0)
        return false;

    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s", charBuff);

    while (true)
    {
        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
        sscanf(lineBuff, "%s", charBuff);

        if (strcmp(charBuff, "FX_SYSTEM_DATA:") == 0)
            LoadFxSystemBP(filename, fileId);
        else
            break;
    }

    CloseFile(fileId);

    CTxdStore::PopCurrentTxd();

    m_fxMemPool.Optimise();

    return true;
}

bool8 FxEmitterBP_c::Load(s_native fileId, int32 version, FxName32_t *textureInfo)
{
    char lineBuff[FX_LINE_LENGTH];
    char charBuff[128];
    float floatVar;

    FxPrimBP_c::Load(fileId, version, textureInfo);

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s %f", charBuff, &floatVar);
    // The PS2 converts both scaled distances to signed integers before storing the low 16 bits (0x0089986C).
    m_lodStart_ui16 = static_cast<int32>(FX_LOD_SCALE * floatVar);

    ReadLine(fileId, lineBuff, FX_LINE_LENGTH);
    sscanf(lineBuff, "%s %f", charBuff, &floatVar);
    m_lodEnd_ui16 = static_cast<int32>(FX_LOD_SCALE * floatVar);

    return true;
}
