#include <rpworld.h>

typedef struct RpBuildMesh RpBuildMesh;
typedef RpMeshHeader *(*RpTriStripMeshCallBack)(RpBuildMesh *buildMesh, void *data);

typedef struct RpMeshopStatic
{
    RpMeshHeader nullMeshHeader;
    RpTriStripMeshCallBack meshTristripMethod;
    void *data;
} RpMeshopStatic;

extern RpMeshopStatic D_00601278;
extern RpMeshHeader *func_00382A30(RpBuildMesh *buildMesh, RwBool preprocess, RwBool maintainWinding);
extern RpMeshHeader *func_00385348(RpBuildMesh *buildMesh, void *data, RwBool maintainWinding);

RpMeshHeader *RpBuildMeshGenerateDefaultTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return func_00382A30(buildMesh, FALSE, TRUE);
}

RpMeshHeader *RpBuildMeshGenerateDefaultIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return func_00382A30(buildMesh, FALSE, FALSE);
}

RpMeshHeader *RpBuildMeshGeneratePreprocessTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return func_00382A30(buildMesh, TRUE, TRUE);
}

RpMeshHeader *RpBuildMeshGeneratePreprocessIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return func_00382A30(buildMesh, TRUE, FALSE);
}

RpMeshHeader *RpBuildMeshGenerateExhaustiveTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return func_00385348(buildMesh, data, TRUE);
}

RpMeshHeader *RpBuildMeshGenerateExhaustiveIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return func_00385348(buildMesh, data, FALSE);
}

RwBool RpMeshSetTriStripMethod(RpTriStripMeshCallBack callback, void *data)
{
    if (callback)
    {
        D_00601278.meshTristripMethod = callback;
        D_00601278.data = data;
    }
    else
    {
        D_00601278.meshTristripMethod = RpBuildMeshGenerateDefaultTriStrip;
        D_00601278.data = NULL;
    }

    return TRUE;
}

RwBool RpMeshGetTriStripMethod(RpTriStripMeshCallBack *callback, void **data)
{
    if (callback)
    {
        *callback = D_00601278.meshTristripMethod;
    }
    if (data)
    {
        *data = D_00601278.data;
    }

    return TRUE;
}
