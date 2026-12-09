#include "ColTriangle.h"
#include "../Maths/Maths.h"

void CColTrianglePlane::Set(const CollisionVector *aVectors, CColTriangle &tri)
{
    CVector normal;
    float normalOffset;

    CVector vec1, vec2, vec3;
    DecompressTranslationVector(vec1, aVectors[tri.m_nIndex1]);
    DecompressTranslationVector(vec2, aVectors[tri.m_nIndex2]);
    DecompressTranslationVector(vec3, aVectors[tri.m_nIndex3]);

    normal = CrossProduct(vec3 - vec1, vec2 - vec1);
    normal.Normalise();

    // compressed, and the plane's offset worked out from the compressed normal, not from normal itself
    m_compressedNormal.x = CompressNormalFloat(normal.x);
    m_compressedNormal.y = CompressNormalFloat(normal.y);
    m_compressedNormal.z = CompressNormalFloat(normal.z);
    GetNormal(normal);
    normalOffset = DotProduct(normal, vec1);  // the normal first on the PS2 (0x12CD7C)
    m_compressedNormalOffset = CompressTranslationFloat(normalOffset);
}
