#pragma once

#include <rwcore.h>
#include <rpworld.h>
#include <rphanim.h>
#include <rpskin.h>

#include "../Core/dma.h"

// Partial: declarations are added as units need them
void CreateDebugFont();
void DestroyDebugFont();
void FlushObrsPrintfs();
void DefinedState();
void DefinedState2d();
RpAtomic *GetFirstAtomic(RpClump *pClump);
RpAtomic *Get2DEffectAtomic(RpClump *pClump);
RwObject *GetFirstObject(RwFrame *pFrame);
RwFrame *GetFirstChild(RwFrame *pFrame);
RwTexture *GetFirstTexture(RwTexDictionary *pTxd);
RpHAnimHierarchy *GetAnimHierarchyFromSkinClump(RpClump *pClump);
RpHAnimHierarchy *GetAnimHierarchyFromFrame(RwFrame *pFrame);
RpHAnimHierarchy *GetAnimHierarchyFromClump(RpClump *pClump);
RpAtomic *AtomicRemoveAnimFromSkinCB(RpAtomic *pAtomic, void *data);
bool SetFilterModeOnAtomicsTextures(RpAtomic *pAtomic, RwTextureFilterMode filterMode);
bool8 RpGeometryReplaceOldMaterialWithNewMaterial(RpGeometry *pGeometry, RpMaterial *pOldMaterial,
                                                  RpMaterial *pNewMaterial);
RwTexture *RwTexDictionaryFindHashNamedTexture(RwTexDictionary *pTxd, uint32 hashKey);
RpClump *RpClumpGetBoundingSphere(RpClump *pClump, RwSphere *pSphere, bool bUseLTM);

// PC's wrappers round the device's Im2D functions; the PS2 has none: its callers go through the open device's
// pointers in place (CPostEffects::DrawQuad, 512d40, jalr's fpIm2DRenderPrimitive)
#define RwIm2DRenderPrimitive_BUGFIX RwIm2DRenderPrimitive
#define RwIm2DRenderIndexedPrimitive_BUGFIX RwIm2DRenderIndexedPrimitive
#define RwIm2DRenderLine_BUGFIX RwIm2DRenderLine
#define RwIm2DRenderTriangle_BUGFIX RwIm2DRenderTriangle
// RpClumpConvertGeometryToTL/TS aren't declared here either: Android's handy.h declares neither, and handy.cpp defines
// them before any use. Android's handy.h hasn't SkinGetBonePositionsToTable either (Android's RpAnimBlendClump.cpp:17
// declares it itself); this is its home, for RpAnimBlendClump.cpp
void SkinGetBonePositionsToTable(RpClump *pClump, RwV3d *pBoneTable);
// RwIm2DRenderTriangle_BUGFIX isn't declared here: Android's handy.h declares the other three and not it (handy.cpp
// defines it, as libGTASA's DWARF has it), and nothing outside handy.cpp calls it

// PC's tests pAtomic, where Android's doesn't. The PS2's is a macro: C2dEffect::Shutdown (inlined in the 2d effect
// plugin's destructor, 0x4A3310) reads attr.rs.m_rsAtomic again for each use. It destroys the frame before
// detaching it (CEntity::DestroyEffects too)
#define DESTROYATOMIC(pAtomic)                                                                                         \
    if (pAtomic)                                                                                                       \
    {                                                                                                                  \
        RwFrame *pFrame = RpAtomicGetFrame(pAtomic);                                                                   \
        if (pFrame)                                                                                                    \
        {                                                                                                              \
            RwFrameDestroy(pFrame);                                                                                    \
            RpAtomicSetFrame(pAtomic, NULL);                                                                           \
        }                                                                                                              \
        RpAtomicDestroy(pAtomic);                                                                                      \
    }

inline RpAtomic *GETATOMICFROMCLUMP(RpClump *pClump)
{
    return GetFirstAtomic(pClump);
}

inline RpHAnimHierarchy *GETANIMHIERARCHYFROMCLUMP(RpClump *pClump)
{
    return GetAnimHierarchyFromClump(pClump);
}

inline RpSkin *GETSKINFROMATOMIC(RpAtomic *pAtomic)
{
    return RpSkinGeometryGetSkin(RpAtomicGetGeometry(pAtomic));
}

inline RpHAnimHierarchy *GETANIMHIERARCHYFROMATOMIC(RpAtomic *pAtomic)
{
    return RpSkinAtomicGetHAnimHierarchy(pAtomic);
}

inline RpHAnimHierarchy *GETANIMHIERARCHYFROMSKINCLUMP(RpClump *pClump)
{
    return GetAnimHierarchyFromSkinClump(pClump);
}

inline bool IsClumpSkinned(RpClump *pClump)
{
    RpAtomic *pAtomic = GetFirstAtomic(pClump);
    if (pAtomic)
    {
        RpSkin *pSkin = RpSkinGeometryGetSkin(RpAtomicGetGeometry(pAtomic));
        return pSkin != NULL;
    }
    return false;
}
