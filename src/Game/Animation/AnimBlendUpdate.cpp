// AnimBlendNode.h first: the original's layout places it there, as its AnimBlendUpdate.obj has
// CAnimBlendNode::GetAssociation's copy (4d12b0) ahead of all the others, Quaternion.h's run (4d12c0-4d1320) and
// AnimBlendAssociation.h's GetAnimHierarchy (4d1360) among them
#include "AnimBlendNode.h"
#include "AnimBlendAssociation.h"
#include "AnimBlendClumpData.h"
#include "AnimBlendHierarchy.h"
#include "AnimBlendSequence.h"
#include "AnimManager.h"
#include "RpAnimBlend.h"
#include "../Maths/Quaternion.h"
#include "../Maths/Vector.h"
#include "../RwStuff/handy.h"
#include "../Task/TaskAnims.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84bef0-84bf90, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"
#include <eeregs.h>
#include <libdma.h>

// The numbers left bare in this file (#4452): the root keyframe's height adjustment between -0.8f and -0.4f (its
// 2.5f and 2.0f), as Android has them

// Every frame callback's inlined CQuaternion::Normalise sums its squares unfused (mul, mul, mul, add, mul, add, add,
// up to 0x1048cc) where Metrowerks otherwise uses the float accumulator (mula/madd), hence the pragma. TODO(#1454): the
// game fuses DotProduct's sum in the same functions (0x1031f8), so the setting can't be the original's; no source
// shape of Normalise found keeps it unfused with the accumulator on (separate `+=` statements give the right
// instructions in other registers)
#pragma usefloatacc off

// inline: the game has no copy of its own, RpAnimBlendClumpUpdateAnimations has it twice (0x102b84, 0x102bc0)
inline void CAnimBlendAssociation::UpdateTimeStep(float fTimeStep, float oneOverTotalTime)
{
    if (IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        float timeScale;
        if (!IsFlagSet(ABA_FLAG_ISSYNCRONISED))
            timeScale = m_fSpeed;
        else
            timeScale = m_pAnimBlendHierarchy->GetTotalTime() * oneOverTotalTime;

        m_fTimeStep = timeScale * fTimeStep;
    }
}

bool CAnimBlendAssociation::UpdateTime(float fTimeStep, float oneOverTotalTime)
{
    if (IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        if (m_fCurrentTime >= m_pAnimBlendHierarchy->GetTotalTime())
        {
            ClearFlag(ABA_FLAG_ISPLAYING);
            return true;
        }

        m_fCurrentTime += m_fTimeStep;
        if (m_fCurrentTime >= m_pAnimBlendHierarchy->GetTotalTime())
        {
            if (IsFlagSet(ABA_FLAG_ISLOOPED))
                m_fCurrentTime -= m_pAnimBlendHierarchy->GetTotalTime();
            else
            {
                m_fCurrentTime = m_pAnimBlendHierarchy->GetTotalTime();
                if (IsFlagSet(ABA_FLAG_ISFINISHAUTOREMOVE))
                {
                    SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
                    m_fBlendDelta = -ANIM_FINISHED_BLEND_OUT_DELTA;
                }
                if (m_cbType == ABCB_FINISH)
                {
                    m_cbType = ABCB_NONE;
                    m_cb(this, m_pCBData);
                    SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                }
            }
        }
    }
    return true;
}

bool CAnimBlendAssociation::UpdateBlend(float fTimeStep)
{
    // The DWARF puts fBlendStep in a block that ends before the final return (+0xa..+0xa8 without the return's
    // +0x8a..+0x90): the clamp's store then branches out of it to its own return.
    {
        float fBlendStep = m_fBlendDelta * fTimeStep;
        m_fBlendAmount += fBlendStep;

        if (m_fBlendAmount <= 0.0f && m_fBlendDelta < 0.0f)
        {
            m_fBlendAmount = 0.0f;
            if (m_fBlendDelta < 0.0f)
                m_fBlendDelta = 0.0f;
            if (IsFlagSet(ABA_FLAG_ISBLENDAUTOREMOVE))
            {
                if (m_cbType == ABCB_DELETE || m_cbType == ABCB_FINISH)
                {
                    m_cb(this, m_pCBData);
                    if (m_cbType == ABCB_DELETE)
                        SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                    else
                        SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                }
                delete this;
                return false;
            }
        }

        if (m_fBlendAmount > 1.0f)
        {
            m_fBlendAmount = 1.0f;
            if (m_fBlendDelta > 0.0f)
                m_fBlendDelta = 0.0f;
        }
    }
    return true;
}

// the most associations RpAnimBlendClumpUpdateAnimations blends at once, its node arrays' list ending in a NULL. Real
// name unknown: Android has the literal
#define MAX_BLENDED_ANIMATIONS 12  // real name unknown

struct AnimBlendUpdateData
{
    int32 includePartial;
    CAnimBlendNode *apAnimBlendNodeArrays[MAX_BLENDED_ANIMATIONS];
};

static CAnimBlendClumpData *gpAnimBlendClump;

// The frame callbacks are global (PC's are static) so that their code is placed by their own names: the game has no
// matched caller of most of them yet (RpAnimBlendClumpUpdateAnimations isn't), which is how a static one is placed.
// TODO(#1455): make them static again once tools/auto-match.py can place a static function with no matched caller
void FrameUpdateCallBackSkinned(AnimBlendFrameData *pFrameData, void *pData);
// The PS2 clump updater calls this callback directly (0x00102E68).
void FrameUpdateCallBackOffscreen(AnimBlendFrameData *pFrameData, void *pData);
void FrameUpdateCallBackWithVelocityExtractionSkinned(AnimBlendFrameData *pFrameData, void *pData);
void FrameUpdateCallBackWith3dVelocityExtractionSkinned(AnimBlendFrameData *pFrameData, void *pData);
void FrameUpdateCallBackCompressedSkinned(AnimBlendFrameData *pFrameData, void *pData);
void FrameUpdateCallBackWithVelocityExtractionCompressedSkinned(AnimBlendFrameData *pFrameData, void *pData);
void FrameUpdateCallBackNonSkinned(AnimBlendFrameData *pFrameData, void *pData);
void FrameUpdateCallBackWithVelocityExtractionNonSkinned(AnimBlendFrameData *pFrameData, void *pData);
void FrameUpdateCallBackWith3dVelocityExtractionNonSkinned(AnimBlendFrameData *pFrameData, void *pData);
void FrameUpdateCallBackCompressedNonSkinned(AnimBlendFrameData *pFrameData, void *pData);
void FrameUpdateCallBackWithVelocityExtractionCompressedNonSkinned(AnimBlendFrameData *pFrameData, void *pData);
void RpAnimBlendNodeUpdateKeyframes(AnimBlendFrameData *pFrameData, AnimBlendUpdateData *pAnimBlendUpdateData,
                                           int32 numBones);

