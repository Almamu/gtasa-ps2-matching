/* RenderWare Graphics 3.6 core: our own header for the PS2 (sky2) build, written from the public API.
   Only what the game uses. Release-build accessors are macros, as in RenderWare's own headers: whether something
   is a macro or a call changes the code, so it matters for matching. Marked UNVERIFIED: guesses about the sky2
   driver's layouts, to check against the game's code. */
#ifndef RWCORE_H
#define RWCORE_H

#include "rwplcore.h"

/* surface properties (a material's: rwcore.h's in RenderWare) */
typedef struct RwSurfaceProperties { RwReal ambient; RwReal specular; RwReal diffuse; } RwSurfaceProperties;

/* rasters */
enum RwRasterType
{
    rwRASTERTYPENORMAL = 0x00,
    rwRASTERTYPEZBUFFER = 0x01,
    rwRASTERTYPECAMERA = 0x02,
    rwRASTERTYPETEXTURE = 0x04,
    rwRASTERTYPECAMERATEXTURE = 0x05,
    rwRASTERTYPEMASK = 0x07,
    rwRASTERDONTALLOCATE = 0x80,
    rwRASTERTYPEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RwRasterType RwRasterType;
enum RwRasterFormat
{
    rwRASTERFORMATDEFAULT = 0x0000,
    rwRASTERFORMAT1555 = 0x0100,
    rwRASTERFORMAT565 = 0x0200,
    rwRASTERFORMAT4444 = 0x0300,
    rwRASTERFORMATLUM8 = 0x0400,
    rwRASTERFORMAT8888 = 0x0500,
    rwRASTERFORMAT888 = 0x0600,
    rwRASTERFORMAT16 = 0x0700,
    rwRASTERFORMAT24 = 0x0800,
    rwRASTERFORMAT32 = 0x0900,
    rwRASTERFORMAT555 = 0x0a00,
    rwRASTERFORMATAUTOMIPMAP = 0x1000,
    rwRASTERFORMATPAL8 = 0x2000,
    rwRASTERFORMATPAL4 = 0x4000,
    rwRASTERFORMATMIPMAP = 0x8000,
    rwRASTERFORMATPIXELFORMATMASK = 0x0f00,
    rwRASTERFORMATMASK = 0xff00,
    rwRASTERFORMATFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RwRasterFormat RwRasterFormat;
enum RwRasterLockMode
{
    rwRASTERLOCKWRITE = 0x01,
    rwRASTERLOCKREAD = 0x02,
    rwRASTERLOCKNOFETCH = 0x04,
    rwRASTERLOCKRAW = 0x08,
    rwRASTERLOCKREADWRITE = 0x03,
    rwRASTERLOCKMODEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};

typedef struct RwRaster RwRaster;
struct RwRaster
{
    RwRaster *parent;
    RwUInt8 *cpPixels;
    RwUInt8 *palette;
    RwInt32 width, height, depth;
    RwInt32 stride;
    RwInt16 nOffsetX, nOffsetY;
    RwUInt8 cType;
    RwUInt8 cFlags;
    RwUInt8 privateFlags;
    RwUInt8 cFormat;
    RwUInt8 *originalPixels;
    RwInt32 originalWidth;
    RwInt32 originalHeight;
    RwInt32 originalStride;
};

#define RwRasterGetWidth(r) ((r)->width)
#define RwRasterGetHeight(r) ((r)->height)
#define RwRasterGetStride(r) ((r)->stride)
#define RwRasterGetDepth(r) ((r)->depth)
#define RwRasterGetFormat(r) ((((r)->cFormat) & (rwRASTERFORMATMASK >> 8)) << 8)
#define RwRasterGetType(r) (((r)->cType) & rwRASTERTYPEMASK)
#define RwRasterGetParent(r) ((r)->parent)

/* images */
typedef struct RwImage
{
    RwInt32 flags;
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwInt32 stride;
    RwUInt8 *cpPixels;
    RwRGBA *palette;
} RwImage;
#define RwImageGetWidth(i) ((i)->width)
#define RwImageSetStride(i, s) ((i)->stride = (s), (i))
#define RwImageGetHeight(i) ((i)->height)
#define RwImageGetDepth(i) ((i)->depth)
#define RwImageGetStride(i) ((i)->stride)
#define RwImageGetPixels(i) ((i)->cpPixels)
#define RwImageGetPalette(i) ((i)->palette)

/* palette quantisation: an octree of colour statistics (driver/common/palquant.c) */
#define RWPALQUANT_MAXDEPTH 8
#define RWPALQUANT_MAXCOLOR (1 << RWPALQUANT_MAXDEPTH)

typedef union _rwPalQuantOctNode _rwPalQuantOctNode;

typedef struct _rwPalQuantLeafNode
{
    /* RepresentativeColor divides by the first word (0x0034A788–0x0034A79C). */
    RwReal weight;
    RwRGBAReal ac;
    RwReal var;
    RwUInt8 palIndex;
} _rwPalQuantLeafNode;

typedef struct _rwPalQuantBranchNode
{
    _rwPalQuantLeafNode statistics;
    _rwPalQuantOctNode *dir[16];
} _rwPalQuantBranchNode;

union _rwPalQuantOctNode
{
    _rwPalQuantLeafNode Leaf;
    _rwPalQuantBranchNode Branch;
};

typedef struct _rwPalQuantRGBABox
{
    RwInt32 col0[4];
    RwInt32 col1[4];
} _rwPalQuantRGBABox;

typedef struct RwPalQuant
{
    _rwPalQuantRGBABox Mcube[RWPALQUANT_MAXCOLOR];
    RwReal Mvv[RWPALQUANT_MAXCOLOR]; /* 0x2000: variance array (0x0034BD78) */
    _rwPalQuantLeafNode Mvol[RWPALQUANT_MAXCOLOR]; /* 0x2400: volumes (0x0034BCFC) */
    _rwPalQuantOctNode *root;
    RwFreeList *cubefreelist;
} RwPalQuant;

extern void RwPalQuantSetMaxDepth(RwUInt32 depth);
extern RwUInt32 RwPalQuantGetMaxDepth(void);
extern RwBool RwPalQuantInit(RwPalQuant *pq);
extern void RwPalQuantTerm(RwPalQuant *pq);
extern void RwPalQuantAddImage(RwPalQuant *pq, RwImage *img, RwReal weight);
extern RwInt32 RwPalQuantResolvePalette(RwRGBA *palette, RwInt32 maxcols, RwPalQuant *pq);
extern void RwPalQuantMatchImage(RwUInt8 *dstpixels, RwInt32 dststride, RwInt32 dstdepth, RwBool dstPacked,
                                 RwPalQuant *pq, RwImage *img);

/* textures */
typedef enum RwTextureFilterMode
{
    rwFILTERNAFILTERMODE = 0,
    rwFILTERNEAREST,
    rwFILTERLINEAR,
    rwFILTERMIPNEAREST,
    rwFILTERMIPLINEAR,
    rwFILTERLINEARMIPNEAREST,
    rwFILTERLINEARMIPLINEAR,
    rwTEXTUREFILTERMODEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwTextureFilterMode;
typedef enum RwTextureAddressMode
{
    rwTEXTUREADDRESSNATEXTUREADDRESS = 0,
    rwTEXTUREADDRESSWRAP,
    rwTEXTUREADDRESSMIRROR,
    rwTEXTUREADDRESSCLAMP,
    rwTEXTUREADDRESSBORDER,
    rwTEXTUREADDRESSMODEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwTextureAddressMode;

#define rwTEXTUREBASENAMELENGTH 32
typedef struct RwTexDictionary RwTexDictionary;
typedef struct RwTexture RwTexture;
struct RwTexDictionary
{
    RwObject object;
    RwLinkList texturesInDict;
    RwLLLink lInInstance;
};
struct RwTexture
{
    RwRaster *raster;
    RwTexDictionary *dict;
    RwLLLink lInDictionary;
    RwChar name[rwTEXTUREBASENAMELENGTH];
    RwChar mask[rwTEXTUREBASENAMELENGTH];
    RwUInt32 filterAddressing;
    RwInt32 refCount;
};
typedef RwTexture *(*RwTextureCallBack)(RwTexture *texture, void *pData);
typedef RwTexDictionary *(*RwTexDictionaryCallBack)(RwTexDictionary *dict, void *data);
typedef RwTexture *(*RwTextureCallBackRead)(const RwChar *name, const RwChar *maskName);
typedef RwTexture *(*RwTextureCallBackFind)(const RwChar *name);
typedef RwRaster *(*RwTextureCallBackMipmapGeneration)(RwRaster *raster, RwImage *sourceImage);
typedef RwBool (*RwTextureCallBackMipmapName)(RwChar *name, RwChar *maskName, RwUInt8 mipLevel, RwInt32 format);
#ifdef __cplusplus
extern "C" {
#endif
extern RwImage *RwImageSetPixels(RwImage *image, RwUInt8 *pixels);
#ifdef __cplusplus
}
#endif
extern RwStream *_rwStreamInitialize(RwStream *stream, RwBool rwOwned, RwStreamType type,
                                     RwStreamAccessType accessType, const void *pData);
/* UNVERIFIED for the PS2 driver: RenderWare's generic packing, alpha in the top byte */
#define RWRGBALONG(r, g, b, a) ((RwUInt32)(((a) << 24) | ((r) << 16) | ((g) << 8) | (b)))

#define rwTEXTUREFILTERMODEMASK 0x000000FF
#define rwTEXTUREADDRESSINGUMASK 0x00000F00
#define rwTEXTUREADDRESSINGVMASK 0x0000F000
#define rwTEXTUREADDRESSINGMASK (rwTEXTUREADDRESSINGUMASK | rwTEXTUREADDRESSINGVMASK)
#define RwTextureGetRaster(t) ((t)->raster)
#define RwTextureAddRef(t) ((t)->refCount++, (t))
#define RwTextureGetName(t) ((t)->name)
#define RwTextureGetMaskName(t) ((t)->mask)
#define RwTextureGetDictionary(t) ((t)->dict)
#define RwTextureGetFilterMode(t) ((RwTextureFilterMode)((t)->filterAddressing & rwTEXTUREFILTERMODEMASK))
#define RwTextureSetFilterMode(t, f) \
    ((t)->filterAddressing = ((t)->filterAddressing & ~rwTEXTUREFILTERMODEMASK) | \
     (((RwUInt32)(f)) & rwTEXTUREFILTERMODEMASK), (t))
#define RwTextureGetAddressing(t) \
    (((((t)->filterAddressing & rwTEXTUREADDRESSINGUMASK) >> 8) == \
      (((t)->filterAddressing & rwTEXTUREADDRESSINGVMASK) >> 12)) \
         ? ((RwTextureAddressMode)(((t)->filterAddressing & rwTEXTUREADDRESSINGUMASK) >> 8)) \
         : rwTEXTUREADDRESSNATEXTUREADDRESS)
#define RwTextureGetAddressingU(t) \
    ((RwTextureAddressMode)(((t)->filterAddressing & rwTEXTUREADDRESSINGUMASK) >> 8))
#define RwTextureGetAddressingV(t) \
    ((RwTextureAddressMode)(((t)->filterAddressing & rwTEXTUREADDRESSINGVMASK) >> 12))
/* the U and V fields are ORed together before they go in (_rpMatFXTextureMaskCreate's `sll; sll; or; or` at 0x3999cc) */
#define RwTextureSetAddressing(t, a) \
    ((t)->filterAddressing = ((t)->filterAddressing & ~rwTEXTUREADDRESSINGMASK) | \
     (((((RwUInt32)(a)) << 8) & rwTEXTUREADDRESSINGUMASK) | ((((RwUInt32)(a)) << 12) & rwTEXTUREADDRESSINGVMASK)), \
     (t))
#define RwTextureSetAddressingU(t, a) \
    ((t)->filterAddressing = ((t)->filterAddressing & ~rwTEXTUREADDRESSINGUMASK) | \
     ((((RwUInt32)(a)) << 8) & rwTEXTUREADDRESSINGUMASK), (t))
#define RwTextureSetAddressingV(t, a) \
    ((t)->filterAddressing = ((t)->filterAddressing & ~rwTEXTUREADDRESSINGVMASK) | \
     ((((RwUInt32)(a)) << 12) & rwTEXTUREADDRESSINGVMASK), (t))

/* frames */
/* RenderWare's RWALIGN(RwFrame, rwFRAMEALIGNMENT): 16 on the PS2, the matrices' alignment */
typedef struct RwFrame RwFrame __attribute__((aligned(16)));
struct RwFrame
{
    RwObject object;
    RwLLLink inDirtyListLink;
    RwMatrix modelling;
    RwMatrix ltm;
    RwLinkList objectList;
    RwFrame *child;
    RwFrame *next;
    RwFrame *root;
};
typedef RwFrame *(*RwFrameCallBack)(RwFrame *frame, void *data);
/* a stream's frame list (RenderWare's own, used by the clump stream code) */
typedef struct rwFrameList
{
    RwFrame **frames;
    RwInt32 numFrames;
} rwFrameList;
typedef struct RwObjectHasFrame RwObjectHasFrame;
typedef RwObjectHasFrame *(*RwObjectHasFrameSyncFunction)(RwObjectHasFrame *object);
struct RwObjectHasFrame
{
    RwObject object;
    RwLLLink lFrame;
    RwObjectHasFrameSyncFunction sync;
};

#define RwFrameGetParent(f) ((RwFrame *)rwObjectGetParent(f))
#define rwFrameGetParent(f) ((RwFrame *)rwObjectGetParent(f))
#define RwFrameGetMatrix(f) (&(f)->modelling)
#define RwFrameGetRoot(f) ((f)->root)
#define RwFrameGetChild(f) ((f)->child)
#define rwObjectHasFrameGetFrame(object) ((RwFrame *)rwObjectGetParent(object))

/* cameras */
typedef struct RwPlane { RwV3d normal; RwReal distance; } RwPlane;
typedef struct RwFrustumPlane
{
    RwPlane plane;
    RwUInt8 closestX;
    RwUInt8 closestY;
    RwUInt8 closestZ;
    RwUInt8 pad;
} RwFrustumPlane;
typedef enum RwCameraProjection
{
    rwNACAMERAPROJECTION = 0,
    rwPERSPECTIVE = 1,
    rwPARALLEL = 2,
    rwCAMERAPROJECTIONFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwCameraProjection;
typedef enum RwCameraClearMode
{
    rwCAMERACLEARIMAGE = 0x1,
    rwCAMERACLEARZ = 0x2,
    rwCAMERACLEARSTENCIL = 0x4,
    rwCAMERACLEARMODEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwCameraClearMode;
typedef enum RwFrustumTestResult
{
    rwSPHEREOUTSIDE = 0,
    rwSPHEREBOUNDARY = 1,
    rwSPHEREINSIDE = 2,
    rwFRUSTUMTESTRESULTFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwFrustumTestResult;
/* RenderWare's RWALIGN(RwCamera, rwCAMERAALIGNMENT): 16 on the PS2 */
typedef struct RwCamera RwCamera __attribute__((aligned(16)));
typedef RwCamera *(*RwCameraBeginUpdateFunc)(RwCamera *camera);
typedef RwCamera *(*RwCameraEndUpdateFunc)(RwCamera *camera);
struct RwCamera
{
    RwObjectHasFrame object;
    RwCameraProjection projectionType;
    RwCameraBeginUpdateFunc beginUpdate;
    RwCameraEndUpdateFunc endUpdate;
    RwMatrix viewMatrix;
    RwRaster *frameBuffer;
    RwRaster *zBuffer;
    RwV2d viewWindow;
    RwV2d recipViewWindow;
    RwV2d viewOffset;
    RwReal nearPlane;
    RwReal farPlane;
    RwReal fogPlane;
    RwReal zScale, zShift;
    RwFrustumPlane frustumPlanes[6];
    RwBBox frustumBoundBox;
    RwV3d frustumCorners[8];
};
typedef RwCamera *(*RwCameraCallBack)(RwCamera *camera, void *data);

#define RwCameraGetNearClipPlane(c) ((c)->nearPlane)
#define RwCameraGetFarClipPlane(c) ((c)->farPlane)
#define RwCameraGetFogDistance(c) ((c)->fogPlane)
#define RwCameraGetRaster(c) ((c)->frameBuffer)
#define RwCameraSetRaster(c, r) ((c)->frameBuffer = (r), (c))
#define RwCameraGetZRaster(c) ((c)->zBuffer)
#define RwCameraSetZRaster(c, r) ((c)->zBuffer = (r), (c))
#define RwCameraGetFrame(c) ((RwFrame *)rwObjectGetParent(c))
#define RwCameraGetViewWindow(c) (&((c)->viewWindow))
#define RwCameraGetViewOffset(c) (&((c)->viewOffset))
#define RwCameraGetViewMatrix(c) (&((c)->viewMatrix))
#define RwCameraGetProjection(c) ((c)->projectionType)
#define RwCameraBeginUpdate(c) ((c)->beginUpdate(c))
#define RwCameraEndUpdate(c) ((c)->endUpdate(c))
#define RwCameraSetFogDistance(c, d) ((c)->fogPlane = (d), (c))

/* render states */
typedef enum RwRenderState
{
    rwRENDERSTATENARENDERSTATE = 0,
    rwRENDERSTATETEXTURERASTER,
    rwRENDERSTATETEXTUREADDRESS,
    rwRENDERSTATETEXTUREADDRESSU,
    rwRENDERSTATETEXTUREADDRESSV,
    rwRENDERSTATETEXTUREPERSPECTIVE,
    rwRENDERSTATEZTESTENABLE,
    rwRENDERSTATESHADEMODE,
    rwRENDERSTATEZWRITEENABLE,
    rwRENDERSTATETEXTUREFILTER,
    rwRENDERSTATESRCBLEND,
    rwRENDERSTATEDESTBLEND,
    rwRENDERSTATEVERTEXALPHAENABLE,
    rwRENDERSTATEBORDERCOLOR,
    rwRENDERSTATEFOGENABLE,
    rwRENDERSTATEFOGCOLOR,
    rwRENDERSTATEFOGTYPE,
    rwRENDERSTATEFOGDENSITY,
    rwRENDERSTATECULLMODE = 20,
    rwRENDERSTATESTENCILENABLE,
    rwRENDERSTATESTENCILFAIL,
    rwRENDERSTATESTENCILZFAIL,
    rwRENDERSTATESTENCILPASS,
    rwRENDERSTATESTENCILFUNCTION,
    rwRENDERSTATESTENCILFUNCTIONREF,
    rwRENDERSTATESTENCILFUNCTIONMASK,
    rwRENDERSTATESTENCILFUNCTIONWRITEMASK,
    rwRENDERSTATEALPHATESTFUNCTION,
    rwRENDERSTATEALPHATESTFUNCTIONREF,
    rwRENDERSTATEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwRenderState;
typedef enum RwStencilOperation
{
    rwSTENCILOPERATIONNASTENCILOPERATION = 0,
    rwSTENCILOPERATIONKEEP,
    rwSTENCILOPERATIONZERO,
    rwSTENCILOPERATIONREPLACE,
    rwSTENCILOPERATIONINCRSAT,
    rwSTENCILOPERATIONDECRSAT,
    rwSTENCILOPERATIONINVERT,
    rwSTENCILOPERATIONINCR,
    rwSTENCILOPERATIONDECR,
    rwSTENCILOPERATIONFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwStencilOperation;
typedef enum RwStencilFunction
{
    rwSTENCILFUNCTIONNASTENCILFUNCTION = 0,
    rwSTENCILFUNCTIONNEVER,
    rwSTENCILFUNCTIONLESS,
    rwSTENCILFUNCTIONEQUAL,
    rwSTENCILFUNCTIONLESSEQUAL,
    rwSTENCILFUNCTIONGREATER,
    rwSTENCILFUNCTIONNOTEQUAL,
    rwSTENCILFUNCTIONGREATEREQUAL,
    rwSTENCILFUNCTIONALWAYS,
    rwSTENCILFUNCTIONFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwStencilFunction;
typedef enum RwBlendFunction
{
    rwBLENDNABLEND = 0,
    rwBLENDZERO,
    rwBLENDONE,
    rwBLENDSRCCOLOR,
    rwBLENDINVSRCCOLOR,
    rwBLENDSRCALPHA,
    rwBLENDINVSRCALPHA,
    rwBLENDDESTALPHA,
    rwBLENDINVDESTALPHA,
    rwBLENDDESTCOLOR,
    rwBLENDINVDESTCOLOR,
    rwBLENDSRCALPHASAT,
    rwBLENDFUNCTIONFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwBlendFunction;
typedef enum RwShadeMode
{
    rwSHADEMODENASHADEMODE = 0,
    rwSHADEMODEFLAT,
    rwSHADEMODEGOURAUD,
    rwSHADEMODEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwShadeMode;
typedef enum RwCullMode
{
    rwCULLMODENACULLMODE = 0,
    rwCULLMODECULLNONE,
    rwCULLMODECULLBACK,
    rwCULLMODECULLFRONT,
    rwCULLMODEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwCullMode;
typedef enum RwFogType
{
    rwFOGTYPENAFOGTYPE = 0,
    rwFOGTYPELINEAR,
    rwFOGTYPEEXPONENTIAL,
    rwFOGTYPEEXPONENTIAL2,
    rwFOGTYPEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwFogType;
typedef enum RwAlphaTestFunction
{
    rwALPHATESTFUNCTIONNAALPHATESTFUNCTION = 0,
    rwALPHATESTFUNCTIONNEVER,
    rwALPHATESTFUNCTIONLESS,
    rwALPHATESTFUNCTIONEQUAL,
    rwALPHATESTFUNCTIONLESSEQUAL,
    rwALPHATESTFUNCTIONGREATER,
    rwALPHATESTFUNCTIONNOTEQUAL,
    rwALPHATESTFUNCTIONGREATEREQUAL,
    rwALPHATESTFUNCTIONALWAYS,
    rwALPHATESTFUNCTIONFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwAlphaTestFunction;
typedef enum RwPrimitiveType
{
    rwPRIMTYPENAPRIMTYPE = 0,
    rwPRIMTYPELINELIST = 1,
    rwPRIMTYPEPOLYLINE = 2,
    rwPRIMTYPETRILIST = 3,
    rwPRIMTYPETRISTRIP = 4,
    rwPRIMTYPETRIFAN = 5,
    rwPRIMTYPEPOINTLIST = 6,
    rwPRIMITIVETYPEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwPrimitiveType;
typedef RwUInt16 RwImVertexIndex;

/* Immediate mode 2D: sky2's vertex (UNVERIFIED) */
typedef struct RwSky2DVertexFields
{
    RwV3d scrVertex;
    RwReal camVertex_z;
    RwReal u;
    RwReal v;
    RwReal recipZ;
    RwReal pad1;
    RwRGBAReal color;
    RwV3d objNormal;
    RwReal pad2;
} RwSky2DVertexFields;
typedef struct RwIm2DVertex
{
    RwSky2DVertexFields els;
} RwIm2DVertex __attribute__((aligned(16)));
#define RwIm2DVertexSetCameraX(vert, camx)
#define RwIm2DVertexSetCameraY(vert, camy)
#define RwIm2DVertexSetCameraZ(vert, camz) ((vert)->els.camVertex_z = (camz))
#define RwIm2DVertexSetRecipCameraZ(vert, recipz) ((vert)->els.recipZ = (recipz))
#define RwIm2DVertexSetScreenX(vert, scrnx) ((vert)->els.scrVertex.x = (scrnx))
#define RwIm2DVertexSetScreenY(vert, scrny) ((vert)->els.scrVertex.y = (scrny))
#define RwIm2DVertexSetScreenZ(vert, scrnz) ((vert)->els.scrVertex.z = (scrnz))
#define RwIm2DVertexGetScreenX(vert) ((vert)->els.scrVertex.x)
#define RwIm2DVertexGetScreenY(vert) ((vert)->els.scrVertex.y)
#define RwIm2DVertexGetScreenZ(vert) ((vert)->els.scrVertex.z)
#define RwIm2DVertexSetU(vert, texu, recipz) ((vert)->els.u = (texu))
#define RwIm2DVertexSetV(vert, texv, recipz) ((vert)->els.v = (texv))
#define RwIm2DVertexGetU(vert) ((vert)->els.u)
#define RwIm2DVertexGetV(vert) ((vert)->els.v)
#define RwIm2DVertexSetIntRGBA(vert, r, g, b, a) \
    ((vert)->els.color.red = (RwReal)(r), (vert)->els.color.green = (RwReal)(g), \
     (vert)->els.color.blue = (RwReal)(b), (vert)->els.color.alpha = (RwReal)(a))
#define RwIm2DVertexSetRealRGBA(vert, r, g, b, a) \
    ((vert)->els.color.red = (r), (vert)->els.color.green = (g), (vert)->els.color.blue = (b), \
     (vert)->els.color.alpha = (a))

/* Immediate mode 3D: the object space vertex (UNVERIFIED for sky2) */
typedef struct RxObjSpace3DVertex
{
    RwV3d objVertex;
    RwRGBA color;
    RwV3d objNormal;
    RwReal u;
    RwReal v;
} RxObjSpace3DVertex;
typedef RxObjSpace3DVertex RwIm3DVertex;
// sky2's: the position goes through an RwV3d of the block's own and the vertex pointer is worked out once (CRope::
// Render, 3aec80: each vertex's position copied to the stack and back, the buffer pointer read once per call)
#define RwIm3DVertexSetPos(vert, imx, imy, imz) \
    do \
    { \
        RwV3d _pos; \
        _pos.x = (imx); \
        _pos.y = (imy); \
        _pos.z = (imz); \
        (vert)->objVertex = _pos; \
    } while (0)
#define RwIm3DVertexSetNormal(vert, imx, imy, imz) \
    ((vert)->objNormal.x = (imx), (vert)->objNormal.y = (imy), (vert)->objNormal.z = (imz))
#define RwIm3DVertexSetU(vert, imu) ((vert)->u = (imu))
#define RwIm3DVertexSetV(vert, imv) ((vert)->v = (imv))
// through a pointer to the colour on the PS2 (CBulletTraces::Render, 2f4780; CRegisteredMotionBlurStreak::Render,
// 2f50ec: the colour's address kept, its bytes at 0-3)
#define RwIm3DVertexSetRGBA(vert, r, g, b, a) \
    do \
    { \
        RwRGBA *_col = &(vert)->color; \
        _col->red = (RwUInt8)(r); \
        _col->green = (RwUInt8)(g); \
        _col->blue = (RwUInt8)(b); \
        _col->alpha = (RwUInt8)(a); \
    } while (0)
#define RwIm3DVertexGetPos(vert) (&((vert)->objVertex))
#define RwIm3DVertexGetNext(vert) ((vert) + 1)

enum RwIm3DTransformFlags
{
    rwIM3D_VERTEXUV = 1,
    rwIM3D_ALLOPAQUE = 2,
    rwIM3D_NOCLIP = 4,
    rwIM3D_VERTEXXYZ = 8,
    rwIM3D_VERTEXRGBA = 16,
    rwIM3DTRANSFORMFLAGSFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};

typedef struct RxPipeline RxPipeline;
typedef struct RwResEntry RwResEntry;

/* RenderWare 3.6's (p2core.h): the state of a pipeline's embedded packet */
enum rxEmbeddedPacketState
{
    rxPKST_PACKETLESS = 0,
    rxPKST_UNUSED = 1,
    rxPKST_INUSE = 2,
    rxPKST_PENDING = 3,
    rxEMBEDDEDPACKETSTATE_FORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum rxEmbeddedPacketState rxEmbeddedPacketState;

/* RenderWare 3.6's (p2core.h). The PS2's pipeline checks read pluginId (0x2c) and pluginData (0x30), as
   CCustomBuildingRenderer::IsCBPCPipelineAttached does (4bfff0) */
struct RxPipeline
{
    RwBool locked;
    RwUInt32 numNodes;
    struct RxPipelineNode *nodes;
    RwUInt32 packetNumClusterSlots;
    rxEmbeddedPacketState embeddedPacketState;
    struct RxPacket *embeddedPacket;
    RwUInt32 numInputRequirements;
    struct RxPipelineRequiresCluster *inputRequirements;
    void *superBlock;
    RwUInt32 superBlockSize;
    RwUInt32 entryPoint;
    RwUInt32 pluginId;
    RwUInt32 pluginData;
};
/* the PS2 driver's PDS plugin (rppds.h), whose pipelines carry its id */
#define rwID_PDSPLUGIN 0x131

/* RenderWare 3.6's resource arena entry (rwplcore.h): an object's instance data follows it */
typedef void (*RwResEntryDestroyNotify)(RwResEntry *resEntry);
struct RwResEntry
{
    RwLLLink link;
    RwInt32 size;
    void *owner;
    RwResEntry **ownerRef;
    RwResEntryDestroyNotify destroyNotify;
};

/* RenderWare 3.6's PS2All instance flags (ps2all.h): how an object or mesh gets reinstanced, the type of
   RxPS2AllPipeData's objInstance and meshInstance (the driver's files name the bits they use) */
typedef enum RxInstanceFlags
{
    rxINSTANCENAINSTANCEFLAG = 0x00,
    rxINSTANCEFLAGSFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RxInstanceFlags;

/* RenderWare 3.6's mesh cache (rwcore.h): an object's instanced meshes, one resource entry each */
typedef struct RwMeshCache
{
    RwUInt32 lengthOfMeshesArray;
    RwResEntry *meshes[1];
} RwMeshCache;

/* RenderWare 3.6's PS2All instance data header (PS2All's p2stdclsw.h / ps2allpipe.h), after each mesh's
   RwResEntry: only the members the game reads are laid out as the code uses them (refCnt at 0, data at 8, the
   instanced DMA chain, quadword aligned) */
typedef struct rwPS2AllResEntryHeader
{
    RwInt32 refCnt;
    RwInt32 clrCnt;
    RwUInt128 *data;
} rwPS2AllResEntryHeader;
enum RwVideoModeFlag
{
    rwVIDEOMODEEXCLUSIVE = 0x0001,
    rwVIDEOMODEINTERLACE = 0x0002,
    rwVIDEOMODEFFINTERLACE = 0x0004,
    rwVIDEOMODEFSAA0 = 0x0008,
    rwVIDEOMODEFSAA1 = 0x0010,
    rwVIDEOMODEFLAGFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RwVideoModeFlag RwVideoModeFlag;
typedef struct RwVideoMode
{
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwVideoModeFlag flags;
    RwInt32 refRate;
    RwInt32 format;
} RwVideoMode;

typedef struct RwEngineOpenParams
{
    void *displayID;
} RwEngineOpenParams;

#ifdef __cplusplus
extern "C" {
#endif
extern void RxPipelineSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RwBool _rxPipelineClose(void);
extern RxPipeline *RxPipelineCreate(void);
extern void RxPipelineDestroy(RxPipeline *pipeline);
extern rwFrameList *_rwFrameListStreamRead(RwStream *stream, rwFrameList *frameList);
extern void RwFrameListSetAutoUpdate(RwBool flag);
extern RwInt32 RwFrameRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                           RwPluginDataChunkWriteCallBack writeCB,
                                           RwPluginDataChunkGetSizeCallBack getSizeCB);
extern RwInt32 RwFrameSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
extern rwFrameList *_rwFrameListInitialize(rwFrameList *frameList, RwFrame *frame);
extern RwBool _rwFrameListFindFrame(const rwFrameList *frameList, const RwFrame *frame, RwInt32 *index);
extern rwFrameList *_rwFrameListDeinitialize(rwFrameList *frameList);
extern RwUInt32 _rwFrameListStreamGetSize(const rwFrameList *frameList);
extern void RwRasterSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
/* rasters, images, textures */
extern RwRaster *RwRasterCreate(RwInt32 width, RwInt32 height, RwInt32 depth, RwInt32 flags);
extern RwBool RwRasterDestroy(RwRaster *raster);
extern RwRaster *RwRasterGetOffset(RwRaster *raster, RwInt16 *xOffset, RwInt16 *yOffset);
extern RwInt32 RwRasterGetNumLevels(RwRaster *raster);
extern RwRaster *RwRasterSubRaster(RwRaster *subRaster, RwRaster *raster, RwRect *rect);
extern RwRaster *RwRasterRenderFast(RwRaster *raster, RwInt32 x, RwInt32 y);
extern RwRaster *RwRasterRender(RwRaster *raster, RwInt32 x, RwInt32 y);
extern RwRaster *RwRasterRenderScaled(RwRaster *raster, RwRect *rect);
extern RwRaster *RwRasterPushContext(RwRaster *raster);
extern RwRaster *RwRasterPopContext(void);
extern RwRaster *RwRasterGetCurrentContext(void);
extern RwBool RwRasterClear(RwInt32 pixelValue);
extern RwBool RwRasterClearRect(RwRect *rect, RwInt32 pixelValue);
extern RwRaster *RwRasterShowRaster(RwRaster *raster, void *dev, RwUInt32 flags);
extern RwUInt8 *RwRasterLock(RwRaster *raster, RwUInt8 level, RwInt32 lockMode);
extern RwRaster *RwRasterUnlock(RwRaster *raster);
extern RwUInt8 *RwRasterLockPalette(RwRaster *raster, RwInt32 lockMode);
extern RwRaster *RwRasterUnlockPalette(RwRaster *raster);
extern RwInt32 RwRasterRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                      RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
extern RwInt32 RwRasterGetPluginOffset(RwUInt32 pluginID);
extern RwBool RwRasterValidatePlugins(const RwRaster *raster);
extern RwImage *RwImageMakeMask(RwImage *image);
extern RwImage *RwImageApplyMask(RwImage *image, const RwImage *mask);
extern RwImage *RwImageRead(const RwChar *imageName);
extern RwImage *RwImageReadMaskedImage(const RwChar *imageName, const RwChar *maskName);
extern RwImage *RwImageGammaCorrect(RwImage *image);
extern void RwImageSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern void RwImageFormatSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RwImage *RwImageCreate(RwInt32 width, RwInt32 height, RwInt32 depth);
extern RwBool RwImageDestroy(RwImage *image);
extern RwImage *RwImageAllocatePixels(RwImage *image);
extern RwImage *RwImageFreePixels(RwImage *image);
extern RwImage *RwImageCopy(RwImage *destImage, const RwImage *sourceImage);
extern RwImage *RwImageWrite(RwImage *image, const RwChar *imageName);
extern RwChar *RwImageGetPath(void);
extern RwChar *RwImageSetPath(const RwChar *path);
extern void _rwImageSwapPath(RwChar **path, RwInt32 *size);
extern RwUInt32 RwRGBAToPixel(RwRGBA *rgbIn, RwInt32 rasterFormat);
extern RwRGBA *RwRGBASetFromPixel(RwRGBA *rgbOut, RwUInt32 pixelValue, RwInt32 rasterFormat);
extern RwBool RwImageSetGamma(RwReal gammaValue);
extern RwReal RwImageGetGamma(void);
extern RwRGBA *RwRGBAGammaCorrect(RwRGBA *rgb);
extern RwInt32 RwImageRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                     RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
extern RwInt32 RwImageGetPluginOffset(RwUInt32 pluginID);
extern RwBool RwImageValidatePlugins(const RwImage *image);
extern const RwChar *RwImageFindFileType(const RwChar *imageName);
extern RwInt32 RwImageStreamGetSize(const RwImage *image);
extern const RwImage *RwImageStreamWrite(const RwImage *image, RwStream *stream);
extern RwImage *RwImageSetFromRaster(RwImage *image, RwRaster *raster);
extern RwRaster *RwRasterSetFromImage(RwRaster *raster, RwImage *image);
extern RwRGBA *RwRGBAGetRasterPixel(RwRGBA *rgbOut, RwRaster *raster, RwInt32 x, RwInt32 y);
extern RwRaster *RwRasterReadMaskedRaster(const RwChar *filename, const RwChar *maskname);
extern RwImage *RwImageFindRasterFormat(RwImage *ipImage, RwInt32 nRasterType, RwInt32 *npWidth, RwInt32 *npHeight,
                                        RwInt32 *npDepth, RwInt32 *npFormat);
extern RwImage *RwImageResample(RwImage *destImage, const RwImage *sourceImage);
extern RwImage *RwImageCreateResample(const RwImage *srcImage, RwInt32 width, RwInt32 height);
extern RwTexture *RwTextureRead(const RwChar *name, const RwChar *maskName);
extern RwBool RwTextureSetMipmapping(RwBool enable);
extern RwBool RwTextureGetMipmapping(void);
extern RwBool RwTextureSetAutoMipmapping(RwBool enable);
extern RwBool RwTextureGetAutoMipmapping(void);
extern RwBool RwTextureSetMipmapGenerationCallBack(RwTextureCallBackMipmapGeneration callback);
extern RwTextureCallBackMipmapGeneration RwTextureGetMipmapGenerationCallBack(void);
extern RwBool RwTextureSetMipmapNameCallBack(RwTextureCallBackMipmapName callback);
extern RwTextureCallBackMipmapName RwTextureGetMipmapNameCallBack(void);
extern RwBool RwTextureGenerateMipmapName(RwChar *name, RwChar *maskName, RwUInt8 mipLevel, RwInt32 format);
extern RwBool RwTextureRasterGenerateMipmaps(RwRaster *raster, RwImage *image);
extern RwBool _rwTextureSetAutoMipMapState(RwBool enable);
extern RwBool _rwTextureGetAutoMipMapState(void);
RwTextureCallBackRead RwTextureGetReadCallBack(void);
RwBool RwTextureSetReadCallBack(RwTextureCallBackRead fpCallBack);
RwTextureCallBackFind RwTextureGetFindCallBack(void);
RwBool RwTextureSetFindCallBack(RwTextureCallBackFind fpCallBack);
extern RwTexture *RwTextureSetName(RwTexture *texture, const RwChar *name);
extern RwTexture *RwTextureSetMaskName(RwTexture *texture, const RwChar *maskName);
extern void RwTexDictionarySetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RwTexDictionary *RwTexDictionaryCreate(void);
extern RwBool RwTexDictionaryDestroy(RwTexDictionary *dict);
extern void RwTextureSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RwTexture *RwTextureCreate(RwRaster *raster);
extern RwBool RwTextureDestroy(RwTexture *texture);
extern RwTexture *RwTextureSetRaster(RwTexture *texture, RwRaster *raster);
extern RwTexture *RwTexDictionaryAddTexture(RwTexDictionary *dict, RwTexture *texture);
extern RwTexture *RwTexDictionaryRemoveTexture(RwTexture *texture);
extern RwTexture *RwTexDictionaryFindNamedTexture(RwTexDictionary *dict, const RwChar *name);
extern RwTexDictionary *RwTexDictionaryGetCurrent(void);
extern RwTexDictionary *RwTexDictionarySetCurrent(RwTexDictionary *dict);
extern const RwTexDictionary *RwTexDictionaryForAllTextures(const RwTexDictionary *dict,
                                                            RwTextureCallBack fpCallBack, void *pData);
extern RwBool RwTexDictionaryForAllTexDictionaries(RwTexDictionaryCallBack fpCallBack, void *pData);
extern RwInt32 RwTextureRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                       RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
extern RwInt32 RwTexDictionaryRegisterPlugin(RwInt32 size, RwUInt32 pluginID,
                                             RwPluginObjectConstructor constructCB,
                                             RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
extern RwInt32 RwTextureGetPluginOffset(RwUInt32 pluginID);
extern RwInt32 RwTexDictionaryGetPluginOffset(RwUInt32 pluginID);
extern RwBool RwTextureValidatePlugins(const RwTexture *texture);
extern RwBool RwTexDictionaryValidatePlugins(const RwTexDictionary *dict);
extern RwTexDictionary *RwTexDictionaryStreamRead(RwStream *stream);
extern const RwTexDictionary *RwTexDictionaryStreamWrite(const RwTexDictionary *texDict, RwStream *stream);

/* frames */
extern RwFrame *RwFrameForAllObjects(RwFrame *frame, RwObjectCallBack callBack, void *data);
extern RwFrame *RwFrameTranslate(RwFrame *frame, const RwV3d *v, RwOpCombineType combine);
extern RwFrame *RwFrameRotate(RwFrame *frame, const RwV3d *axis, RwReal angle, RwOpCombineType combine);
extern RwFrame *RwFrameScale(RwFrame *frame, const RwV3d *v, RwOpCombineType combine);
extern RwFrame *RwFrameTransform(RwFrame *frame, const RwMatrix *m, RwOpCombineType combine);
extern RwFrame *RwFrameOrthoNormalize(RwFrame *frame);
extern RwFrame *RwFrameSetIdentity(RwFrame *frame);
extern RwFrame *RwFrameCloneHierarchy(RwFrame *root);
extern RwBool RwFrameDestroyHierarchy(RwFrame *frame);
extern RwFrame *RwFrameForAllChildren(RwFrame *frame, RwFrameCallBack callBack, void *data);
extern RwFrame *RwFrameRemoveChild(RwFrame *child);
extern RwFrame *RwFrameAddChild(RwFrame *parent, RwFrame *child);
extern RwFrame *RwFrameAddChildNoUpdate(RwFrame *parent, RwFrame *child);
extern RwFrame *(RwFrameGetRoot)(const RwFrame *frame);
extern RwMatrix *RwFrameGetLTM(RwFrame *frame);
extern RwFrame *RwFrameUpdateObjects(RwFrame *frame);
extern void RwFrameSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RwFrame *RwFrameCreate(void);
extern RwBool RwFrameInit(RwFrame *frame);
extern RwBool RwFrameDeInit(RwFrame *frame);
extern RwBool RwFrameDestroy(RwFrame *frame);
extern void _rwFrameInternalDeInit(RwFrame *frame);
extern RwBool RwFrameDirty(const RwFrame *frame);
extern RwInt32 RwFrameCount(RwFrame *frame);
extern RwInt32 _rwFrameSetStaticPluginsSize(RwInt32 size);
extern RwInt32 RwFrameRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                     RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
extern RwInt32 RwFrameGetPluginOffset(RwUInt32 pluginID);
extern RwBool RwFrameValidatePlugins(const RwFrame *frame);
extern RwFrame *_rwFrameCloneAndLinkClones(RwFrame *root);
extern RwFrame *_rwFramePurgeClone(RwFrame *root);

/* cameras */
extern RwCamera *RwCameraCreate(void);
/* the function forms of the update macros: the PS2's game code calls them (0x33D950, 0x33D970) where it isn't given
   the macros' direct calls through the camera; written (RwCameraBeginUpdate)(c) there */
extern RwCamera *(RwCameraBeginUpdate)(RwCamera *camera);
extern RwCamera *(RwCameraEndUpdate)(RwCamera *camera);
extern RwCamera *RwCameraClear(RwCamera *camera, RwRGBA *colour, RwInt32 clearMode);
extern RwCamera *RwCameraShowRaster(RwCamera *camera, void *pDev, RwUInt32 flags);
extern void RwCameraSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RwBool RwCameraDestroy(RwCamera *camera);
extern RwCamera *RwCameraSetViewOffset(RwCamera *camera, const RwV2d *offset);
extern RwCamera *RwCameraSetViewWindow(RwCamera *camera, const RwV2d *viewWindow);
extern RwCamera *RwCameraSetProjection(RwCamera *camera, RwCameraProjection projection);
extern RwCamera *RwCameraSetNearClipPlane(RwCamera *camera, RwReal nearClip);
extern RwCamera *RwCameraSetFarClipPlane(RwCamera *camera, RwReal farClip);
extern RwInt32 RwCameraRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                      RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
extern RwInt32 RwCameraGetPluginOffset(RwUInt32 pluginID);
extern RwBool RwCameraValidatePlugins(const RwCamera *camera);
extern RwFrustumTestResult RwCameraFrustumTestSphere(const RwCamera *camera, const RwSphere *sphere);
extern RwCamera *RwCameraGetCurrentCamera(void);
#define RwCameraSetFrame(c, f) (_rwObjectHasFrameSetFrame((c), (f)), (c))
extern void _rwObjectHasFrameSetFrame(void *object, RwFrame *frame);

/* render states, immediate mode */
extern RwBool RwRenderStateSet(RwRenderState state, void *value);
extern RwBool RwRenderStateGet(RwRenderState state, void *value);
extern RwReal RwIm2DGetNearScreenZ(void);
extern RwReal RwIm2DGetFarScreenZ(void);
/* RW 3.6's non-debug macro forms: the game reads the open device's z values from the globals (CSprite::InitSpriteBuffer,
   0x11d300: 8250c8 and 8250cc); no out-of-line copy is in the game */
#define RwIm2DGetNearScreenZ() (RWSRCGLOBAL(dOpenDevice).zBufferNear)
#define RwIm2DGetFarScreenZ() (RWSRCGLOBAL(dOpenDevice).zBufferFar)
extern RwBool RwIm2DRenderLine(RwIm2DVertex *vertices, RwInt32 numVertices, RwInt32 vert1, RwInt32 vert2);
extern RwBool RwIm2DRenderTriangle(RwIm2DVertex *vertices, RwInt32 numVertices, RwInt32 vert1, RwInt32 vert2,
                                   RwInt32 vert3);
extern RwBool RwIm2DRenderPrimitive(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices);
extern RwBool RwIm2DRenderIndexedPrimitive(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices,
                                           RwImVertexIndex *indices, RwInt32 numIndices);
/* RW 3.6's non-debug macro forms: the game calls the open device's functions through the globals (CCheckpoints::Render,
   0x2f9860, calls fpRenderStateSet at 8250d0 with jalr); none of these has an out-of-line copy in the game */
#define RwRenderStateSet(_state, _value)                                                                           \
    (((RwBool (*)(RwRenderState, void *))RWSRCGLOBAL(dOpenDevice).fpRenderStateSet)((_state), (_value)))
#define RwRenderStateGet(_state, _value)                                                                           \
    (((RwBool (*)(RwRenderState, void *))RWSRCGLOBAL(dOpenDevice).fpRenderStateGet)((_state), (_value)))
#define RwIm2DRenderLine(_vertices, _numVertices, _vert1, _vert2)                                                  \
    (((RwBool (*)(RwIm2DVertex *, RwInt32, RwInt32, RwInt32))RWSRCGLOBAL(dOpenDevice).fpIm2DRenderLine)(          \
        (_vertices), (_numVertices), (_vert1), (_vert2)))
#define RwIm2DRenderTriangle(_vertices, _numVertices, _vert1, _vert2, _vert3)                                      \
    (((RwBool (*)(RwIm2DVertex *, RwInt32, RwInt32, RwInt32, RwInt32))RWSRCGLOBAL(dOpenDevice)                    \
          .fpIm2DRenderTriangle)((_vertices), (_numVertices), (_vert1), (_vert2), (_vert3)))
#define RwIm2DRenderPrimitive(_primType, _vertices, _numVertices)                                                  \
    (((RwBool (*)(RwPrimitiveType, RwIm2DVertex *, RwInt32))RWSRCGLOBAL(dOpenDevice).fpIm2DRenderPrimitive)(      \
        (_primType), (_vertices), (_numVertices)))
#define RwIm2DRenderIndexedPrimitive(_primType, _vertices, _numVertices, _indices, _numIndices)                    \
    (((RwBool (*)(RwPrimitiveType, RwIm2DVertex *, RwInt32, RwImVertexIndex *, RwInt32))RWSRCGLOBAL(dOpenDevice)  \
          .fpIm2DRenderIndexedPrimitive)((_primType), (_vertices), (_numVertices), (_indices), (_numIndices)))
extern void *RwIm3DTransform(RwIm3DVertex *pVerts, RwUInt32 numVerts, RwMatrix *ltm, RwUInt32 flags);
extern RwBool RwIm3DEnd(void);
extern RwBool RwIm3DRenderLine(RwInt32 vert1, RwInt32 vert2);
extern RwBool RwIm3DRenderTriangle(RwInt32 vert1, RwInt32 vert2, RwInt32 vert3);
extern RwBool RwIm3DRenderIndexedPrimitive(RwPrimitiveType primType, RwImVertexIndex *indices,
                                           RwInt32 numIndices);
extern RwBool RwIm3DRenderPrimitive(RwPrimitiveType primType);

extern RwBool RwEngineOpen(RwEngineOpenParams *initParams);
extern RwInt32 RwEngineGetNumSubSystems(void);
extern RwInt32 RwEngineGetCurrentSubSystem(void);
extern RwInt32 RwEngineGetNumVideoModes(void);
extern RwInt32 RwEngineGetCurrentVideoMode(void);
extern RwBool RwEngineSetVideoMode(RwInt32 modeIndex);
extern RwInt32 RwEngineGetTextureMemorySize(void);
extern RwInt32 RwEngineGetMaxTextureSize(void);
extern RwBool RwEngineSetFocus(RwBool enable);
extern RwBool RwEngineStop(void);
extern RwBool RwEngineStart(void);
extern RwBool RwEngineClose(void);
extern RwUInt32 RwEngineGetVersion(void);
/* engine */
extern RwBool RwEngineInit(const RwMemoryFunctions *memFuncs, RwUInt32 initFlags, RwUInt32 resArenaSize);
extern RwInt32 RwEngineRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor initCB,
                                      RwPluginObjectDestructor termCB);
extern RwInt32 RwEngineGetPluginOffset(RwUInt32 pluginID);
extern RwBool RwEngineTerm(void);
extern RwSubSystemInfo *RwEngineGetSubSystemInfo(RwSubSystemInfo *subSystemInfo, RwInt32 subSystemIndex);
extern RwBool RwEngineSetSubSystem(RwInt32 subSystemIndex);
extern RwVideoMode *RwEngineGetVideoModeInfo(RwVideoMode *modeinfo, RwInt32 modeIndex);
extern RwMetrics *RwEngineGetMetrics(void);
extern RwBool RwResourcesSetArenaSize(RwUInt32 size);
extern RwBool RwResourcesEmptyArena(void);
extern RwInt32 RwResourcesGetArenaSize(void);
extern RwInt32 RwResourcesGetArenaUsage(void);
extern RwBool RwResourcesFreeResEntry(RwResEntry *entry);
#ifdef __cplusplus
}
#endif

#endif
