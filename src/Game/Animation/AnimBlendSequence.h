// Partial: declarations are added as decompiled units need them.
#pragma once

#include "AnimBlendKeyFrame.h"
#include "../Core/dma.h"

// windows.h defines this as a macro, and a file can include it before this header
#ifdef MoveMemory
#undef MoveMemory
#endif

// m_bitsFlag bits: the DWARF's names, from an anonymous enum of AnimBlendSequence.h; defines here, as an enum constant
// costs each including unit a symbol
#define ABS_FLAG_HASROTATION 1
#define ABS_FLAG_HASTRANSLATION 2
#define ABS_FLAG_ISCOMPRESSED 4
#define ABS_FLAG_DOESNT_OWN_KEYMEM 8  // the keyframes are in the animation block's memory
#define ABS_FLAG_USE_BONE_TAG 0x10

// a compressed keyframe's fixed-point scales. Real names unknown: Android has the literals
#define COMPRESSED_KEYFRAME_TIME_SCALE 60.0f  // real name unknown: a keyframe's time, in 60ths of a second
#define COMPRESSED_ANIM_TRANSLATION_SCALE 1024.0f  // real name unknown: a keyframe's translation, in 1024ths

class CAnimBlendSequence
{
    friend class CAnimBlendHierarchy;
    friend class CAnimBlendNode;
    friend class CAnimManager;

protected:
    union
    {
        uint32 m_nameHashKey;
        int16 m_boneTag;
    };
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH PC #3258).
    // libGTASA's DWARF and Android have a plain `uint16 m_bitsFlag`, tested with IsFlagSet. The
    // destructor (4d0c30), the bitfield's one user, shifts a byte as a bitfield's read does (`mov al, [ecx + 4]; shr al,
    // 3; test al, 1`), where IsFlagSet, with our body or Android's `!= 0`, gives `test byte ptr [ecx + 4], 8` (19 bytes)
    union
    {
        uint16 m_bitsFlag;
        struct
        {
            uint16 m_bKeyFramesHaveRotation : 1;
            uint16 m_bKeyFramesHaveTranslation : 1;
            uint16 m_bKeyFramesCompressed : 1;
            uint16 m_bKeyFramesInBlock : 1;
            uint16 m_bHasBoneTag : 1;
        };
    };
    int16 m_iNumKeyFrames;
    uint8 *m_pKeyFrames;

public:
    CAnimBlendSequence();
    ~CAnimBlendSequence();
    uint32 GetDataSize(bool bAsCompressed);
    void SetFlag(uint32 flag) { m_bitsFlag |= flag; }
    void ClearFlag(uint32 flag) { m_bitsFlag &= ~flag; }
    bool IsFlagSet(uint32 flag) { return m_bitsFlag & flag; }
    void SetName(const char *pName);
    void SetNumFrames(int32 iNumKeyFrames, bool bHasTranslation, bool bCompressed, uint8 *pKeyMem);
    uint32 GetNameHashKey() { return m_nameHashKey; }
    bool HasBoneTag() { return IsFlagSet(ABS_FLAG_USE_BONE_TAG); }
    int32 GetBoneTag() { return m_boneTag; }
    void SetBoneTag(int32 tag);
    int32 GetNumKeyFrames() const { return m_iNumKeyFrames; }
    CAnimBlendKeyFrame &GetKeyFrame(int32 i);
    CCompressedAnimBlendKeyFrame &GetCompressedKeyFrame(int32 i);
    void RemoveQuaternionFlips();
    void Uncompress(uint8 *pDataBlock);
    void RemoveUncompressedData(uint8 *pDataBlock);
    void CompressKeyframes(uint8 *pDataBlock);
    void Print();
    bool MoveMemory();
};

inline CAnimBlendKeyFrame &CAnimBlendSequence::GetKeyFrame(int32 i)
{
    if (IsFlagSet(ABS_FLAG_HASTRANSLATION))
        return *(CAnimBlendKeyFrame *)(m_pKeyFrames + i * sizeof(CAnimBlendKeyFrame));
    else
        return *(CAnimBlendKeyFrame *)(m_pKeyFrames + i * sizeof(CAnimBlendKeyFrameNoTrans));
}

inline CCompressedAnimBlendKeyFrame &CAnimBlendSequence::GetCompressedKeyFrame(int32 i)
{
    if (IsFlagSet(ABS_FLAG_HASTRANSLATION))
        return *(CCompressedAnimBlendKeyFrame *)(m_pKeyFrames + i * sizeof(CCompressedAnimBlendKeyFrame));
    else
        return *(CCompressedAnimBlendKeyFrame *)(m_pKeyFrames + i * sizeof(CCompressedAnimBlendKeyFrameNoTrans));
}

// The time in a local of its own: declared in the inline, it's numbered at the call, ahead of the scale, as
// CAnimManager::LoadAnimFile's conversions have it (109768: key.time in $f2, 60.0f in $f1); with the parameter used
// directly the key's load is generated after the constant, and assigning the parameter (`f = f * ...`) reorders the
// two constants instead. CAnimBlendSequence::CompressKeyframes is the same either way.
// TODO(#1522): a copy only the register numbering needs; the original's form is unknown
inline CompressedFloat CompressKeyframeTimeFloat(const float f)
{
    float time = f;
    return time * COMPRESSED_KEYFRAME_TIME_SCALE + 0.5f;
}

inline float DecompressKeyframeTimeFloat(const CompressedFloat i)
{
    return i * (1.0f / COMPRESSED_KEYFRAME_TIME_SCALE);
}

inline CompressedFloat CompressAnimTranslationFloat(const float f)
{
    return f * COMPRESSED_ANIM_TRANSLATION_SCALE;
}

inline float DecompressAnimTranslationFloat(const CompressedFloat i)
{
    return i * (1.0f / COMPRESSED_ANIM_TRANSLATION_SCALE);  // the reciprocal's product on the PS2 (10bcf0: 1/1024)
}

inline void CompressAnimTranslationVector(CompressedVector &cv, const CVector &v)
{
    cv.x = CompressAnimTranslationFloat(v.x);
    cv.y = CompressAnimTranslationFloat(v.y);
    cv.z = CompressAnimTranslationFloat(v.z);
}

inline void DecompressAnimTranslationVector(CVector &v, const CompressedVector &cv)
{
    v.x = DecompressAnimTranslationFloat(cv.x);
    v.y = DecompressAnimTranslationFloat(cv.y);
    v.z = DecompressAnimTranslationFloat(cv.z);
}