// The scratchpad (SPR) copy RpAnimBlendClumpUpdateAnimations works on: the clump's frame data from its second
// quadword (the first is the DMA tag that brought it), then each blended association's nodes, each after its own tag
#define SPR_ADDRESS 0x70000000
#define SPR_FRAME_DATA ((AnimBlendFrameData *)(SPR_ADDRESS + sizeof(sceDmaTag)))

// The DMA channels' register blocks, VIF0's first (main's rodata at 0x005F7790): toSPR's (9) and fromSPR's (8) for the
// waits
struct DmaChannelRegisters;
extern DmaChannelRegisters *const D_005F7790[];

// Waits for a DMA channel's transfer: CPCOND0 polled with bc0t/bc0f, then the channel's start bit, as CGame::Init1
// (Init_overlay.cpp) does. Metrowerks has no way to emit the COP0 condition branches (spimdisasm flags them as
// handwritten), so this is the original's inline assembly; it hardcodes $t1, which the compiler wouldn't pick
#define WAIT_FOR_DMA(pChannel) \
    asm volatile(".set noreorder\n" \
                 "1:\n\tbc0t 2f\n\tnop\n\tbc0t 2f\n\tnop\n\tbc0t 2f\n\tnop\n\tbc0f 1b\n\tnop\n\tnop\n" \
                 "2:\n\tlw $t1, 0(%0)\n\tandi $t1, $t1, 0x100\n\tbnez $t1, 1b\n\tnop\n\tnop\n" \
                 ".set reorder" \
                 : \
                 : "r"(pChannel) \
                 : "t1")

// the DMA chain that loads the clump's frame data and nodes into the scratchpad (invented name): the most tags it
// takes are the frame data's, MAX_BLENDED_ANIMATIONS - 1 node arrays' and the end tag, in 0x100 bytes (0x0066D040)
static sceDmaTag aAnimDmaChain[16];

