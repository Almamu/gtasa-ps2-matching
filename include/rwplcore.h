/* RenderWare Graphics 3.6, platform core: our own header for the PS2 (sky2) build, written from the public API.
   Only what the game uses; layouts are RenderWare's, which a wrong guess shows as a function that doesn't match. */
#ifndef RWPLCORE_H
#define RWPLCORE_H

#include <stddef.h>

/* basic types */
typedef int RwInt32;
typedef RwInt32 RwFixed; /* 32 bits, as the image resampling's shifts show (baresamp.c) */
typedef unsigned int RwUInt32;
typedef short RwInt16;
typedef unsigned short RwUInt16;
typedef signed char RwInt8;
typedef unsigned char RwUInt8;
typedef char RwChar;
typedef float RwReal;
/* RenderWare's view of a real's bits */
typedef union RwSplitBits RwSplitBits;
union RwSplitBits
{
    RwReal nReal;
    volatile RwInt32 nInt;
    volatile RwUInt32 nUInt;
};
typedef RwInt32 RwBool;
typedef RwUInt8 RwBool8;  /* not RenderWare's: the game's bool8 */
#if defined(__GNUC__) && !defined(__MWERKS__)
/* EE GCC has 64-bit long and 128-bit long long; CodeWarrior uses 64-bit long long. */
typedef long RwInt64;
typedef unsigned long RwUInt64;
typedef unsigned int RwUInt128 __attribute__((mode(TI)));
typedef signed int RwInt128 __attribute__((mode(TI)));
#else
typedef long long RwInt64;
typedef unsigned long long RwUInt64;
typedef unsigned __int128 RwUInt128;  /* the EE's quadwords (lq/sq) */
typedef __int128 RwInt128;
#endif

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
/* RenderWare's statement macros are MACRO_START { ... } MACRO_STOP: a do-while(0), which ee-gcc keeps a loop note
   for (a scheduling barrier, and the aligned label after a block) */
#ifndef MACRO_START
#define MACRO_START do
#endif
#ifndef MACRO_STOP
#define MACRO_STOP while (0)
#endif
/* RenderWare's argument checks. A release build compiles them to nothing, but ee-gcc 2.95 counts the empty if's
   insns before it optimises them away, towards the size under which it holds a function back to the end of its file
   for inlining (8 * (8 + arguments), integrate.c's function_cannot_inline_p). TODO(#1599): not evidenced. Only
   SkyNativeTextureWrite, SkinGeometryWrite, _rpTriStripMeshComplementTunnel and RwFreeListCreateAndPreallocateSpace
   use it: the original writes them where they're defined, and with these checks ours are big enough to be too, with
   the same code. Used anywhere else it would move other functions */
#define RWASSERT(condition) \
    if (!(condition))       \
    {                       \
    }                       \
    else
#define RWFORCEENUMSIZEINT ((RwInt32)((~((RwUInt32)0)) >> 1))
#define RWSTRING(s) (s)
/* RenderWare's string functions go through its globals' vectors (RWSRCGLOBAL(stringFuncs.vecStrlen), as RenderWare
   writes them; the game's NodeNameStreamGetSize (111e80) calls strlen through the pointer at 8251d0). Naming the
   member inside RWSRCGLOBAL matters to ee-gcc's C++: RtDictFindNamedEntry (0x4fda28) reaches vecStrcmp at
   ourGlobals+0x114, where RWSRCGLOBAL(stringFuncs).vecStrcmp gives (ourGlobals+0xf0)+0x24 */
#define rwsprintf RWSRCGLOBAL(stringFuncs.vecSprintf)
#define rwstrcpy(_dst, _src) RWSRCGLOBAL(stringFuncs.vecStrcpy)(_dst, _src)
#define rwstrlen(_str) RWSRCGLOBAL(stringFuncs.vecStrlen)(_str)
#define rwstrcmp(_s1, _s2) RWSRCGLOBAL(stringFuncs.vecStrcmp)(_s1, _s2)
#define rwstrcat(_dst, _src) RWSRCGLOBAL(stringFuncs.vecStrcat)(_dst, _src)
#define rwstrchr(_str, _c) RWSRCGLOBAL(stringFuncs.vecStrchr)(_str, _c)
#define rwsscanf RWSRCGLOBAL(stringFuncs.vecSscanf)
#define rwPI ((RwReal)(3.1415926535f))

/* vectors, matrices, colours */
typedef struct RwV2d { RwReal x, y; } RwV2d;
typedef struct RwV3d { RwReal x, y, z; } RwV3d;
typedef struct RwV4d { RwReal x, y, z, w; } RwV4d;
typedef struct RwRect { RwInt32 x, y, w, h; } RwRect;
typedef struct RwSphere { RwV3d center; RwReal radius; } RwSphere;
typedef struct RwBBox { RwV3d sup; RwV3d inf; } RwBBox;
typedef struct RwLine { RwV3d start; RwV3d end; } RwLine;
typedef struct RwTexCoords { RwReal u, v; } RwTexCoords;

/* the PS2's matrices are 16-byte aligned (VU0 loads them with lqc2) */
typedef struct RwMatrixTag
{
    RwV3d right;
    RwUInt32 flags;
    RwV3d up;
    RwUInt32 pad1;
    RwV3d at;
    RwUInt32 pad2;
    RwV3d pos;
    RwUInt32 pad3;
} RwMatrix __attribute__((aligned(16)));
typedef RwMatrix RwMatrixTag;

