/* RenderWare Graphics 3.6 world plugin: our own header for the PS2 (sky2) build, written from the public API.
   Only what the game uses; release-build accessors are macros, as in RenderWare's own headers. */
#ifndef RPWORLD_H
#define RPWORLD_H

#include "rwcore.h"

typedef struct RpWorld RpWorld;
typedef struct RpWorldSector RpWorldSector;
typedef struct RpClump RpClump;
typedef struct RpAtomic RpAtomic;
typedef struct RpGeometry RpGeometry;
typedef struct RpMaterial RpMaterial;
typedef struct RpLight RpLight;
typedef struct RpMeshHeader RpMeshHeader;

/* object types (RwObject.type) */
#define rpATOMIC 1
#define rpCLUMP 2
#define rpLIGHT 3
#define rwCAMERA 4
#define rwTEXDICTIONARY 6
#define rpWORLD 7
#define rpGEOMETRY 8

/* materials */
struct RpMaterial
{
    RwTexture *texture;
    RwRGBA color;
    RxPipeline *pipeline;
    RwSurfaceProperties surfaceProps;
    RwInt16 refCount;
    RwInt16 pad;
};
typedef RpMaterial *(*RpMaterialCallBack)(RpMaterial *material, void *data);
typedef struct RpMaterialList { RpMaterial **materials; RwInt32 numMaterials; RwInt32 space; } RpMaterialList;

#define RpMaterialGetTexture(m) ((m)->texture)
#define RpMaterialGetColor(m) (&((m)->color))
#define RpMaterialSetColor(m, rgba) (RwRGBAAssign(&((m)->color), (rgba)), (m))
#define RpMaterialGetSurfaceProperties(m) (&((m)->surfaceProps))
#define RpMaterialAddRef(m) ((m)->refCount++, (m))