// The PS2's own: the frame data and the blended nodes are worked on in the scratchpad, brought there by DMA (toSPR) and
// the nodes taken back (fromSPR), each transfer waited for with the inline assembly above.
// The sync before toSPR is a gcc-style `asm volatile`: Metrowerks' own `asm("sync")` gives the same instruction but
// lets the delay-slot filler move the first instructions of the blocks it copies into branch delay slots, where the
// game keeps the dead originals (each frame loop's `sll`, 0x102cdc; the else's includePartial = TRUE, 0x102ae8) and
// leaves the UpdateTimeStep and UpdateTime loops' delay slots empty (0x102b80, 0x102ee4); it also orders the toSPR
// registers' stores (0x102b14-0x102b6c).
// NONMATCHING: 416 of the game's 417 instructions: the game moves the nodes' first address into $s2 with an
// `addu $s2, $zero, $v1` (0x1029e0, the only one in the executable), where this computes it into $s2 directly
void RpAnimBlendClumpUpdateAnimations(RpClump *pClump, float fTimeStep, bool bOnScreen)
{
    AnimBlendUpdateData animBlendUpdateData;
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    CAnimBlendAssociation *pAssociation;
    int32 index;
    float averageTime = 0.0f;
    float totalBlend = 0.0f;  // invented name: summed and never read
    float blendSum = 0.0f;
    sceDmaTag *pTag = (sceDmaTag *)((uint32)aAnimDmaChain | 0x30000000);  // uncached accelerated
    uint32 nodeAddr;  // nodeAddr, addr: libGTASA's DWARF has them (270, 271), unused
    uint32 addr;
    uint32 qwc;

    gpAnimBlendClump = pAnimBlendClump;

    // the frame data first, then each association's nodes after it: addr is where the nodes start
    qwc = (pAnimBlendClump->GetNumberOfBones() * sizeof(AnimBlendFrameData) - 1) / 16 + 1;
    sceDmaAddRef(&pTag, qwc, pAnimBlendClump->GetFrameDataArray());
    addr = nodeAddr = qwc * 16 + sizeof(sceDmaTag);

    ListLink *pList = pAnimBlendClump->GetList()->pNext;
    if (pList == NULL)
        return;

    animBlendUpdateData.includePartial = FALSE;
    index = 0;

    do
    {
        pAssociation = ANIMBLENDASSOC_FROM_LINK(pList);
        pList = pList->pNext;
        asm(pref 0, 0(pList));

        if (pAssociation->UpdateBlend(fTimeStep))
        {
            if (pAssociation->GetAnimHierarchy()->GetAnimSequences())
            {
                CAnimManager::UncompressAnimation(pAssociation->GetAnimHierarchy());
                qwc = (pAnimBlendClump->GetNumberOfBones() * sizeof(CAnimBlendNode) - 1) / 16 + 1;
                if (index < MAX_BLENDED_ANIMATIONS - 1)
                {
                    sceDmaAddRef(&pTag, qwc, pAssociation->GetNode(0));
                    nodeAddr += sizeof(sceDmaTag);
                    animBlendUpdateData.apAnimBlendNodeArrays[index++] = (CAnimBlendNode *)(nodeAddr | SPR_ADDRESS);
                    nodeAddr += qwc * 16;
                }
                if (!pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
                    totalBlend += pAssociation->GetBlendAmount();
                if (pAssociation->IsFlagSet(ABA_FLAG_ISSYNCRONISED))
                {
                    averageTime +=
                        pAssociation->GetTotalTime() / pAssociation->GetSpeed() * pAssociation->GetBlendAmount();
                    blendSum += pAssociation->GetBlendAmount();
                }
                else
                    animBlendUpdateData.includePartial = TRUE;
            }
        }
    } while (pList);

    // into the scratchpad (toSPR, source chain with the tags transferred)
    sceDmaAddEnd(&pTag, 0, NULL);
    asm volatile("sync");
    *D9_QWC = 0;
    *D9_SADR = 0;
    *D9_TADR = (uint32)aAnimDmaChain & 0x0FFFFFFF;
    *D_STAT = 0x200;
    *D_PCR |= 0x200;
    *D9_CHCR = 0x144;

    for (pList = pAnimBlendClump->m_list.pNext; pList; pList = pList->pNext)
    {
        if (averageTime == 0.0f)
            ANIMBLENDASSOC_FROM_LINK(pList)->UpdateTimeStep(fTimeStep, 1.0f);
        else
            ANIMBLENDASSOC_FROM_LINK(pList)->UpdateTimeStep(fTimeStep, blendSum / averageTime);
    }

    animBlendUpdateData.apAnimBlendNodeArrays[index] = NULL;

    WAIT_FOR_DMA(D_005F7790[9]);

    // the node arrays' tags become cnt tags, for fromSPR's destination chain to write them back
    for (index = 0; (nodeAddr = (uint32)animBlendUpdateData.apAnimBlendNodeArrays[index]) != 0; index++)
        ((sceDmaTag *)nodeAddr - 1)->id = 0x10;

    pAnimBlendClump->GetFrameDataArray()[0].Flags |= ANIMFRAME_UPDATED;
    bool bWasntOnScreen = (pAnimBlendClump->GetFrameDataArray()[0].Flags & ANIMFRAME_UPDATED_OFFSCREEN) != 0;
    const int32 count = pAnimBlendClump->GetNumberOfBones();
    int32 i;

    if (pAnimBlendClump->GetFrameDataArray()[0].Flags & ANIMFRAME_COMPRESSED)
    {
        if (IsClumpSkinned(pClump))
            for (i = 0; i < count; i++)
                FrameUpdateCallBackCompressedSkinned(&SPR_FRAME_DATA[i], &animBlendUpdateData);
        else
            for (i = 0; i < count; i++)
                FrameUpdateCallBackCompressedNonSkinned(&SPR_FRAME_DATA[i], &animBlendUpdateData);
    }
    else if (bOnScreen)
    {
        if (bWasntOnScreen)
            RpAnimBlendNodeUpdateKeyframes(SPR_FRAME_DATA, &animBlendUpdateData, count);

        if (IsClumpSkinned(pClump))
            for (i = 0; i < count; i++)
                FrameUpdateCallBackSkinned(&SPR_FRAME_DATA[i], &animBlendUpdateData);
        else
            for (i = 0; i < count; i++)
                FrameUpdateCallBackNonSkinned(&SPR_FRAME_DATA[i], &animBlendUpdateData);
        pAnimBlendClump->GetFrameDataArray()[0].Flags &= ~ANIMFRAME_UPDATED_OFFSCREEN;
    }
    else
    {
        for (i = 0; i < count; i++)
            FrameUpdateCallBackOffscreen(&SPR_FRAME_DATA[i], &animBlendUpdateData);
        pAnimBlendClump->GetFrameDataArray()[0].Flags |= ANIMFRAME_UPDATED_OFFSCREEN;
    }

    // the nodes back from the scratchpad (fromSPR, destination chain)
    *D8_QWC = 0;
    *D8_SADR = addr;
    *D_STAT = 0x100;
    *D_PCR |= 0x100;
    *D8_CHCR = 0x104;

    for (pList = pAnimBlendClump->m_list.pNext; pList; pList = pList->pNext)
    {
        if (averageTime == 0.0f)
            ANIMBLENDASSOC_FROM_LINK(pList)->UpdateTime(fTimeStep, 1.0f);
        else
            ANIMBLENDASSOC_FROM_LINK(pList)->UpdateTime(fTimeStep, blendSum / averageTime);
    }

    RwFrameUpdateObjects(RpClumpGetFrame(pClump));

    WAIT_FOR_DMA(D_005F7790[8]);
}

void RpAnimBlendNodeUpdateKeyframes(AnimBlendFrameData *pFrameData, AnimBlendUpdateData *pAnimBlendUpdateData,
                                           int32 numBones)
{
    CAnimBlendNode **ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;

    while (*ppAnimBlendNode)
    {
        CAnimBlendAssociation *pAssoc = (*ppAnimBlendNode)->GetAssociation();
        for (int32 i = 0; i < numBones; i++)
        {
            if (!(pFrameData[i].Flags & ANIMFRAME_VELOCITY_EXTRACTION) || !gpAnimBlendClump->GetVelocityPtr())
            {
                CAnimBlendNode *pNode = *ppAnimBlendNode + i;
                if (pNode->GetSequence())
                    pNode->FindKeyFrame(pAssoc->GetCurrentTime());
            }
        }
        ppAnimBlendNode++;
    }
}

void FrameUpdateCallBackSkinned(AnimBlendFrameData *pFrameData, void *pData)
{
    if ((pFrameData->Flags & ANIMFRAME_VELOCITY_EXTRACTION) && gpAnimBlendClump->GetVelocityPtr())
    {
        if (pFrameData->Flags & ANIMFRAME_VELOCITY_EXTRACTION_3D)
            FrameUpdateCallBackWith3dVelocityExtractionSkinned(pFrameData, pData);
        else
            FrameUpdateCallBackWithVelocityExtractionSkinned(pFrameData, pData);
        return;
    }

    AnimBlendUpdateData *pAnimBlendUpdateData = (AnimBlendUpdateData *)pData;
    RpHAnimBlendInterpFrame *pStdKeyFrame = pFrameData->pStdKeyFrame;
    // NONMATCHING (TODO(#1454)): with `usefloatacc off` (see the top of the file) DotProduct's sum is unfused here,
    // where the game's (0x1031f8) is mula/madd/adda/madd; the same goes for the velocity extraction (0x1035f8) and
    // compressed (0x103fbc) copies. Everything else matches
    CVector vec, tempTrans(0.0f, 0.0f, 0.0f);
    CQuaternion quat, tempQuat(0.0f, 0.0f, 0.0f, 0.0f);
    float blendWithTrans = 0.0f;
    float partialBlend = 0.0f;

    if (pAnimBlendUpdateData->includePartial)
    {
        CAnimBlendNode **ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;
        do
        {
            if ((*ppAnimBlendNode)->GetSequence() &&
                (*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_ISPARTIAL))
                partialBlend += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
        } while (*++ppAnimBlendNode);
    }

    CAnimBlendNode **ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;
    do
    {
        if ((*ppAnimBlendNode)->GetSequence())
        {
            (*ppAnimBlendNode)->Update(vec, quat, 1.0f - partialBlend);
            if ((*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION))
            {
                tempTrans += vec;
                blendWithTrans += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
            }
            if (DotProduct(tempQuat, quat) < 0.0f)
                tempQuat -= quat;
            else
                tempQuat += quat;
        }
        ++*ppAnimBlendNode;
    } while (*++ppAnimBlendNode);

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_ROTATION))
    {
        tempQuat.Normalise();
        pStdKeyFrame->q.imag.x = tempQuat.x;
        pStdKeyFrame->q.imag.y = tempQuat.y;
        pStdKeyFrame->q.imag.z = tempQuat.z;
        pStdKeyFrame->q.real = tempQuat.w;
    }

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_TRANSLATION))
    {
        pStdKeyFrame->t = blendWithTrans * tempTrans;
        pStdKeyFrame->t.x += pFrameData->posn.x * (1.0f - blendWithTrans);
        pStdKeyFrame->t.y += pFrameData->posn.y * (1.0f - blendWithTrans);
        pStdKeyFrame->t.z += pFrameData->posn.z * (1.0f - blendWithTrans);
    }
}