enum RwMatrixType
{
    rwMATRIXTYPENORMAL = 0x00000001,
    rwMATRIXTYPEORTHOGONAL = 0x00000002,
    rwMATRIXTYPEORTHONORMAL = 0x00000003,
    rwMATRIXTYPEMASK = 0x00000003,
    rwMATRIXTYPEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
enum RwMatrixFlag
{
    rwMATRIXINTERNALIDENTITY = 0x00020000,
    rwMATRIXFLAGFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RwOpCombineType
{
    rwCOMBINEREPLACE,
    rwCOMBINEPRECONCAT,
    rwCOMBINEPOSTCONCAT,
    rwOPCOMBINETYPEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwOpCombineType;

typedef struct RwRGBA { RwUInt8 red, green, blue, alpha; } RwRGBA;
typedef struct RwRGBAReal { RwReal red, green, blue, alpha; } RwRGBAReal;

#define RwRGBAAssign(_target, _source) (*(_target) = *(_source))
#define RwRGBARealAssign(_target, _source) (*(_target) = *(_source))

/* lists */
typedef struct RwLLLink { struct RwLLLink *next; struct RwLLLink *prev; } RwLLLink;
typedef struct RwLinkList { RwLLLink link; } RwLinkList;
typedef struct RwSLLink { struct RwSLLink *next; } RwSLLink;
typedef struct RwSingleList { RwSLLink link; } RwSingleList;

/* RenderWare 3.6's list macros are comma expressions, not MACRO_START/MACRO_STOP statements: as statements,
   RwFreeListCreate, RwFrameTranslate, RpClumpAddAtomic and the rest of their users stop matching */
#define rwLinkListInitialize(list) ((list)->link.next = (RwLLLink *)(list), (list)->link.prev = (RwLLLink *)(list))
#define rwLinkListEmpty(list) (((list)->link.next) == (&(list)->link))
#define rwLinkListAddLLLink(list, linkvar) \
    ((linkvar)->next = (list)->link.next, (linkvar)->prev = (RwLLLink *)(list), \
     ((list)->link.next)->prev = (linkvar), (list)->link.next = (linkvar))
#define rwLinkListRemoveLLLink(linkvar) \
    (((linkvar)->prev)->next = (linkvar)->next, ((linkvar)->next)->prev = (linkvar)->prev)
#define rwLinkListGetFirstLLLink(list) ((list)->link.next)
#define rwLinkListGetLastLLLink(list) ((list)->link.prev)
#define rwLinkListGetTerminator(list) (&((list)->link))
#define rwLLLinkGetNext(linkvar) ((linkvar)->next)
#define rwLLLinkGetPrevious(linkvar) ((linkvar)->prev)
#define rwLLLinkInitialize(linkvar) ((linkvar)->prev = (RwLLLink *)NULL, (linkvar)->next = (RwLLLink *)NULL)
#define rwLLLinkAttached(linkvar) ((linkvar)->next)
#define rwLLLinkGetData(linkvar, type, entry) ((type *)(((RwUInt8 *)(linkvar)) - offsetof(type, entry)))

/* objects */
typedef struct RwObject
{
    RwUInt8 type;
    RwUInt8 subType;
    RwUInt8 flags;
    RwUInt8 privateFlags;
    void *parent;
} RwObject;
typedef RwObject *(*RwObjectCallBack)(RwObject *object, void *data);

#define rwObjectGetType(o) (((const RwObject *)(o))->type)
#define rwObjectSetType(o, t) (((RwObject *)(o))->type) = (RwUInt8)(t)
#define rwObjectGetSubType(o) (((const RwObject *)(o))->subType)
#define rwObjectSetSubType(o, t) (((RwObject *)(o))->subType) = (RwUInt8)(t)
#define rwObjectGetFlags(o) (((const RwObject *)(o))->flags)
#define rwObjectSetFlags(o, f) (((RwObject *)(o))->flags) = (RwUInt8)(f)
#define rwObjectTestFlags(o, f) ((((const RwObject *)(o))->flags) & (RwUInt8)(f))
#define rwObjectGetPrivateFlags(o) (((const RwObject *)(o))->privateFlags)
#define rwObjectSetPrivateFlags(o, f) (((RwObject *)(o))->privateFlags) = (RwUInt8)(f)
#define rwObjectGetParent(object) (((const RwObject *)(object))->parent)
#define rwObjectSetParent(c, p) (((RwObject *)(c))->parent) = (void *)(p)
#define rwObjectInitialize(o, t, s) \
    MACRO_START \
    { \
        ((RwObject *)(o))->type = (RwUInt8)(t); \
        ((RwObject *)(o))->subType = (RwUInt8)(s); \
        ((RwObject *)(o))->flags = 0; \
        ((RwObject *)(o))->privateFlags = 0; \
        ((RwObject *)(o))->parent = NULL; \
    } \
    MACRO_STOP
#define RwObjectGetType(o) rwObjectGetType(o)

/* memory */
typedef struct RwMemoryFunctions
{
    void *(*rwmalloc)(size_t size, RwUInt32 hint);
    void (*rwfree)(void *mem);
    void *(*rwrealloc)(void *mem, size_t newSize, RwUInt32 hint);
    void *(*rwcalloc)(size_t numObj, size_t sizeObj, RwUInt32 hint);
} RwMemoryFunctions;
typedef struct RwFreeList RwFreeList;
/* a plugin module's globals' place in RwEngineInstance */
typedef struct RwModuleInfo
{
    RwInt32 globalsOffset;
    RwInt32 numInstances;
} RwModuleInfo;

typedef void (*RwFreeListCallBack)(void *entry, void *data);

#ifdef __cplusplus
extern "C" {
#endif
extern RwFreeList *RwFreeListCreate(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment, RwUInt32 hint);
extern RwFreeList *RwFreeListCreateAndPreallocateSpace(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment,
                                                       RwInt32 numBlocksToPreallocate,
                                                       RwFreeList *inPlaceSpaceForFreeListStruct, RwUInt32 hint);
extern void *_rwFreeListAllocReal(RwFreeList *freeList, RwUInt32 hint);
extern RwInt32 RwFreeListPurgeAllFreeLists(void);
extern RwMemoryFunctions *RwOsGetMemoryInterface(void);
extern RwBool RwFreeListDestroy(RwFreeList *freelist);
extern void RwFreeListSetFlags(RwFreeList *freeList, RwUInt32 flags);
extern RwUInt32 RwFreeListGetFlags(RwFreeList *freeList);
extern RwFreeList *_rwFreeListFreeReal(RwFreeList *freeList, void *entry);
extern RwInt32 RwFreeListPurge(RwFreeList *freeList);
extern RwFreeList *RwFreeListForAllUsed(RwFreeList *freeList, RwFreeListCallBack fpCallBack, void *pData);
extern void *RwFreeListAlloc(RwFreeList *freelist, RwUInt32 hint);
extern RwFreeList *RwFreeListFree(RwFreeList *freelist, void *pMem);
#ifdef __cplusplus
}
#endif

/* RwEngineInstance: the globals RenderWare reaches through RWSRCGLOBAL */
typedef struct RwGlobals RwGlobals;
typedef RwBool (*RwStandardFunc)(void *pOut, void *pInOut, RwInt32 nI);
enum RwStandard
{
    rwSTANDARDNASTANDARD = 0,
    rwSTANDARDCAMERABEGINUPDATE,
    rwSTANDARDRGBTODEVICE,
    rwSTANDARDDEVICETORGB,
    rwSTANDARDRASTERCREATE,
    rwSTANDARDRASTERDESTROY,
    rwSTANDARDIMAGEGETRASTER,
    rwSTANDARDRASTERSETIMAGE,
    rwSTANDARDTEXTURESETRASTER,
    rwSTANDARDIMAGEFINDRASTERFORMAT,
    rwSTANDARDCAMERAENDUPDATE,
    rwSTANDARDSETRASTERCONTEXT,
    rwSTANDARDRASTERSUBRASTER,
    rwSTANDARDRASTERCLEARRECT,
    rwSTANDARDRASTERCLEAR,
    rwSTANDARDRASTERLOCK,
    rwSTANDARDRASTERUNLOCK,
    rwSTANDARDRASTERRENDER,
    rwSTANDARDRASTERRENDERSCALED,
    rwSTANDARDRASTERRENDERFAST,
    rwSTANDARDRASTERSHOWRASTER,
    rwSTANDARDCAMERACLEAR,
    rwSTANDARDHINTRENDERF2B,
    rwSTANDARDRASTERLOCKPALETTE,
    rwSTANDARDRASTERUNLOCKPALETTE,
    rwSTANDARDNATIVETEXTUREGETSIZE,
    rwSTANDARDNATIVETEXTUREREAD,
    rwSTANDARDNATIVETEXTUREWRITE,
    rwSTANDARDRASTERGETMIPLEVELS,
    rwSTANDARDNUMOFSTANDARD,
    rwSTANDARDFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RwStandard RwStandard;
/* file and string interfaces (RwOsGetFileInterface, RWSRCGLOBAL(stringFuncs)) */
typedef struct RwFileFunctions
{
    RwBool (*rwfexist)(const char *name);
    void *(*rwfopen)(const char *name, const char *mode);
    int (*rwfclose)(void *fptr);
    size_t (*rwfread)(void *addr, size_t size, size_t count, void *fptr);
    size_t (*rwfwrite)(const void *addr, size_t size, size_t count, void *fptr);
    char *(*rwfgets)(char *buffer, int maxLen, void *fptr);
    int (*rwfputs)(const char *buffer, void *fptr);
    int (*rwfeof)(void *fptr);
    int (*rwfseek)(void *fptr, long offset, int origin);
    int (*rwfflush)(void *fptr);
    int (*rwftell)(void *fptr);
} RwFileFunctions;
typedef struct RwStringFunctions
{
    int (*vecSprintf)(char *buffer, const char *format, ...);
    int (*vecVsprintf)(char *buffer, const char *format, void *argptr);
    char *(*vecStrcpy)(char *dst, const char *src);
    char *(*vecStrncpy)(char *dst, const char *src, size_t n);
    char *(*vecStrcat)(char *dst, const char *src);
    char *(*vecStrncat)(char *dst, const char *src, size_t n);
    char *(*vecStrrchr)(const char *s, int c);
    char *(*vecStrchr)(const char *s, int c);
    char *(*vecStrstr)(const char *s, const char *ss);
    int (*vecStrcmp)(const char *s1, const char *s2);
    int (*vecStrncmp)(const char *s1, const char *s2, size_t n);
    int (*vecStricmp)(const char *s1, const char *s2);
    size_t (*vecStrlen)(const char *s);
    char *(*vecStrUpr)(char *s);
    char *(*vecStrLwr)(char *s);
    char *(*vecStrtok)(char *s, const char *delim);
    int (*vecSscanf)(const char *buffer, const char *format, ...);
} RwStringFunctions;
/* RenderWare 3.6's RwDevice and the start of RwGlobals (UNVERIFIED: the PS2 driver's layout is a guess from the
   generic core's) */
typedef struct RwDevice
{
    RwReal gammaCorrection;
    void *fpSystem;
    RwReal zBufferNear;
    RwReal zBufferFar;
    void *fpRenderStateSet;
    void *fpRenderStateGet;
    void *fpIm2DRenderLine;
    void *fpIm2DRenderTriangle;
    void *fpIm2DRenderPrimitive;
    void *fpIm2DRenderIndexedPrimitive;
    void *fpIm3DRenderLine;
    void *fpIm3DRenderTriangle;
    void *fpIm3DRenderPrimitive;
    void *fpIm3DRenderIndexedPrimitive;
} RwDevice;
typedef struct RwMetrics RwMetrics;
typedef struct RwSubSystemInfo RwSubSystemInfo;

typedef enum RwEngineStatus
{
    rwENGINESTATUSIDLE = 0,
    rwENGINESTATUSINITED = 1,
    rwENGINESTATUSOPENED = 2,
    rwENGINESTATUSSTARTED = 3,
    rwENGINESTATUSFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwEngineStatus;

/* The initial engine registry at 0x006002A0 reserves 0x158 bytes before registered extensions. */
struct RwGlobals
{
    void *curCamera;
    void *curWorld;
    RwUInt16 renderFrame;
    RwUInt16 lightFrame;
    RwUInt16 pad[2];
    RwDevice dOpenDevice;
    RwStandardFunc stdFunc[rwSTANDARDNUMOFSTANDARD];
    RwLinkList dirtyFrameList;
    RwFileFunctions fileFuncs;
    RwStringFunctions stringFuncs;
    RwMemoryFunctions memoryFuncs;
    /* the free lists' allocator, which RwFreeListAlloc and RwFreeListFree go through (8251f4, 8251f8: skyfs's file
       allocation) */
    void *(*memoryAlloc)(RwFreeList *freelist, RwUInt32 hint);
    RwFreeList *(*memoryFree)(RwFreeList *freelist, void *pMem);
    RwMetrics *metrics;
    RwEngineStatus engineStatus;
    RwUInt32 resArenaInitSize;
};
/* the PS2 build's globals are a static struct (8250b0: RwTexDictionaryGtaStreamRead1's native texture read calls
   through 825160, stdFunc[rwSTANDARDNATIVETEXTUREREAD], directly), not the PC's allocated RwEngineInstance */
#ifdef __cplusplus
extern "C" {
#endif
extern RwBool _rwFileSystemOpen(void);
extern void _rwFileSystemClose(void);
extern RwFileFunctions *RwOsGetFileInterface(void);
#ifdef __cplusplus
}
#endif
/* RenderWare's RWGLOBALSIZE build: the instance is the array ourGlobals; the string vectors at 0xf0 (8251d0 is
   vecStrlen) and the memory functions at 0x134 (rwmalloc 8251e4) confirm the members before them */
extern RwUInt32 ourGlobals[];
#define RwEngineInstance ourGlobals
#define RWSRCGLOBAL(variable) (((RwGlobals *)RwEngineInstance)->variable)

#define RwMalloc(_s, _h) ((RWSRCGLOBAL(memoryFuncs).rwmalloc)((_s), (_h)))
#define RwFree(_p) ((RWSRCGLOBAL(memoryFuncs).rwfree)((_p)))
#define RwRealloc(_p, _s, _h) ((RWSRCGLOBAL(memoryFuncs).rwrealloc)((_p), (_s), (_h)))
#define RwCalloc(_n, _s, _h) ((RWSRCGLOBAL(memoryFuncs).rwcalloc)((_n), (_s), (_h)))

/* plugins */
typedef void *(*RwPluginObjectConstructor)(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
typedef void *(*RwPluginObjectCopy)(void *dstObject, const void *srcObject, RwInt32 offsetInObject,
                                    RwInt32 sizeInObject);
typedef void *(*RwPluginObjectDestructor)(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
typedef struct RwStream RwStream;
typedef RwStream *(*RwPluginDataChunkWriteCallBack)(RwStream *stream, RwInt32 binaryLength, const void *object,
                                                    RwInt32 offsetInObject, RwInt32 sizeInObject);
typedef RwStream *(*RwPluginDataChunkReadCallBack)(RwStream *stream, RwInt32 binaryLength, void *object,
                                                   RwInt32 offsetInObject, RwInt32 sizeInObject);
typedef RwInt32 (*RwPluginDataChunkGetSizeCallBack)(const void *object, RwInt32 offsetInObject,
                                                    RwInt32 sizeInObject);
typedef RwBool (*RwPluginDataChunkAlwaysCallBack)(void *object, RwInt32 offset, RwInt32 size);
typedef RwBool (*RwPluginDataChunkRightsCallBack)(void *object, RwInt32 offset, RwInt32 size, RwUInt32 extraData);
typedef struct RwPluginRegistry RwPluginRegistry;
typedef struct RwPluginRegEntry RwPluginRegEntry;

#define MAKECHUNKID(vendorID, chunkID) (((vendorID & 0xFFFFFF) << 8) | (chunkID & 0xFF))
#define rwVENDORID_CORE 0x000000L
#define rwVENDORID_CRITERIONTK 0x000001L
#define rwVENDORID_ROCKSTAR 0x0253F2L

/* streams */
typedef enum RwStreamType
{
    rwNASTREAM = 0,
    rwSTREAMFILE,
    rwSTREAMFILENAME,
    rwSTREAMMEMORY,
    rwSTREAMCUSTOM,
    rwSTREAMTYPEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwStreamType;
typedef enum RwStreamAccessType
{
    rwNASTREAMACCESS = 0,
    rwSTREAMREAD,
    rwSTREAMWRITE,
    rwSTREAMAPPEND,
    rwSTREAMACCESSTYPEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RwStreamAccessType;
typedef struct RwStreamMemory { RwUInt32 position; RwUInt32 nSize; RwUInt8 *memBlock; } RwStreamMemory;
typedef union RwStreamFile { void *fpFile; const void *constfpFile; } RwStreamFile;
typedef RwBool (*rwCustomStreamFnClose)(void *data);
typedef RwUInt32 (*rwCustomStreamFnRead)(void *data, void *buffer, RwUInt32 length);
typedef RwBool (*rwCustomStreamFnWrite)(void *data, const void *buffer, RwUInt32 length);
typedef RwBool (*rwCustomStreamFnSkip)(void *data, RwUInt32 offset);
typedef struct RwStreamCustom
{
    rwCustomStreamFnClose sfnclose;
    rwCustomStreamFnRead sfnread;
    rwCustomStreamFnWrite sfnwrite;
    rwCustomStreamFnSkip sfnskip;
    void *data;
} RwStreamCustom;
typedef union RwStreamUnion
{
    RwStreamMemory memory;
    RwStreamFile file;
    RwStreamCustom custom;
} RwStreamUnion;
struct RwStream
{
    RwStreamType type;
    RwStreamAccessType accessType;
    RwInt32 position;
    RwStreamUnion Type;
    RwBool rwOwned;
};
typedef struct RwMemory { RwUInt8 *start; RwUInt32 length; } RwMemory;
typedef struct RwChunkHeaderInfo
{
    RwUInt32 type;
    RwUInt32 length;
    RwUInt32 version;
    RwUInt32 buildNum;
    RwBool isComplex;
} RwChunkHeaderInfo;

enum RwCorePluginID
{
    rwID_NAOBJECT = 0x00,
    rwID_STRUCT = 0x01,
    rwID_STRING = 0x02,
    rwID_EXTENSION = 0x03,
    rwID_CAMERA = 0x05,
    rwID_TEXTURE = 0x06,
    rwID_MATERIAL = 0x07,
    rwID_MATLIST = 0x08,
    rwID_ATOMICSECT = 0x09,
    rwID_PLANESECT = 0x0A,
    rwID_WORLD = 0x0B,
    rwID_SPLINE = 0x0C,
    rwID_MATRIX = 0x0D,
    rwID_FRAMELIST = 0x0E,
    rwID_GEOMETRY = 0x0F,
    rwID_CLUMP = 0x10,
    rwID_LIGHT = 0x12,
    rwID_UNICODESTRING = 0x13,
    rwID_ATOMIC = 0x14,
    rwID_TEXTURENATIVE = 0x15,
    rwID_TEXDICTIONARY = 0x16,
    rwID_ANIMDATABASE = 0x17,
    rwID_IMAGE = 0x18,
    rwID_SKINANIMATION = 0x19,
    rwID_GEOMETRYLIST = 0x1A,
    rwID_ANIMANIMATION = 0x1B,
    rwID_HANIMANIMATION = 0x1B,
    rwID_TEAM = 0x1C,
    rwID_CROWD = 0x1D,
    rwID_DMORPHANIMATION = 0x1E,
    rwID_RIGHTTORENDER = 0x1f,
    rwID_MTEFFECTNATIVE = 0x20,
    rwID_MTEFFECTDICT = 0x21,
    rwID_TEAMDICTIONARY = 0x22,
    rwID_PITEXDICTIONARY = 0x23,
    rwID_TOC = 0x24,
    rwID_PRTSTDGLOBALDATA = 0x25,
    rwID_ALTPIPE = 0x26,
    rwID_PIPEDS = 0x27,
    rwID_PATCHMESH = 0x28,
    rwID_CHUNKGROUPSTART = 0x29,
    rwID_CHUNKGROUPEND = 0x2A,
    rwID_UVANIMDICT = 0x2B,
    rwID_COLLTREE = 0x2C,
    rwID_ENVIRONMENT = 0x2D,
    rwID_COREPLUGINIDMAX = 0x2E,
    rwCOREPLUGINIDFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};

#ifdef __cplusplus
extern "C" {
#endif
extern RwUInt32 RwStreamRead(RwStream *stream, void *buffer, RwUInt32 length);
extern RwStream *RwStreamWrite(RwStream *stream, const void *buffer, RwUInt32 length);
extern RwStream *RwStreamSkip(RwStream *stream, RwUInt32 offset);
extern void RwStreamSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RwStream *RwStreamOpen(RwStreamType type, RwStreamAccessType accessType, const void *pData);
extern RwBool RwStreamClose(RwStream *stream, void *pData);
extern RwBool RwStreamFindChunk(RwStream *stream, RwUInt32 type, RwUInt32 *lengthOut, RwUInt32 *versionOut);
extern RwBool _rwStreamReadChunkHeader(RwStream *stream, RwUInt32 *type, RwUInt32 *length, RwUInt32 *version,
                                       RwUInt32 *buildNum);
extern RwStream *RwStreamReadChunkHeaderInfo(RwStream *stream, RwChunkHeaderInfo *chunkHeaderInfo);
extern RwStream *RwStreamReadReal(RwStream *stream, RwReal *reals, RwUInt32 numBytes);
extern RwStream *RwStreamReadInt32(RwStream *stream, RwInt32 *ints, RwUInt32 numBytes);
extern RwStream *RwStreamReadInt16(RwStream *stream, RwInt16 *ints, RwUInt32 numBytes);
extern RwStream *RwStreamWriteReal(RwStream *stream, const RwReal *reals, RwUInt32 numBytes);
extern RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *ints, RwUInt32 numBytes);

/* errors */
typedef struct RwError { RwInt32 pluginID; RwInt32 errorCode; } RwError;
extern void *_rwErrorOpen(void *instance, RwInt32 offset, RwInt32 size);
extern void *_rwErrorClose(void *instance, RwInt32 offset, RwInt32 size);
extern RwError *RwErrorGet(RwError *code);
extern RwError *RwErrorSet(RwError *code);

/* matrices and vectors */
typedef struct RwMatrixTolerance RwMatrixTolerance;
struct RwMatrixTolerance
{
    RwReal Normal;
    RwReal Orthogonal;
    RwReal Identity;
};

extern RwMatrix *RwMatrixOptimize(RwMatrix *matrix, const RwMatrixTolerance *tolerance);
extern RwMatrix *RwMatrixInvert(RwMatrix *matrixOut, const RwMatrix *matrixIn);
extern RwMatrix *RwMatrixScale(RwMatrix *matrix, const RwV3d *scale, RwOpCombineType combineOp);
extern RwMatrix *RwMatrixTranslate(RwMatrix *matrix, const RwV3d *translation, RwOpCombineType combineOp);
extern RwBool RwEngineGetMatrixTolerances(RwMatrixTolerance *const tolerance);
extern RwBool RwEngineSetMatrixTolerances(const RwMatrixTolerance *const tolerance);
extern void RwMatrixSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
extern RwBool RwMatrixDestroy(RwMatrix *mpMat);
extern RwMatrix *RwMatrixCreate(void);
extern RwMatrix *RwMatrixMultiply(RwMatrix *matrixOut, const RwMatrix *MatrixIn1, const RwMatrix *matrixIn2);
extern RwMatrix *RwMatrixTransform(RwMatrix *matrix, const RwMatrix *transform, RwOpCombineType combineOp);
extern RwMatrix *RwMatrixOrthoNormalize(RwMatrix *matrixOut, const RwMatrix *matrixIn);
extern RwMatrix *RwMatrixRotate(RwMatrix *matrix, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp);
extern const RwMatrix *RwMatrixQueryRotate(const RwMatrix *matrix, RwV3d *axis, RwReal *angle, RwV3d *center);
extern RwMatrix *RwMatrixUpdate(RwMatrix *matrix);
extern RwReal _rwMatrixDeterminant(const RwMatrix *matrix);
extern RwReal _rwMatrixNormalError(const RwMatrix *matrix);
extern RwReal _rwMatrixOrthogonalError(const RwMatrix *matrix);
extern RwReal _rwMatrixIdentityError(const RwMatrix *matrix);
extern RwReal RwV3dNormalize(RwV3d *out, const RwV3d *in);
extern RwReal RwV3dLength(const RwV3d *in);
extern RwReal RwV2dLength(const RwV2d *in);
extern RwReal RwV2dNormalize(RwV2d *out, const RwV2d *in);
extern RwV3d *RwV3dTransformPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix);
extern RwV3d *RwV3dTransformPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints,
                                   const RwMatrix *matrix);
extern RwV3d *RwV3dTransformVector(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix);
extern RwV3d *RwV3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numPoints,
                                    const RwMatrix *matrix);
extern RwReal _rwV3dNormalize(RwV3d *out, const RwV3d *in);
#ifdef __cplusplus
}
#endif

#define RwMatrixGetRight(m) (&(m)->right)
#define RwMatrixGetUp(m) (&(m)->up)
#define RwMatrixGetAt(m) (&(m)->at)
#define RwMatrixGetPos(m) (&(m)->pos)
#define rwMatrixGetFlags(m) ((m)->flags)
#define rwMatrixSetFlags(m, flagsbit) ((m)->flags = (flagsbit))
#define rwMatrixTestFlags(m, flag) ((m)->flags & (RwInt32)(flag))
#define RwMatrixCopy(dst, src) (*(dst) = *(src))
// a plugin's data in an object: _offset bytes into it
#define RWPLUGINOFFSET(_type, _base, _offset) ((_type *)((RwUInt8 *)(_base) + (_offset)))
#define RWPLUGINOFFSETCONST(_type, _base, _offset) ((const _type *)((const RwUInt8 *)(_base) + (_offset)))
// RenderWare's form (rwplcore.h): the diagonal, then the zeros, in this order
#define RwMatrixSetIdentityMacro(m) \
    MACRO_START \
    { \
        (m)->right.x = (m)->up.y = (m)->at.z = (RwReal)((1.0)); \
        (m)->right.y = (m)->right.z = (m)->up.x = (RwReal)((0.0)); \
        (m)->up.z = (m)->at.x = (m)->at.y = (RwReal)((0.0)); \
        (m)->pos.x = (m)->pos.y = (m)->pos.z = (RwReal)((0.0)); \
        rwMatrixSetFlags((m), rwMatrixGetFlags(m) | (rwMATRIXINTERNALIDENTITY | rwMATRIXTYPEORTHONORMAL)); \
    } \
    MACRO_STOP
#define RwMatrixSetIdentity(m) RwMatrixSetIdentityMacro(m)
/* RenderWare 3.6's matrix initialiser (bamatrix.h): the flags only */
#define rwMatrixInitialize(m, t) \
    MACRO_START \
    { \
        rwMatrixSetFlags((m), (t)); \
    } \
    MACRO_STOP

/* RenderWare 3.6's vector macros: statements, but for the dot product and assignment */
#define RwV3dAdd(o, a, b) \
    MACRO_START \
    { \
        (o)->x = (((a)->x) + ((b)->x)); \
        (o)->y = (((a)->y) + ((b)->y)); \
        (o)->z = (((a)->z) + ((b)->z)); \
    } \
    MACRO_STOP
#define RwV3dSub(o, a, b) \
    MACRO_START \
    { \
        (o)->x = (((a)->x) - ((b)->x)); \
        (o)->y = (((a)->y) - ((b)->y)); \
        (o)->z = (((a)->z) - ((b)->z)); \
    } \
    MACRO_STOP
#define RwV3dScale(o, a, s) \
    MACRO_START \
    { \
        (o)->x = (((a)->x) * ((s))); \
        (o)->y = (((a)->y) * ((s))); \
        (o)->z = (((a)->z) * ((s))); \
    } \
    MACRO_STOP
#define RwV3dIncrementScaled(o, a, s) \
    MACRO_START \
    { \
        (o)->x += (((a)->x) * ((s))); \
        (o)->y += (((a)->y) * ((s))); \
        (o)->z += (((a)->z) * ((s))); \
    } \
    MACRO_STOP
/* RenderWare 3.6's sine for an angle in [-pi, pi]: a polynomial, its coefficients as the PS2's .sdata has them
   (0x6633cc-0x6633e0, read by CTaskUtilityLineUpPedWithCar::ProcessPed's inlined slerps at 0x443c7c) */
#define _RW_S1 ((RwReal)-0.16666667f)
#define _RW_S2 ((RwReal)0.008333334f)
#define _RW_S3 ((RwReal)-0.0001984127f)
#define _RW_S4 ((RwReal)2.7557314e-06f)
#define _RW_S5 ((RwReal)-2.505076e-08f)
#define _RW_S6 ((RwReal)1.589691e-10f)
#define RwSinMinusPiToPiMacro(result, x) \
    MACRO_START \
    { \
        const RwReal z = (x) * (x); \
        const RwReal v = z * (x); \
        const RwReal r = (_RW_S2 + z * (_RW_S3 + z * (_RW_S4 + z * (_RW_S5 + z * _RW_S6)))); \
        (result) = (x) + v * (_RW_S1 + z * r); \
    } \
    MACRO_STOP
/* RenderWare's trigonometry, the float functions on the PS2 (rtquat.c's RtQuatRotate calls sinf and cosf, 0x3974b0) */
#define RwSin(_x) sinf(_x)
#define RwCos(_x) cosf(_x)
#define RwATan2(_x, _y) atan2f(_x, _y)

/* RenderWare's square root, a statement macro: its do-while is a scheduling barrier ee-gcc keeps around the sqrt.s
   (RpHAnimKeyFrameInterpolate's at 0x39c128 and 0x39c15c stay where the source has them). The sqrt.s is an asm
   statement: RwMatrixRotate (0x3354b8) keeps combineOp's copy in its prologue and fills the axis test's delay slot
   from the else arm, which ee-gcc's delay-slot filler only does when the root comes from an asm (with -ffast-math's
   sqrtf it moves the copy into the slot); no other unit's matches change with it */
#define rwSqrtMacro(_root, _input) \
    MACRO_START \
    { \
        RwReal _rwSqrtResult; \
        __asm__("sqrt.s %0, %1" : "=f"(_rwSqrtResult) : "f"(_input)); \
        *(_root) = _rwSqrtResult; \
    } \
    MACRO_STOP

/* RenderWare's reciprocal square root, a statement macro over rwSqrtMacro: a root of 0 is returned as it is, which
   the game's matrix code tests (MatrixOrthoNormalize's axes, 0x333bc0) */
#define rwInvSqrtMacro(_recip, _input) \
    MACRO_START \
    { \
        RwReal _rwInvSqrtRoot; \
        rwSqrtMacro(&_rwInvSqrtRoot, _input); \
        if (_rwInvSqrtRoot > (RwReal)0) \
            *(_recip) = ((RwReal)1) / _rwInvSqrtRoot; \
        else \
            *(_recip) = _rwInvSqrtRoot; \
    } \
    MACRO_STOP
#define _rwV3dNormalizeMacro(_result, _out, _in) \
    MACRO_START \
    { \
        RwReal length2 = RwV3dDotProduct((_in), (_in)); \
        rwInvSqrtMacro(&(_result), length2); \
        RwV3dScale(_out, _in, _result); \
    } \
    MACRO_STOP

/* fdlibm's GET_FLOAT_WORD and SET_FLOAT_WORD (math_private.h), statement macros too, through RenderWare's
   RwSplitBits (names invented) */
#define _rwIEEEGetFloatWord(_i, _d) \
    MACRO_START \
    { \
        RwSplitBits gf_u; \
        gf_u.nReal = (_d); \
        (_i) = gf_u.nInt; \
    } \
    MACRO_STOP
#define _rwIEEESetFloatWord(_d, _i) \
    MACRO_START \
    { \
        RwSplitBits sf_u; \
        sf_u.nInt = (_i); \
        (_d) = sf_u.nReal; \
    } \
    MACRO_STOP

/* RenderWare 3.6's arc cosine: fdlibm's e_acosf.c as a statement macro, |x| >= 1 giving 0 or pi (no NaN case); the
   constants are fdlibm's, pi + 2 * pio2_lo and pio2_hi + pio2_lo folded (the PS2's .sdata has them at
   0x6632c0-0x6632f8, read by RpHAnimKeyFrameInterpolate at 0x39be88) */
#define _RW_pi ((RwReal)3.1415925026e+00)
#define _RW_pio2_hi ((RwReal)1.5707962513e+00)
#define _RW_pio2_lo ((RwReal)7.5497894159e-08)
#define _RW_pS0 ((RwReal)1.6666667163e-01)
#define _RW_pS1 ((RwReal)-3.2556581497e-01)
#define _RW_pS2 ((RwReal)2.0121252537e-01)
#define _RW_pS3 ((RwReal)-4.0055535734e-02)
#define _RW_pS4 ((RwReal)7.9153501429e-04)
#define _RW_pS5 ((RwReal)3.4793309169e-05)
#define _RW_qS1 ((RwReal)-2.4033949375e+00)
#define _RW_qS2 ((RwReal)2.0209457874e+00)
#define _RW_qS3 ((RwReal)-6.8828397989e-01)
#define _RW_qS4 ((RwReal)7.7038154006e-02)
#define RwIEEEACosfMacro(result, x) \
    MACRO_START \
    { \
        RwReal z, p, q, r, w, s, c, df; \
        RwInt32 hx, ix; \
        _rwIEEEGetFloatWord(hx, (x)); \
        ix = hx & 0x7fffffff; \
        if (ix >= 0x3f800000) \
        { \
            if (hx > 0) \
                (result) = (RwReal)0; \
            else \
                (result) = _RW_pi + ((RwReal)2) * _RW_pio2_lo; \
        } \
        else if (ix < 0x3f000000) \
        { \
            if (ix <= 0x23000000) \
                (result) = _RW_pio2_hi + _RW_pio2_lo; \
            else \
            { \
                z = (x) * (x); \
                p = z * (_RW_pS0 + z * (_RW_pS1 + z * (_RW_pS2 + z * (_RW_pS3 + z * (_RW_pS4 + z * _RW_pS5))))); \
                q = ((RwReal)1) + z * (_RW_qS1 + z * (_RW_qS2 + z * (_RW_qS3 + z * _RW_qS4))); \
                r = p / q; \
                (result) = _RW_pio2_hi - ((x) - (_RW_pio2_lo - (x) * r)); \
            } \
        } \
        else if (hx < 0) \
        { \
            z = (((RwReal)1) + (x)) * ((RwReal)0.5); \
            p = z * (_RW_pS0 + z * (_RW_pS1 + z * (_RW_pS2 + z * (_RW_pS3 + z * (_RW_pS4 + z * _RW_pS5))))); \
            q = ((RwReal)1) + z * (_RW_qS1 + z * (_RW_qS2 + z * (_RW_qS3 + z * _RW_qS4))); \
            rwSqrtMacro(&s, z); \
            r = p / q; \
            w = r * s - _RW_pio2_lo; \
            (result) = _RW_pi - ((RwReal)2) * (s + w); \
        } \
        else \
        { \
            RwInt32 idf; \
            z = (((RwReal)1) - (x)) * ((RwReal)0.5); \
            rwSqrtMacro(&s, z); \
            df = s; \
            _rwIEEEGetFloatWord(idf, df); \
            _rwIEEESetFloatWord(df, idf & 0xfffff000); \
            c = (z - df * df) / (s + df); \
            p = z * (_RW_pS0 + z * (_RW_pS1 + z * (_RW_pS2 + z * (_RW_pS3 + z * (_RW_pS4 + z * _RW_pS5))))); \
            q = ((RwReal)1) + z * (_RW_qS1 + z * (_RW_qS2 + z * (_RW_qS3 + z * _RW_qS4))); \
            r = p / q; \
            w = r * s + c; \
            (result) = ((RwReal)2) * (df + w); \
        } \
    } \
    MACRO_STOP
#define RwV3dNegate(o, a) \
    MACRO_START \
    { \
        (o)->x = -(a)->x; \
        (o)->y = -(a)->y; \
        (o)->z = -(a)->z; \
    } \
    MACRO_STOP
#define RwV3dDotProduct(a, b) ((a)->x * (b)->x + (a)->y * (b)->y + (a)->z * (b)->z)
#define RwV3dCrossProduct(o, a, b) \
    MACRO_START \
    { \
        (o)->x = (((a)->y) * ((b)->z)) - (((a)->z) * ((b)->y)); \
        (o)->y = (((a)->z) * ((b)->x)) - (((a)->x) * ((b)->z)); \
        (o)->z = (((a)->x) * ((b)->y)) - (((a)->y) * ((b)->x)); \
    } \
    MACRO_STOP
#define RwV3dAssign(o, a) (*(o) = *(a))
#define RwV2dAssign(o, a) (*(o) = *(a))
#define RwV2dAdd(o, a, b) \
    MACRO_START \
    { \
        (o)->x = (((a)->x) + ((b)->x)); \
        (o)->y = (((a)->y) + ((b)->y)); \
    } \
    MACRO_STOP
#define RwV2dSub(o, a, b) \
    MACRO_START \
    { \
        (o)->x = (((a)->x) - ((b)->x)); \
        (o)->y = (((a)->y) - ((b)->y)); \
    } \
    MACRO_STOP
#define RwV2dScale(o, a, s) \
    MACRO_START \
    { \
        (o)->x = (((a)->x) * ((s))); \
        (o)->y = (((a)->y) * ((s))); \
    } \
    MACRO_STOP
#define RwV2dDotProduct(a, b) ((a)->x * (b)->x + (a)->y * (b)->y)

#endif