/* geometry */
typedef struct RpTriangle { RwUInt16 vertIndex[3]; RwUInt16 matIndex; } RpTriangle;
typedef struct RpMorphTarget
{
    RpGeometry *parentGeom;
    RwSphere boundingSphere;
    RwV3d *verts;
    RwV3d *normals;
} RpMorphTarget;
enum RpGeometryFlag
{
    rpGEOMETRYTRISTRIP = 0x00000001,
    rpGEOMETRYPOSITIONS = 0x00000002,
    rpGEOMETRYTEXTURED = 0x00000004,
    rpGEOMETRYPRELIT = 0x00000008,
    rpGEOMETRYNORMALS = 0x00000010,
    rpGEOMETRYLIGHT = 0x00000020,
    rpGEOMETRYMODULATEMATERIALCOLOR = 0x00000040,
    rpGEOMETRYTEXTURED2 = 0x00000080,
    rpGEOMETRYNATIVE = 0x01000000,
    rpGEOMETRYNATIVEINSTANCE = 0x02000000,
    rpGEOMETRYFLAGSMASK = 0x000000FF,
    rpGEOMETRYNATIVEFLAGSMASK = 0x0F000000,
    rpGEOMETRYFLAGFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RpGeometryFlag RpGeometryFlag;
#define rwMAXTEXTURECOORDS 8
enum RpGeometryLockMode
{
    rpGEOMETRYLOCKPOLYGONS = 0x01,
    rpGEOMETRYLOCKVERTICES = 0x02,
    rpGEOMETRYLOCKNORMALS = 0x04,
    rpGEOMETRYLOCKPRELIGHT = 0x08,
    rpGEOMETRYLOCKTEXCOORDS = 0x10,
    rpGEOMETRYLOCKTEXCOORDS1 = 0x10,
    rpGEOMETRYLOCKTEXCOORDS2 = 0x20,
    rpGEOMETRYLOCKTEXCOORDSALL = 0xFF0,
    rpGEOMETRYLOCKALL = 0xFFF,  /* CLOTHES.PM: BlendGeometry passes this mask at 0x891244. */
    rpGEOMETRYLOCKMODEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RpGeometryLockMode RpGeometryLockMode;
enum RwTextureCoordinateIndex
{
    rwNARWTEXTURECOORDINATEINDEX = 0,
    rwTEXTURECOORDINATEINDEX0,
    rwTEXTURECOORDINATEINDEX1,
    rwTEXTURECOORDINATEINDEX2,
    rwTEXTURECOORDINATEINDEX3,
    rwTEXTURECOORDINATEINDEX4,
    rwTEXTURECOORDINATEINDEX5,
    rwTEXTURECOORDINATEINDEX6,
    rwTEXTURECOORDINATEINDEX7,
    rwTEXTURECOORDINATEINDEXFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RwTextureCoordinateIndex RwTextureCoordinateIndex;
/* meshes */
typedef struct RpMesh
{
    RwImVertexIndex *indices;
    RwUInt32 numIndices;
    RpMaterial *material;
} RpMesh;
struct RpMeshHeader
{
    RwUInt32 flags;
    RwUInt16 numMeshes;
    RwUInt16 serialNum;
    RwUInt32 totalIndicesInMesh;
    RwUInt32 firstMeshOffset;
};
typedef RpMesh *(*RpMeshCallBack)(RpMesh *mesh, RpMeshHeader *meshHeader, void *pData);
struct RpGeometry
{
    RwObject object;
    RwUInt32 flags;
    RwUInt16 lockedSinceLastInst;
    RwInt16 refCount;
    RwInt32 numTriangles;
    RwInt32 numVertices;
    RwInt32 numMorphTargets;
    RwInt32 numTexCoordSets;
    RpMaterialList matList;
    RpTriangle *triangles;
    RwRGBA *preLitLum;
    RwTexCoords *texCoords[rwMAXTEXTURECOORDS];
    RpMeshHeader *mesh;
    RwResEntry *repEntry;
    RpMorphTarget *morphTarget;
};
typedef RpGeometry *(*RpGeometryCallBack)(RpGeometry *geometry, void *data);

#define RpGeometryGetFlags(g) ((g)->flags)
#define RpGeometrySetFlags(g, f) ((g)->flags = (f), (g))
#define RpGeometryGetNumTriangles(g) ((g)->numTriangles)
#define RpGeometryGetNumVertices(g) ((g)->numVertices)
#define RpGeometryGetNumMorphTargets(g) ((g)->numMorphTargets)
#define RpGeometryGetNumMaterials(g) ((g)->matList.numMaterials)
#define RpGeometryGetMaterial(g, idx) (((g)->matList.materials)[(idx)])
#define RpGeometryGetMorphTarget(g, idx) (&((g)->morphTarget[(idx)]))
#define RpGeometryGetPreLightColors(g) ((g)->preLitLum)
#define RpGeometryGetVertexTexCoords(g, idx) ((g)->texCoords[(idx) - 1])
#define RpGeometryGetTriangles(g) ((g)->triangles)
#define _rpGeometryAddRef(g) ((g)->refCount++)
#define RpMorphTargetSetBoundingSphere(m, s) ((m)->boundingSphere = *(s), (m))
#define RpMorphTargetGetVertices(m) ((m)->verts)
#define RpMorphTargetGetVertexNormals(m) ((m)->normals)
#define RpMorphTargetGetBoundingSphere(m) (&((m)->boundingSphere))

/* World sector layout used by the PS2 sector plugin (0x00601290). */
typedef struct RpVertexNormal
{
    RwInt8 x;
    RwInt8 y;
    RwInt8 z;
    RwUInt8 pad;
} RpVertexNormal;

struct RpWorldSector
{
    RwInt32 type;
    RpTriangle *triangles;
    RwV3d *vertices;
    RpVertexNormal *normals;
    RwTexCoords *texCoords[rwMAXTEXTURECOORDS];
    RwRGBA *preLitLum;
    RwResEntry *repEntry;
    RwLinkList collAtomicsInWorldSector;
    RwLinkList lightsInWorldSector;
    RwBBox boundingBox;
    RwBBox tightBoundingBox;
    RpMeshHeader *mesh;
    RxPipeline *pipeline;
    RwUInt16 matListWindowBase;
    RwUInt16 numVertices;
    RwUInt16 numTriangles;
    RwUInt16 pad;
};

typedef struct RpSector RpSector;
typedef RpWorldSector *(*RpWorldSectorCallBackRender)(RpWorldSector *sector);
typedef RpWorldSector *(*RpWorldSectorCallBack)(RpWorldSector *sector, void *data);

typedef enum RpWorldRenderOrder
{
    rpWORLDRENDERNARENDERORDER = 0,
    rpWORLDRENDERFRONT2BACK = 1,
    rpWORLDRENDERBACK2FRONT = 2,
    rpWORLDRENDERORDERFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RpWorldRenderOrder;

struct RpWorld
{
    RwObject object;
    RwUInt32 flags;
    RpWorldRenderOrder renderOrder;
    RpMaterialList matList;
    RpSector *rootSector;
    RwInt32 numTexCoordSets;
    RwInt32 numClumpsInWorld;
    RwLLLink *currentClumpLink;
    RwLinkList clumpList;
    RwLinkList lightList;
    RwLinkList directionalLightList;
    RwV3d worldOrigin;
    RwBBox boundingBox;
    RpWorldSectorCallBackRender renderCallBack;
    RxPipeline *pipeline;
};

/* atomics */
typedef struct RpInterpolator
{
    RwInt32 flags;
    RwInt16 startMorphTarget;
    RwInt16 endMorphTarget;
    RwReal time;
    RwReal recipTime;
    RwReal position;
} RpInterpolator;
enum RpAtomicSetGeomFlag
{
    rpATOMICSAMEBOUNDINGSPHERE = 0x01,
    rpATOMICSETGEOMFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
enum RpAtomicFlag
{
    rpATOMICCOLLISIONTEST = 0x01,
    rpATOMICRENDER = 0x04,
    rpATOMICFLAGFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef RpAtomic *(*RpAtomicCallBack)(RpAtomic *atomic, void *data);
typedef RpAtomic *(*RpAtomicCallBackRender)(RpAtomic *atomic);
struct RpAtomic
{
    RwObjectHasFrame object;
    RwResEntry *repEntry;
    RpGeometry *geometry;
    RwSphere boundingSphere;
    RwSphere worldBoundingSphere;
    RpClump *clump;
    RwLLLink inClumpLink;
    RpAtomicCallBackRender renderCallBack;
    RpInterpolator interpolator;
    RwUInt16 renderFrame;
    RwUInt16 pad;
    RwLinkList llWorldSectorsInAtomic;
    RxPipeline *pipeline;
};

#define RpAtomicGetFrame(a) ((RwFrame *)rwObjectGetParent(a))
#define RpAtomicGetGeometry(a) ((a)->geometry)
#define RpAtomicGetFlags(a) (rwObjectGetFlags(a))
#define RpAtomicSetFlags(a, f) (rwObjectSetFlags((a), (f)), (a))
#define RpAtomicGetClump(a) ((a)->clump)
#define RpAtomicGetRenderCallBack(a) ((a)->renderCallBack)
#define RpAtomicRender(a) ((a)->renderCallBack(a))
#define RpAtomicGetInterpolator(a) (&((a)->interpolator))

/* clumps */
typedef RpClump *(*RpClumpCallBack)(RpClump *clump, void *data);
struct RpClump
{
    RwObject object;
    RwLinkList atomicList;
    RwLinkList lightList;
    RwLinkList cameraList;
    RwLLLink inWorldLink;
    RpClumpCallBack callback;
};
#define RpClumpGetFrame(c) ((RwFrame *)rwObjectGetParent(c))
#define RpClumpSetFrame(c, f) (rwObjectSetParent((c), (f)), (c))

/* a clump's stream header (rwID_STRUCT) */
typedef struct RpClumpChunkInfo
{
    RwInt32 numAtomics;
    RwInt32 numLights;
    RwInt32 numCameras;
} RpClumpChunkInfo;

/* lights */
enum RpLightType
{
    rpNALIGHTTYPE = 0,
    rpLIGHTDIRECTIONAL,
    rpLIGHTAMBIENT,
    rpLIGHTPOINT = 0x80,
    rpLIGHTSPOT,
    rpLIGHTSPOTSOFT,
    rpLIGHTTYPEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RpLightType RpLightType;
enum RpLightFlag
{
    rpLIGHTLIGHTATOMICS = 0x01,
    rpLIGHTLIGHTWORLD = 0x02,
    rpLIGHTFLAGFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
struct RpLight
{
    RwObjectHasFrame object;
    RwReal radius;
    RwRGBAReal color;
    RwReal minusCosAngle;
    RwLinkList WorldSectorsInLight;
    RwLLLink inWorld;
    RwUInt16 lightFrame;
    RwUInt16 pad;
};
typedef RpLight *(*RpLightCallBack)(RpLight *light, void *data);
#define RpLightGetFrame(l) ((RwFrame *)rwObjectGetParent(l))
#define RpLightGetRadius(l) ((l)->radius)
#define RpLightGetColor(l) (&((l)->color))
#define RpLightGetType(l) ((RpLightType)rwObjectGetSubType(l))
#define RpLightGetFlags(l) (rwObjectGetFlags(l))
#define RpLightSetFlags(l, f) (rwObjectSetFlags((l), (f)), (l))

#ifdef __cplusplus
extern "C" {
#endif
extern void RpMaterialSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RpMaterial *RpMaterialCreate(void);
extern RwBool RpMaterialDestroy(RpMaterial *material);
extern RpMaterial *RpMaterialSetTexture(RpMaterial *material, RwTexture *texture);
extern RwInt32 RpMaterialRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                        RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
extern RwInt32 RpMaterialRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                              RwPluginDataChunkWriteCallBack writeCB,
                                              RwPluginDataChunkGetSizeCallBack getSizeCB);
extern RwInt32 RpMaterialSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
extern RwInt32 RpMaterialSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);
extern RwInt32 RpMaterialGetPluginOffset(RwUInt32 pluginID);
extern RwBool RpMaterialValidatePlugins(const RpMaterial *material);
extern RwUInt32 RpMaterialStreamGetSize(const RpMaterial *material);
extern RwBool RpWorldDestroy(RpWorld *world);
extern RpWorld *RpWorldCreate(RwBBox *boundingBox);
extern RwBool RpWorldPluginAttach(void);
extern RwBool _rpWorldFindBBox(RpWorld *world, RwBBox *boundingBox);
extern RpWorld *_rpWorldSetupSectorBoundingBoxes(RpWorld *world);
extern void _rpWorldSectorDeinstanceAll(RpSector *sector);
extern RwBool _rpWorldForAllGlobalLights(RpLightCallBack callBack, void *pData);
extern RpWorldSector *_rpWorldSectorForAllLocalLights(RpWorldSector *sector, RpLightCallBack callBack, void *pData);
extern RpWorldSector *_rpSectorDefaultRenderCallBack(RpWorldSector *sector);
extern RpWorld *RpWorldLock(RpWorld *world);
extern RpWorld *RpWorldUnlock(RpWorld *world);
extern void _rpWorldRegisterWorld(RpWorld *world, RwUInt32 memorySize);
extern void _rpWorldUnregisterWorld(RpWorld *world);
extern RpWorld *RpWorldForAllClumps(RpWorld *world, RpClumpCallBack fpCallBack, void *pData);
extern RpWorld *RpWorldForAllMaterials(RpWorld *world, RpMaterialCallBack fpCallBack, void *pData);
extern RpWorld *RpWorldForAllLights(RpWorld *world, RpLightCallBack fpCallBack, void *pData);
extern RpWorld *RpWorldForAllWorldSectors(RpWorld *world, RpWorldSectorCallBack fpCallBack, void *pData);
extern RpWorld *RpWorldRender(RpWorld *world);
extern RwBool RpWorldInstance(RpWorld *world);
extern RpWorld *RpWorldSetSectorRenderCallBack(RpWorld *world, RpWorldSectorCallBackRender fpCallBack);
extern RpWorldSectorCallBackRender RpWorldGetSectorRenderCallBack(const RpWorld *world);
extern RpWorld *RpWorldSectorGetWorld(const RpWorldSector *sector);
extern RwInt32 RpWorldRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                     RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
extern RwInt32 RpWorldRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                           RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
extern RwInt32 RpWorldSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
extern RwInt32 RpWorldSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);
extern RwInt32 RpWorldGetPluginOffset(RwUInt32 pluginID);
extern RwBool RpWorldValidatePlugins(RpWorld *world);
extern RpMaterial *RpMaterialSetSurfaceProperties(RpMaterial *material, const RwSurfaceProperties *surfaceProperties);
extern const RpMorphTarget *RpMorphTargetCalcBoundingSphere(const RpMorphTarget *morphTarget, RwSphere *boundingSphere);
extern RwInt32 RpGeometryAddMorphTargets(RpGeometry *geometry, RwInt32 mtcount);
extern RpGeometry *RpGeometryRemoveMorphTarget(RpGeometry *geometry, RwInt32 morphTargetIndex);
extern RpGeometry *RpGeometryUnlock(RpGeometry *geometry);
extern RpGeometry *RpGeometryCreate(RwInt32 numVert, RwInt32 numTriangles, RwUInt32 format);
extern const RpGeometry *RpGeometryStreamWrite(const RpGeometry *geometry, RwStream *stream);
extern RpGeometry *RpGeometryStreamRead(RwStream *stream);
extern RwUInt32 RpGeometryStreamGetSize(const RpGeometry *geometry);
extern void *_rpGeometryClose(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rpGeometryOpen(void *instance, RwInt32 offset, RwInt32 size);
extern RwPluginRegEntry *_rpGeometryGetTKListFirstRegEntry(void);
extern RpGeometry *RpGeometryTransform(RpGeometry *geometry, const RwMatrix *matrix);
extern RpGeometry *RpGeometryCreateSpace(RwReal radius);
extern RwInt32 RpGeometryAddMorphTarget(RpGeometry *geometry);
extern const RpGeometry *RpGeometryTriangleSetVertexIndices(const RpGeometry *geometry, RpTriangle *triangle,
                                                           RwUInt16 vert1, RwUInt16 vert2, RwUInt16 vert3);
extern RpGeometry *RpGeometryTriangleSetMaterial(RpGeometry *geometry, RpTriangle *triangle, RpMaterial *material);
extern const RpGeometry *RpGeometryTriangleGetVertexIndices(const RpGeometry *geometry, const RpTriangle *triangle, RwUInt16 *vert1,
                                                            RwUInt16 *vert2, RwUInt16 *vert3);
extern RpMaterial *RpGeometryTriangleGetMaterial(const RpGeometry *geometry, const RpTriangle *triangle);
extern RpGeometry *RpGeometryForAllMaterials(RpGeometry *geometry, RpMaterialCallBack fpCallBack, void *pData);
extern RpGeometry *RpGeometryLock(RpGeometry *geometry, RwInt32 lockMode);
extern RpGeometry *RpGeometryForAllMeshes(RpGeometry *geometry, RpMeshCallBack callback, void *data);
extern RwBool RpGeometryDestroy(RpGeometry *geometry);
extern RpGeometry *RpGeometryAddRef(RpGeometry *geometry);
extern RwInt32 RpGeometryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                        RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
extern RwInt32 RpGeometryRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                              RwPluginDataChunkWriteCallBack writeCB,
                                              RwPluginDataChunkGetSizeCallBack getSizeCB);
extern RwInt32 RpGeometrySetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
extern RwInt32 RpGeometryGetPluginOffset(RwUInt32 pluginID);
extern RwBool RpGeometryValidatePlugins(const RpGeometry *geometry);
extern RwInt32 _rpMaterialListAppendMaterial(RpMaterialList *matList, RpMaterial *material);
extern RpMaterialList *_rpMaterialListInitialize(RpMaterialList *matList);
extern RpMaterialList *_rpMaterialListDeinitialize(RpMaterialList *matList);
extern RpMaterial **_rpMaterialListAlloc(RwUInt32 count);
extern RpMaterial *_rpMaterialListGetMaterial(const RpMaterialList *matList, RwInt32 matIndex);
extern RpMaterialList *_rpMaterialListSetSize(RpMaterialList *matList, RwInt32 size);
extern RwInt32 _rpMaterialListFindMaterialIndex(const RpMaterialList *matList, const RpMaterial *material);
extern RwUInt32 _rpMaterialListStreamGetSize(const RpMaterialList *matList);
extern const RwSphere *RpAtomicGetWorldBoundingSphere(RpAtomic *atomic);
extern RpAtomic *RpAtomicCreate(void);
extern RwBool RpClumpDestroy(RpClump *clump);
extern RwUInt32 RpClumpStreamGetSize(RpClump *clump);
extern RpClump *RpClumpStreamWrite(RpClump *clump, RwStream *stream);
extern RpClump *RpClumpStreamRead(RwStream *stream);
extern void RpAtomicSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern void RpClumpSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RpAtomic *AtomicDefaultRenderCallBack(RpAtomic *atomic);
extern RpClump *RpClumpForAllAtomics(RpClump *clump, RpAtomicCallBack callback, void *pData);
extern RpClump *RpClumpForAllLights(RpClump *clump, RpLightCallBack callback, void *pData);
extern RpClump *RpClumpForAllCameras(RpClump *clump, RwCameraCallBack callback, void *pData);
extern RpAtomic *RpAtomicSetFrame(RpAtomic *atomic, RwFrame *frame);
extern RpClump *RpClumpCreateSpace(const RwV3d *position, RwReal radius);
extern RpClump *RpClumpRender(RpClump *clump);
extern RpClump *RpClumpRemoveAtomic(RpClump *clump, RpAtomic *atomic);
extern RpClump *RpClumpAddAtomic(RpClump *clump, RpAtomic *atomic);
extern RpClump *RpClumpRemoveLight(RpClump *clump, RpLight *light);
extern RpClump *RpClumpAddLight(RpClump *clump, RpLight *light);
extern RpClump *RpClumpRemoveCamera(RpClump *clump, RwCamera *camera);
extern RpClump *RpClumpAddCamera(RpClump *clump, RwCamera *camera);
extern RpClump *RpClumpCreate(void);
extern RpClump *RpClumpClone(RpClump *clump);
extern RwBool RpAtomicDestroy(RpAtomic *atomic);
extern RpAtomic *RpAtomicClone(RpAtomic *atomic);
extern RpAtomic *RpAtomicSetGeometry(RpAtomic *atomic, RpGeometry *geometry, RwUInt32 flags);
extern RpClump *RpClumpSetCallBack(RpClump *clump, RpClumpCallBack callback);
extern RpClumpCallBack RpClumpGetCallBack(const RpClump *clump);
extern RwInt32 RpClumpGetNumAtomics(RpClump *clump);
extern RwInt32 RpClumpGetNumLights(RpClump *clump);
extern RwInt32 RpClumpGetNumCameras(RpClump *clump);
extern RpClump *RpLightGetClump(const RpLight *light);
extern RpClump *RwCameraGetClump(const RwCamera *camera);
extern RwUInt32 RpAtomicStreamGetSize(RpAtomic *atomic);
extern RpAtomic *RpAtomicStreamRead(RwStream *stream);
extern RpAtomic *RpAtomicStreamWrite(RpAtomic *atomic, RwStream *stream);
extern RpClumpChunkInfo *_rpClumpChunkInfoRead(RwStream *stream, RpClumpChunkInfo *clumpChunkInfo, RwInt32 *bytesRead);
extern RwInt32 RpAtomicRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                      RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
extern RwInt32 RpClumpRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                     RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
extern RwInt32 RpAtomicRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                            RwPluginDataChunkWriteCallBack writeCB,
                                            RwPluginDataChunkGetSizeCallBack getSizeCB);
extern RwInt32 RpAtomicSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
extern RwInt32 RpAtomicSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);
extern RwInt32 RpClumpRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                           RwPluginDataChunkWriteCallBack writeCB,
                                           RwPluginDataChunkGetSizeCallBack getSizeCB);
extern RwInt32 RpClumpSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
extern RwInt32 RpAtomicGetPluginOffset(RwUInt32 pluginID);
extern RwInt32 RpClumpGetPluginOffset(RwUInt32 pluginID);
extern RwBool RpAtomicValidatePlugins(const RpAtomic *atomic);
extern RwBool RpClumpValidatePlugins(const RpClump *clump);
extern RwBool RpAtomicInstance(RpAtomic *atomic);
#define RpClumpGetCallBack(c) ((c)->callback)
#define RpClumpSetCallBack(c, cb) ((c)->callback = (cb), (c))
extern RpAtomic *RpAtomicSetRenderCallBack(RpAtomic *atomic, RpAtomicCallBackRender callback);
/* RW 3.6's macro form: a NULL callback restores the default (RpAtomicCreate, 0x377c1c) */
#define RpAtomicSetRenderCallBackMacro(_atomic, _callback) \
    MACRO_START \
    { \
        (_atomic)->renderCallBack = (_callback); \
        if (!(_atomic)->renderCallBack) \
        { \
            (_atomic)->renderCallBack = AtomicDefaultRenderCallBack; \
        } \
    } \
    MACRO_STOP
extern RwSphere *RpAtomicGetBoundingSphere(RpAtomic *atomic);
/* RW 3.6's non-debug macro form: the game tests interpolator.flags & 2 and calls the resync (0x3778d8) inline
   (cbsCalcMeanBSphereCenterCB 0x110830) */
#define rpINTERPOLATORDIRTYINSTANCE 0x01
#define rpINTERPOLATORDIRTYSPHERE 0x02
extern void _rpAtomicResyncInterpolatedSphere(RpAtomic *atomic);
#define RpAtomicGetBoundingSphereMacro(_atomic)                                                                     \
    ((((_atomic)->interpolator.flags & rpINTERPOLATORDIRTYSPHERE) ? _rpAtomicResyncInterpolatedSphere(_atomic), 0  \
                                                                   : 0),                                           \
     &((_atomic)->boundingSphere))
#define RpAtomicGetBoundingSphere(_atomic) RpAtomicGetBoundingSphereMacro(_atomic)
extern void RpLightSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RpLight *RpLightCreate(RwInt32 type);
extern RwBool RpLightDestroy(RpLight *light);
extern RpLight *RpLightSetRadius(RpLight *light, RwReal radius);
extern RpLight *RpLightSetColor(RpLight *light, const RwRGBAReal *color);
extern RpLight *RpLightSetConeAngle(RpLight *light, RwReal angle);
extern RwUInt32 RpLightStreamGetSize(const RpLight *light);
extern const RpLight *RpLightStreamWrite(const RpLight *light, RwStream *stream);
/* (the chunk's type is balight.c's) */
struct RpLightChunkInfo;
extern struct RpLightChunkInfo *_rpLightChunkInfoRead(RwStream *stream, struct RpLightChunkInfo *lightChunkInfo,
                                                     RwInt32 *bytesRead);
extern RwInt32 RpLightRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                     RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
extern RwInt32 RpLightRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                           RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
extern RwInt32 RpLightSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
extern RwInt32 RpLightGetPluginOffset(RwUInt32 pluginID);
extern RwBool RpLightValidatePlugins(const RpLight *light);
/* a macro, as RwCameraSetFrame: the game calls _rwObjectHasFrameSetFrame (0x346B88; INIT.PM's LightsCreate) */
#define RpLightSetFrame(l, f) (_rwObjectHasFrameSetFrame((l), (f)), (l))
extern void RpTieSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern void RpLightTieSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RpWorld *RpWorldRemoveCamera(RpWorld *world, RwCamera *camera);
extern RpWorld *RpWorldAddCamera(RpWorld *world, RwCamera *camera);
extern RpWorld *RwCameraGetWorld(const RwCamera *camera);
extern RpWorld *RpWorldRemoveAtomic(RpWorld *world, RpAtomic *atomic);
extern RpWorld *RpWorldAddAtomic(RpWorld *world, RpAtomic *atomic);
extern RpWorld *RpAtomicGetWorld(const RpAtomic *atomic);
extern RpWorld *RpWorldAddClump(RpWorld *world, RpClump *clump);
extern RpWorld *RpWorldRemoveClump(RpWorld *world, RpClump *clump);
extern RpWorld *RpClumpGetWorld(const RpClump *clump);
extern RpWorld *RpWorldAddLight(RpWorld *world, RpLight *light);
extern RpWorld *RpWorldRemoveLight(RpWorld *world, RpLight *light);
extern RpWorld *RpLightGetWorld(const RpLight *light);
extern RwCamera *RwCameraForAllAtomicsInFrustum(RwCamera *camera, RpAtomicCallBack callback, void *data);
extern RwCamera *RwCameraForAllSectorsInFrustum(RwCamera *camera, RpWorldSectorCallBack callback, void *data);
extern RpLight *RpLightForAllWorldSectors(RpLight *light, RpWorldSectorCallBack callback, void *data);
extern RpAtomic *RpAtomicForAllWorldSectors(RpAtomic *atomic, RpWorldSectorCallBack callback, void *data);
extern RpWorldSector *RpWorldSectorForAllAtomics(RpWorldSector *sector, RpAtomicCallBack callback, void *data);
extern RpWorldSector *RpWorldSectorForAllCollisionAtomics(RpWorldSector *sector, RpAtomicCallBack callback, void *data);
extern RpWorldSector *RpWorldSectorForAllLights(RpWorldSector *sector, RpLightCallBack callback, void *data);
/* (the ties' types are the world files' own) */
struct RpTie;
struct RpLightTie;
extern RwBool _rpTieDestroy(struct RpTie *tie);
extern RwBool _rpLightTieDestroy(struct RpLightTie *tie);
#ifdef __cplusplus
}
#endif

#endif