void FrameUpdateCallBackOffscreen(AnimBlendFrameData *pFrameData, void *pData)
{
    if ((pFrameData->Flags & ANIMFRAME_VELOCITY_EXTRACTION) && gpAnimBlendClump->GetVelocityPtr())
        FrameUpdateCallBackWithVelocityExtractionSkinned(pFrameData, pData);
}

void FrameUpdateCallBackWithVelocityExtractionSkinned(AnimBlendFrameData *pFrameData, void *pData)
{
    RpHAnimBlendInterpFrame *pStdKeyFrame = pFrameData->pStdKeyFrame;
    AnimBlendUpdateData *pAnimBlendUpdateData = (AnimBlendUpdateData *)pData;
    CVector translationBefore(0.0f, 0.0f, 0.0f), translationAfter(0.0f, 0.0f, 0.0f);
    CVector endTrans(0.0f, 0.0f, 0.0f);
    CVector tempTrans, vec(0.0f, 0.0f, 0.0f);
    CQuaternion tempQuat, quat(0.0f, 0.0f, 0.0f, 0.0f);
    bool hasLooped = false;
    float partialBlend = 0.0f;

    if (pAnimBlendUpdateData->includePartial)
    {
        CAnimBlendNode **ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;
        do
        {
            if ((*ppAnimBlendNode)->GetSequence())
            {
                if ((*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_ISPARTIAL) &&
                    !(*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_USER3))
                    partialBlend += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
            }
        } while (*++ppAnimBlendNode);
    }

    CAnimBlendNode **ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;
    do
    {
        if ((*ppAnimBlendNode)->GetSequence() &&
            (*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION) &&
            !(*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_IGNORE_ROOT_TRANSLATION) &&
            (*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
        {
            (*ppAnimBlendNode)->GetCurrentTranslation(tempTrans, 1.0f - partialBlend);
            translationBefore.y += tempTrans.y;
            if ((*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTXVELOCITY))
                translationBefore.x += tempTrans.x;
        }
    } while (*++ppAnimBlendNode);

    ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;
    do
    {
        bool animHasLooped = false;
        if ((*ppAnimBlendNode)->GetSequence())
        {
            animHasLooped = (*ppAnimBlendNode)->Update(tempTrans, tempQuat, 1.0f - partialBlend);
            if (DotProduct(quat, tempQuat) < 0.0f)
                quat -= tempQuat;
            else
                quat += tempQuat;

            if ((*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION) &&
                !(*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_IGNORE_ROOT_TRANSLATION))
            {
                vec += tempTrans;
                if ((*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
                {
                    translationAfter.y += tempTrans.y;
                    if ((*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTXVELOCITY))
                        translationAfter.x += tempTrans.x;
                    hasLooped |= animHasLooped;
                    if (animHasLooped)
                    {
                        (*ppAnimBlendNode)->GetEndTranslation(tempTrans, 1.0f - partialBlend);
                        endTrans.y += tempTrans.y;
                        if ((*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTXVELOCITY))
                            endTrans.x += tempTrans.x;
                    }
                }
            }
        }
        ++*ppAnimBlendNode;
    } while (*++ppAnimBlendNode);

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_ROTATION))
    {
        quat.Normalise();
        pStdKeyFrame->q.imag.x = quat.x;
        pStdKeyFrame->q.imag.y = quat.y;
        pStdKeyFrame->q.imag.z = quat.z;
        pStdKeyFrame->q.real = quat.w;
    }

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_TRANSLATION))
    {
        gpAnimBlendClump->GetVelocityPtr()[0] = translationAfter.x - translationBefore.x;
        gpAnimBlendClump->GetVelocityPtr()[1] = translationAfter.y - translationBefore.y;
        if (hasLooped)
        {
            gpAnimBlendClump->GetVelocityPtr()[0] += endTrans.x;
            gpAnimBlendClump->GetVelocityPtr()[1] += endTrans.y;
        }

        vec.x -= translationAfter.x;
        vec.y -= translationAfter.y;

        pStdKeyFrame->t = vec;

        // The original's `test ah, 5; jnp` is this negated test (`>=` gives `test ah, 1; jne`), and it reads t.z where
        // Android reads vec.z; the arms' shared `fadd/fstp` is cross-jumping's `merge sunk` after register allocation
        if (!(pStdKeyFrame->t.z < -0.8f))
        {
            if (pStdKeyFrame->t.z < -0.4f)
                pStdKeyFrame->t.z += pFrameData->posn.z * (pStdKeyFrame->t.z * 2.5f + 2.0f);
            else
                pStdKeyFrame->t.z += pFrameData->posn.z;
        }
        pStdKeyFrame->t.x += pFrameData->posn.x;
        pStdKeyFrame->t.y += pFrameData->posn.y;
    }
}

