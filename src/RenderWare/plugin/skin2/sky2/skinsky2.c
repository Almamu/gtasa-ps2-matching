#include <rwcore.h>
#include <rpworld.h>
#include <rpskin.h>

/* The skin plugin's PS2 code between the PDS registry and RpPDS_G3_Skin_PS2AllInstanceCallBack (file name invented);
 * only the weights' instancing so far: _rpSkinPrepareAtomicMatrix (0x003C2228) and the atomic setup callback
 * (0x003C2ED8) are still asm. */

typedef struct SkinBoneData
{
    RwUInt32 numBones;
    RwUInt32 numUsedBones;
    RwUInt8 *usedBoneList;
    RwMatrix *invBoneToSkinMat;
} SkinBoneData;

typedef struct SkinVertexMaps
{
    RwUInt32 maxWeights;
    RwUInt32 *matrixIndices;
    RwMatrixWeights *matrixWeights;
} SkinVertexMaps;

/* (the rest as rpskinapi.c has it) */
struct RpSkin
{
    SkinBoneData boneData;
    SkinVertexMaps vertexMaps;
};

/* A mesh's vertices' weights, in its index order, into the instance's weights cluster (PS2SkinInstancing.cpp's
 * RpPDS_G3_Skin_PS2AllInstanceCallBack and CarFXRenderer.cpp call it) */
void _rpSkinWeightsInstancing(const RpMesh *mesh, const RpSkin *skin, RwMatrixWeights *weightsOut)
{
    const RwMatrixWeights *weights = skin->vertexMaps.matrixWeights;
    const RwImVertexIndex *index = mesh->indices;
    RwInt32 i;

    for (i = 0; i < (RwInt32)mesh->numIndices; i++)
    {
        weightsOut->w0 = weights[*index].w0;
        weightsOut->w1 = weights[*index].w1;
        weightsOut->w2 = weights[*index].w2;
        weightsOut->w3 = weights[*index].w3;
        index++;
        weightsOut++;
    }
}