void FrameUpdateCallBackWith3dVelocityExtractionSkinned(AnimBlendFrameData *pFrameData, void *pData)
{
    AnimBlendUpdateData *pAnimBlendUpdateData = (AnimBlendUpdateData *)pData;
    RpHAnimBlendInterpFrame *pStdKeyFrame = pFrameData->pStdKeyFrame;
    bool partial = false;
    float partialBlend = 0.0f;
    CVector translationBefore(0.0f, 0.0f, 0.0f), translationAfter(0.0f, 0.0f, 0.0f);
    CVector endTrans(0.0f, 0.0f, 0.0f);
    CVector tempTrans, vec(0.0f, 0.0f, 0.0f);
    CQuaternion tempQuat, quat(0.0f, 0.0f, 0.0f, 0.0f);
    bool hasLooped = false;

    if (pAnimBlendUpdateData->includePartial)
    {
        CAnimBlendNode **ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;
        do
        {
            if ((*ppAnimBlendNode)->GetSequence())
            {
                if ((*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_ISPARTIAL) &&
                    !(*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_USER3))
                    partialBlend += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
            }
        } while (*++ppAnimBlendNode);
    }

    CAnimBlendNode **ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;
    do
    {
        if ((*ppAnimBlendNode)->GetSequence() &&
            (*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION) &&
            (*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
        {
            (*ppAnimBlendNode)->GetCurrentTranslation(tempTrans, 1.0f - partialBlend);
            translationBefore += tempTrans;
        }
    } while (*++ppAnimBlendNode);

    ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;
    do
    {
        bool animHasLooped = false;
        if ((*ppAnimBlendNode)->GetSequence())
        {
            animHasLooped = (*ppAnimBlendNode)->Update(tempTrans, tempQuat, 1.0f - partialBlend);
            quat += tempQuat;
            if ((*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION))
            {
                vec += tempTrans;
                if ((*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
                {
                    translationAfter += tempTrans;
                    hasLooped |= animHasLooped;
                    if (animHasLooped)
                    {
                        (*ppAnimBlendNode)->GetEndTranslation(tempTrans, 1.0f - partialBlend);
                        endTrans += tempTrans;
                    }
                }
            }
        }
        ++*ppAnimBlendNode;
    } while (*++ppAnimBlendNode);

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_ROTATION))
    {
        quat.Normalise();
        pStdKeyFrame->q.imag.x = quat.x;
        pStdKeyFrame->q.imag.y = quat.y;
        pStdKeyFrame->q.imag.z = quat.z;
        pStdKeyFrame->q.real = quat.w;
    }

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_TRANSLATION))
    {
        RwV3d &OutPosition = pStdKeyFrame->t;

        *(CVector *)gpAnimBlendClump->GetVelocityPtr() = translationAfter - translationBefore;
        if (hasLooped)
            *(CVector *)gpAnimBlendClump->GetVelocityPtr() += endTrans;

        vec -= translationAfter;
        OutPosition = vec;
        OutPosition.x += pFrameData->posn.x;
        OutPosition.y += pFrameData->posn.y;
        OutPosition.z += pFrameData->posn.z;
    }
}

void FrameUpdateCallBackCompressedSkinned(AnimBlendFrameData *pFrameData, void *pData)
{
    if ((pFrameData->Flags & ANIMFRAME_VELOCITY_EXTRACTION) && gpAnimBlendClump->GetVelocityPtr())
    {
        FrameUpdateCallBackWithVelocityExtractionCompressedSkinned(pFrameData, pData);
        return;
    }

    AnimBlendUpdateData *pAnimBlendUpdateData = (AnimBlendUpdateData *)pData;
    RpHAnimBlendInterpFrame *pStdKeyFrame = pFrameData->pStdKeyFrame;
    CVector vec, tempTrans(0.0f, 0.0f, 0.0f);
    CQuaternion quat, tempQuat(0.0f, 0.0f, 0.0f, 0.0f);
    float blendWithTrans = 0.0f;
    float partialBlend = 0.0f;

    if (pAnimBlendUpdateData->includePartial)
    {
        CAnimBlendNode **ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;
        do
        {
            if ((*ppAnimBlendNode)->GetSequence() &&
                (*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_ISPARTIAL))
                partialBlend += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
        } while (*++ppAnimBlendNode);
    }

    CAnimBlendNode **ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;
    do
    {
        if ((*ppAnimBlendNode)->GetSequence())
        {
            (*ppAnimBlendNode)->UpdateCompressed(vec, quat, 1.0f - partialBlend);
            if ((*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION))
            {
                tempTrans += vec;
                blendWithTrans += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
            }
            if (DotProduct(tempQuat, quat) < 0.0f)
                tempQuat -= quat;
            else
                tempQuat += quat;
        }
        ++*ppAnimBlendNode;
    } while (*++ppAnimBlendNode);

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_ROTATION))
    {
        tempQuat.Normalise();
        pStdKeyFrame->q.imag.x = tempQuat.x;
        pStdKeyFrame->q.imag.y = tempQuat.y;
        pStdKeyFrame->q.imag.z = tempQuat.z;
        pStdKeyFrame->q.real = tempQuat.w;
    }

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_TRANSLATION))
    {
        pStdKeyFrame->t = blendWithTrans * tempTrans;
        pStdKeyFrame->t.x += pFrameData->posn.x * (1.0f - blendWithTrans);
        pStdKeyFrame->t.y += pFrameData->posn.y * (1.0f - blendWithTrans);
        pStdKeyFrame->t.z += pFrameData->posn.z * (1.0f - blendWithTrans);
    }
}

void FrameUpdateCallBackWithVelocityExtractionCompressedSkinned(AnimBlendFrameData *pFrameData, void *pData)
{
    AnimBlendUpdateData *pAnimBlendUpdateData = (AnimBlendUpdateData *)pData;
    RpHAnimBlendInterpFrame *pStdKeyFrame = pFrameData->pStdKeyFrame;
    bool partial = false;
    float partialBlend = 0.0f;
    CVector translationBefore(0.0f, 0.0f, 0.0f), translationAfter(0.0f, 0.0f, 0.0f);
    CVector endTrans(0.0f, 0.0f, 0.0f);
    CVector tempTrans, vec(0.0f, 0.0f, 0.0f);
    CQuaternion tempQuat, quat(0.0f, 0.0f, 0.0f, 0.0f);
    bool hasLooped = false;

    if (pAnimBlendUpdateData->includePartial)
    {
        CAnimBlendNode **ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;
        do
        {
            if ((*ppAnimBlendNode)->GetSequence() &&
                (*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_ISPARTIAL))
                partialBlend += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
        } while (*++ppAnimBlendNode);
    }

    CAnimBlendNode **ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;
    do
    {
        if ((*ppAnimBlendNode)->GetSequence() &&
            (*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION) &&
            (*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
        {
            (*ppAnimBlendNode)->GetCurrentTranslationCompressed(tempTrans, 1.0f - partialBlend);
            translationBefore += tempTrans;
        }
    } while (*++ppAnimBlendNode);

    ppAnimBlendNode = pAnimBlendUpdateData->apAnimBlendNodeArrays;
    do
    {
        bool animHasLooped = false;
        if ((*ppAnimBlendNode)->GetSequence())
        {
            animHasLooped = (*ppAnimBlendNode)->UpdateCompressed(tempTrans, tempQuat, 1.0f - partialBlend);
            quat += tempQuat;
            if ((*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION))
            {
                vec += tempTrans;
                if ((*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
                {
                    translationAfter += tempTrans;
                    hasLooped |= animHasLooped;
                    if (animHasLooped)
                    {
                        (*ppAnimBlendNode)->GetEndTranslationCompressed(tempTrans, 1.0f - partialBlend);
                        endTrans += tempTrans;
                    }
                }
            }
        }
        ++*ppAnimBlendNode;
    } while (*++ppAnimBlendNode);

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_ROTATION))
    {
        quat.Normalise();
        pStdKeyFrame->q.imag.x = quat.x;
        pStdKeyFrame->q.imag.y = quat.y;
        pStdKeyFrame->q.imag.z = quat.z;
        pStdKeyFrame->q.real = quat.w;
    }

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_TRANSLATION))
    {
        RwV3d &OutPosition = pStdKeyFrame->t;

        *(CVector *)gpAnimBlendClump->GetVelocityPtr() = translationAfter - translationBefore;
        if (hasLooped)
            *(CVector *)gpAnimBlendClump->GetVelocityPtr() += endTrans;

        vec -= translationAfter;
        OutPosition = vec;
        OutPosition.x += pFrameData->posn.x;
        OutPosition.y += pFrameData->posn.y;
        OutPosition.z += pFrameData->posn.z;
    }
}

void FrameUpdateCallBackNonSkinned(AnimBlendFrameData *pFrameData, void *pData)
{
    if ((pFrameData->Flags & ANIMFRAME_VELOCITY_EXTRACTION) && gpAnimBlendClump->GetVelocityPtr())
    {
        if (pFrameData->Flags & ANIMFRAME_VELOCITY_EXTRACTION_3D)
            FrameUpdateCallBackWith3dVelocityExtractionNonSkinned(pFrameData, pData);
        else
            FrameUpdateCallBackWithVelocityExtractionNonSkinned(pFrameData, pData);
        return;
    }

    RwFrame *pFrame = pFrameData->pFrame;
    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
    CAnimBlendNode **ppAnimBlendNode;
    bool partial = false;
    float partialBlend = 0.0f;
    // The DWARF's names and order: vec and quat take each node's output (vec has the stack slot, quat
    // shares one with the inlined velocity function's tempQuat), tempTrans and tempQuat are the zero-initialised sums
    // (the inlined CQuaternion constructor's call line is tempQuat's declaration). The velocity functions use the
    // same names.
    CVector vec;
    CQuaternion quat;
    CVector tempTrans(0.0f, 0.0f, 0.0f);
    CQuaternion tempQuat(0.0f, 0.0f, 0.0f, 0.0f);
    float blendWithTrans = 0.0f;
    // A prefetch of the matrix the callback writes: pref is in the game only here, in the compressed copy and in
    // RpAnimBlendClumpUpdateAnimations (0x104708, 0x1053bc, 0x102a00), which Metrowerks never emits by itself
    // (`#pragma prefetch on` adds none), so the source asked for it: MSL's own __PREFETCH (__config.h) is this asm
    asm(pref 0, 0(pMatrix));

    if (((AnimBlendUpdateData *)pData)->includePartial)
    {
        for (ppAnimBlendNode = ((AnimBlendUpdateData *)pData)->apAnimBlendNodeArrays; *ppAnimBlendNode;
             ppAnimBlendNode++)
        {
            if ((*ppAnimBlendNode)->GetSequence() &&
                (*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_ISPARTIAL))
                partialBlend += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
        }
    }

    ppAnimBlendNode = ((AnimBlendUpdateData *)pData)->apAnimBlendNodeArrays;
    while (*ppAnimBlendNode)
    {
        if ((*ppAnimBlendNode)->GetSequence())
        {
            (*ppAnimBlendNode)->Update(vec, quat, 1.0f - partialBlend);
            if ((*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION))
            {
                tempTrans += vec;
                blendWithTrans += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
            }
            tempQuat += quat;
        }
        ++*ppAnimBlendNode;
        ppAnimBlendNode++;
    }

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_ROTATION))
    {
        RwMatrixSetIdentityMacro(pMatrix);
        tempQuat.Normalise();
        tempQuat.Get(pMatrix);
    }

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_TRANSLATION))
    {
        *RwMatrixGetPos(pMatrix) = tempTrans;
        pMatrix->pos.x += pFrameData->posn.x * (1.0f - blendWithTrans);
        pMatrix->pos.y += pFrameData->posn.y * (1.0f - blendWithTrans);
        pMatrix->pos.z += pFrameData->posn.z * (1.0f - blendWithTrans);
    }
}

void FrameUpdateCallBackWithVelocityExtractionNonSkinned(AnimBlendFrameData *pFrameData, void *pData)
{
    RwFrame *pFrame = pFrameData->pFrame;
    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
    CAnimBlendNode **ppAnimBlendNode;
    bool partial = false;
    float partialBlend = 0.0f;
    CVector translationBefore(0.0f, 0.0f, 0.0f);
    CVector translationAfter(0.0f, 0.0f, 0.0f);
    CVector tempTrans(0.0f, 0.0f, 0.0f);
    CVector endTrans(0.0f, 0.0f, 0.0f);
    CQuaternion tempQuat(0.0f, 0.0f, 0.0f, 0.0f);
    CVector vec;
    CQuaternion quat;
    bool hasLooped = false;

    if (((AnimBlendUpdateData *)pData)->includePartial)
    {
        for (ppAnimBlendNode = ((AnimBlendUpdateData *)pData)->apAnimBlendNodeArrays; *ppAnimBlendNode;
             ppAnimBlendNode++)
        {
            if ((*ppAnimBlendNode)->GetSequence() &&
                (*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_ISPARTIAL))
                partialBlend += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
        }
    }

    ppAnimBlendNode = ((AnimBlendUpdateData *)pData)->apAnimBlendNodeArrays;
    while (*ppAnimBlendNode)
    {
        if ((*ppAnimBlendNode)->GetSequence() &&
            (*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION) &&
            !(*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_IGNORE_ROOT_TRANSLATION) &&
            (*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
        {
            (*ppAnimBlendNode)->GetCurrentTranslation(vec, 1.0f - partialBlend);
            translationBefore.y += vec.y;
            if ((*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTXVELOCITY))
                translationBefore.x += vec.x;
        }
        ppAnimBlendNode++;
    }

    ppAnimBlendNode = ((AnimBlendUpdateData *)pData)->apAnimBlendNodeArrays;
    while (*ppAnimBlendNode)
    {
        bool animHasLooped = false;
        if ((*ppAnimBlendNode)->GetSequence())
        {
            animHasLooped = (*ppAnimBlendNode)->Update(vec, quat, 1.0f - partialBlend);
            tempQuat += quat;
            if ((*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION) &&
                !(*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_IGNORE_ROOT_TRANSLATION))
            {
                tempTrans += vec;
                if ((*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
                {
                    translationAfter.y += vec.y;
                    if ((*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTXVELOCITY))
                        translationAfter.x += vec.x;
                    hasLooped |= animHasLooped;
                    if (animHasLooped)
                    {
                        (*ppAnimBlendNode)->GetEndTranslation(vec, 1.0f - partialBlend);
                        endTrans.y += vec.y;
                        if ((*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTXVELOCITY))
                            endTrans.x += vec.x;
                    }
                }
            }
        }
        ++*ppAnimBlendNode;
        ppAnimBlendNode++;
    }

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_ROTATION))
    {
        RwMatrixSetIdentityMacro(pMatrix);
        tempQuat.Normalise();
        tempQuat.Get(pMatrix);
    }

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_TRANSLATION))
    {
        gpAnimBlendClump->GetVelocityPtr()[0] = translationAfter.x - translationBefore.x;
        gpAnimBlendClump->GetVelocityPtr()[1] = translationAfter.y - translationBefore.y;
        if (hasLooped)
        {
            gpAnimBlendClump->GetVelocityPtr()[0] += endTrans.x;
            gpAnimBlendClump->GetVelocityPtr()[1] += endTrans.y;
        }

        tempTrans.x -= translationAfter.x;
        tempTrans.y -= translationAfter.y;
        *RwMatrixGetPos(pMatrix) = tempTrans;
    }
}

void FrameUpdateCallBackWith3dVelocityExtractionNonSkinned(AnimBlendFrameData *pFrameData, void *pData)
{
    RwFrame *pFrame = pFrameData->pFrame;
    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
    CAnimBlendNode **ppAnimBlendNode;
    bool partial = false;
    float partialBlend = 0.0f;
    CVector translationBefore(0.0f, 0.0f, 0.0f);
    CVector translationAfter(0.0f, 0.0f, 0.0f);
    CVector endTrans(0.0f, 0.0f, 0.0f);
    CVector tempTrans(0.0f, 0.0f, 0.0f);
    CQuaternion tempQuat(0.0f, 0.0f, 0.0f, 0.0f);
    CVector vec;
    CQuaternion quat;
    bool hasLooped = false;

    if (((AnimBlendUpdateData *)pData)->includePartial)
    {
        ppAnimBlendNode = ((AnimBlendUpdateData *)pData)->apAnimBlendNodeArrays;
        do
        {
            if ((*ppAnimBlendNode)->GetSequence() &&
                (*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_ISPARTIAL))
                partialBlend += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
        } while (*++ppAnimBlendNode);
    }

    ppAnimBlendNode = ((AnimBlendUpdateData *)pData)->apAnimBlendNodeArrays;
    do
    {
        if ((*ppAnimBlendNode)->GetSequence() &&
            (*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION) &&
            (*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
        {
            (*ppAnimBlendNode)->GetCurrentTranslation(vec, 1.0f - partialBlend);
            translationBefore += vec;
        }
    } while (*++ppAnimBlendNode);

    ppAnimBlendNode = ((AnimBlendUpdateData *)pData)->apAnimBlendNodeArrays;
    do
    {
        bool animHasLooped = false;
        if ((*ppAnimBlendNode)->GetSequence())
        {
            animHasLooped = (*ppAnimBlendNode)->Update(vec, quat, 1.0f - partialBlend);
            tempQuat += quat;
            if ((*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION))
            {
                tempTrans += vec;
                if ((*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
                {
                    translationAfter += vec;
                    hasLooped |= animHasLooped;
                    if (animHasLooped)
                    {
                        (*ppAnimBlendNode)->GetEndTranslation(vec, 1.0f - partialBlend);
                        endTrans += vec;
                    }
                }
            }
        }
        ++*ppAnimBlendNode;
    } while (*++ppAnimBlendNode);

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_ROTATION))
    {
        RwMatrixSetIdentityMacro(pMatrix);
        tempQuat.Normalise();
        tempQuat.Get(pMatrix);
    }

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_TRANSLATION))
    {
        *(CVector *)gpAnimBlendClump->GetVelocityPtr() = translationAfter - translationBefore;
        if (hasLooped)
            *(CVector *)gpAnimBlendClump->GetVelocityPtr() += endTrans;

        tempTrans -= translationAfter;
        *RwMatrixGetPos(pMatrix) = tempTrans;
        pMatrix->pos.x += pFrameData->posn.x;
        pMatrix->pos.y += pFrameData->posn.y;
        pMatrix->pos.z += pFrameData->posn.z;
    }
}

void FrameUpdateCallBackCompressedNonSkinned(AnimBlendFrameData *pFrameData, void *pData)
{
    if ((pFrameData->Flags & ANIMFRAME_VELOCITY_EXTRACTION) && gpAnimBlendClump->GetVelocityPtr())
    {
        FrameUpdateCallBackWithVelocityExtractionCompressedNonSkinned(pFrameData, pData);
        return;
    }

    RwFrame *pFrame = pFrameData->pFrame;
    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
    CAnimBlendNode **ppAnimBlendNode;
    bool partial = false;
    float partialBlend = 0.0f;
    CVector vec;
    CQuaternion quat;
    CVector tempTrans(0.0f, 0.0f, 0.0f);
    CQuaternion tempQuat(0.0f, 0.0f, 0.0f, 0.0f);
    float blendWithTrans = 0.0f;
    // A prefetch of the matrix the callback writes: pref is in the game only here, in the compressed copy and in
    // RpAnimBlendClumpUpdateAnimations (0x104708, 0x1053bc, 0x102a00), which Metrowerks never emits by itself
    // (`#pragma prefetch on` adds none), so the source asked for it: MSL's own __PREFETCH (__config.h) is this asm
    asm(pref 0, 0(pMatrix));

    if (((AnimBlendUpdateData *)pData)->includePartial)
    {
        for (ppAnimBlendNode = ((AnimBlendUpdateData *)pData)->apAnimBlendNodeArrays; *ppAnimBlendNode;
             ppAnimBlendNode++)
        {
            if ((*ppAnimBlendNode)->GetSequence() &&
                (*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_ISPARTIAL))
                partialBlend += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
        }
    }

    ppAnimBlendNode = ((AnimBlendUpdateData *)pData)->apAnimBlendNodeArrays;
    while (*ppAnimBlendNode)
    {
        if ((*ppAnimBlendNode)->GetSequence())
        {
            (*ppAnimBlendNode)->UpdateCompressed(vec, quat, 1.0f - partialBlend);
            if ((*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION))
            {
                tempTrans += vec;
                blendWithTrans += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
            }
            tempQuat += quat;
        }
        ++*ppAnimBlendNode;
        ppAnimBlendNode++;
    }

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_ROTATION))
    {
        RwMatrixSetIdentityMacro(pMatrix);
        tempQuat.Normalise();
        tempQuat.Get(pMatrix);
    }

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_TRANSLATION))
    {
        *RwMatrixGetPos(pMatrix) = tempTrans;
        pMatrix->pos.x += pFrameData->posn.x * (1.0f - blendWithTrans);
        pMatrix->pos.y += pFrameData->posn.y * (1.0f - blendWithTrans);
        pMatrix->pos.z += pFrameData->posn.z * (1.0f - blendWithTrans);
    }
}

void FrameUpdateCallBackWithVelocityExtractionCompressedNonSkinned(AnimBlendFrameData *pFrameData, void *pData)
{
    RwFrame *pFrame = pFrameData->pFrame;
    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
    CAnimBlendNode **ppAnimBlendNode;
    bool partial = false;
    float partialBlend = 0.0f;
    CVector translationBefore(0.0f, 0.0f, 0.0f);
    CVector translationAfter(0.0f, 0.0f, 0.0f);
    CVector endTrans(0.0f, 0.0f, 0.0f);
    CVector tempTrans(0.0f, 0.0f, 0.0f);
    CQuaternion tempQuat(0.0f, 0.0f, 0.0f, 0.0f);
    CVector vec;
    CQuaternion quat;
    bool hasLooped = false;

    if (((AnimBlendUpdateData *)pData)->includePartial)
    {
        ppAnimBlendNode = ((AnimBlendUpdateData *)pData)->apAnimBlendNodeArrays;
        do
        {
            if ((*ppAnimBlendNode)->GetSequence() &&
                (*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_ISPARTIAL))
                partialBlend += (*ppAnimBlendNode)->GetAssociation()->GetBlendAmount();
        } while (*++ppAnimBlendNode);
    }

    ppAnimBlendNode = ((AnimBlendUpdateData *)pData)->apAnimBlendNodeArrays;
    do
    {
        if ((*ppAnimBlendNode)->GetSequence() &&
            (*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION) &&
            (*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
        {
            (*ppAnimBlendNode)->GetCurrentTranslationCompressed(vec, 1.0f - partialBlend);
            translationBefore += vec;
        }
    } while (*++ppAnimBlendNode);

    ppAnimBlendNode = ((AnimBlendUpdateData *)pData)->apAnimBlendNodeArrays;
    do
    {
        bool animHasLooped = false;
        if ((*ppAnimBlendNode)->GetSequence())
        {
            animHasLooped = (*ppAnimBlendNode)->UpdateCompressed(vec, quat, 1.0f - partialBlend);
            tempQuat += quat;
            if ((*ppAnimBlendNode)->GetSequence()->IsFlagSet(ABS_FLAG_HASTRANSLATION))
            {
                tempTrans += vec;
                if ((*ppAnimBlendNode)->GetAssociation()->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY))
                {
                    translationAfter += vec;
                    hasLooped |= animHasLooped;
                    if (animHasLooped)
                    {
                        (*ppAnimBlendNode)->GetEndTranslationCompressed(vec, 1.0f - partialBlend);
                        endTrans += vec;
                    }
                }
            }
        }
        ++*ppAnimBlendNode;
    } while (*++ppAnimBlendNode);

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_ROTATION))
    {
        RwMatrixSetIdentityMacro(pMatrix);
        tempQuat.Normalise();
        tempQuat.Get(pMatrix);
    }

    if (!(pFrameData->Flags & ANIMFRAME_IGNORE_TRANSLATION))
    {
        *(CVector *)gpAnimBlendClump->GetVelocityPtr() = translationAfter - translationBefore;
        if (hasLooped)
            *(CVector *)gpAnimBlendClump->GetVelocityPtr() += endTrans;

        tempTrans -= translationAfter;
        *RwMatrixGetPos(pMatrix) = tempTrans;
        pMatrix->pos.x += pFrameData->posn.x;
        pMatrix->pos.y += pFrameData->posn.y;
        pMatrix->pos.z += pFrameData->posn.z;
    }
}

CAnimBlendAssociation *RpAnimBlendClumpGetFirstAssociation(RpClump *pClump)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    // no test of the list's head on the PS2 (105b40 returns it as it is)
    if (RpAnimBlendClumpIsInitialized(pClump))
        return ANIMBLENDASSOC_FROM_LINK(pAnimBlendClump->m_list.pNext);
    return NULL;
}
