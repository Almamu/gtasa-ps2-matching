#include "plcore/badevice.h"
#include "plcore/bamemory.h"
#include "plcore/batkreg.h"
#include "bacamera.h"
#include "baframe.h"
#include "baimage.h"
#include "baraster.h"
#include "batextur.h"
#include "pipe/p2/baim3d.h"
#include "pipe/p2/bapipe.h"
#include "pipe/p2/pipelineglobals.h"
#include "plcore/bacolor.h"
#include "plcore/baerr.h"
#include "plcore/bamatrix.h"
#include "plcore/baresour.h"
#include "plcore/bastream.h"
#include "plcore/bavector.h"
#include "plcore/rwgrp.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/badevice.c#2 $";

/* The core's build stamp, after rcsid with these bytes: the SDK built it from __DATE__ and __TIME__ (the PC SDK's
   badevice.c has its own), whose values the exe has here */
static const RwChar _rwBuildDateTime[] = "\nCore built at Sep  4 2003 06:47:49\n";

/* the engine instance of RenderWare's RWGLOBALSIZE build (rwplcore.h): RwGlobals and the plugins' globals after it,
   16 KB (0x8250B0, up to frameFreeList at 0x8290B0) */
RwUInt32 ourGlobals[16384 / sizeof(RwUInt32)];

/* the engine's plugin registry: RwGlobals' size, growing up to ourGlobals' (0x6002A0) */
RwPluginRegistry engineTKList = { sizeof(RwGlobals), sizeof(RwGlobals), sizeof(ourGlobals), 0, NULL, NULL };

/* Each byte's highest set bit, plus one (RWBYTEFINDMSB): the SDK object's .data after engineTKList (0x6002B8) */
RwInt8 _rwMsbBit[256] = {
    0, 1, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8};
RwUInt32 engineInstancesOpened = 0;
extern RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 pluginID);
extern void _rwFileSystemClose(void);
extern RwBool _rwFileSystemOpen(void);
extern RwBool _rwStringOpen(void);
extern void _rwStringClose(void);
extern RwBool _rwDeviceRegisterPlugin(void);
extern RwBool RwImageSetGamma(RwReal gamma);
extern void *_rwFreeListAllocReal(RwFreeList *freeList, RwUInt32 hint);
extern RwFreeList *_rwFreeListFreeReal(RwFreeList *freeList, void *entry);

extern RwDevice *_rwDeviceGetHandle(void);

typedef RwBool (*RwDeviceSystemFn)(RwInt32 request, void *out, void *inOut, RwInt32 numIn);
enum
{
    rwDEVICESYSTEMOPEN = 0,
    rwDEVICESYSTEMCLOSE = 1,
    rwDEVICESYSTEMSTART = 2,
    rwDEVICESYSTEMSTOP = 3,
    rwDEVICESYSTEMREGISTER = 4,
    rwDEVICESYSTEMGETNUMMODES = 5,
    rwDEVICESYSTEMGETMODEINFO = 6,
    rwDEVICESYSTEMUSEMODE = 7,
    rwDEVICESYSTEMFOCUS = 8,
    rwDEVICESYSTEMGETMODE = 10,
    rwDEVICESYSTEMSTANDARDS = 11,
    rwDEVICESYSTEMGETTEXMEMSIZE = 12,
    rwDEVICESYSTEMGETNUMSUBSYSTEMS = 13,
    rwDEVICESYSTEMGETSUBSYSTEMINFO = 14,
    rwDEVICESYSTEMGETCURRENTSUBSYSTEM = 15,
    rwDEVICESYSTEMSETSUBSYSTEM = 16,
    rwDEVICESYSTEMFINALIZESTART = 17,
    rwDEVICESYSTEMINITIATESTOP = 18,
    rwDEVICESYSTEMGETMAXTEXTURESIZE = 19,
    rwID_COREPLUGIN = 1,
    E_RW_BADENGINESTATE = 0x80000001,
    E_RW_NOMEM = 0x80000013,
    E_RW_NULLP = 0x80000016,
    E_RW_SYSTEMREQUEST = 0x18,
    rwENGINEINITNOFREELISTS = 1,
    rwLIBRARYCURRENTVERSION = 0x36003
};

#define SetDeviceSystemError(request) \
    do \
    { \
        RegistryError error; \
        error.pluginID = rwID_COREPLUGIN; \
        error.errorCode = _rwerror(E_RW_SYSTEMREQUEST, (request)); \
        RwErrorSet(&error); \
    } while (0)

#define SetEngineError(code) \
    do \
    { \
        RegistryError error; \
        error.pluginID = rwID_COREPLUGIN; \
        error.errorCode = _rwerror code; \
        RwErrorSet(&error); \
    } while (0)

static const RwChar singleSubSystemName[] = "Only rendering sub system";

enum
{
    rwID_ERRORMODULE = 0x40f,
    rwID_VECTORMODULE = 0x401,
    rwID_COLORMODULE = 0x40d,
    rwID_MATRIXMODULE = 0x402,
    rwID_FRAMEMODULE = 0x403,
    rwID_STREAMMODULE = 0x404,
    rwID_CAMERAMODULE = 0x405,
    rwID_IMAGEMODULE = 0x406,
    rwID_RASTERMODULE = 0x407,
    rwID_TEXTUREMODULE = 0x408,
    rwID_PIPEMODULE = 0x409,
    rwID_CHUNKGROUPMODULE = 0x412,
    rwID_IMMEDIATEMODULE = 0x40a,
    rwID_RESOURCESMODULE = 0x40b
};

/* the first function at 0x33e0d8, ahead of the API, and too big to inline: RwEngineInit calls it (0x33ea7c), and its
   registrations call RwEngineRegisterPlugin, defined below (invented name) */
static RwBool CorePluginAttach(void)
{
    RwInt32 state = 0;

    state |= RwEngineRegisterPlugin(sizeof(rwErrorGlobals), rwID_ERRORMODULE, _rwErrorOpen, _rwErrorClose);
    state |= RwEngineRegisterPlugin(sizeof(rwVectorGlobals), rwID_VECTORMODULE, _rwVectorOpen, _rwVectorClose);
    state |= RwEngineRegisterPlugin(0, rwID_COLORMODULE, _rwColorOpen, _rwColorClose);
    state |= RwEngineRegisterPlugin(sizeof(rwMatrixGlobals), rwID_MATRIXMODULE, _rwMatrixOpen, _rwMatrixClose);
    state |= RwEngineRegisterPlugin(sizeof(rwFrameGlobals), rwID_FRAMEMODULE, _rwFrameOpen, _rwFrameClose);
    state |=
        RwEngineRegisterPlugin(sizeof(rwStreamGlobals), rwID_STREAMMODULE, _rwStreamModuleOpen, _rwStreamModuleClose);
    state |= RwEngineRegisterPlugin(sizeof(rwCameraGlobals), rwID_CAMERAMODULE, _rwCameraOpen, _rwCameraClose);
    state |= RwEngineRegisterPlugin(sizeof(rwImageGlobals), rwID_IMAGEMODULE, _rwImageOpen, _rwImageClose);
    state |= RwEngineRegisterPlugin(sizeof(rwRasterGlobals), rwID_RASTERMODULE, _rwRasterOpen, _rwRasterClose);
    state |= RwEngineRegisterPlugin(sizeof(rwTextureGlobals), rwID_TEXTUREMODULE, _rwTextureOpen, _rwTextureClose);
    state |=
        RwEngineRegisterPlugin(sizeof(RxPipelineGlobals), rwID_PIPEMODULE, _rwRenderPipelineOpen, _rwRenderPipelineClose);
    state |= RwEngineRegisterPlugin(sizeof(RwFreeList *), rwID_CHUNKGROUPMODULE, _rwChunkGroupOpen, _rwChunkGroupClose);
    state |= _rwPipeAttach();
    state |= RwEngineRegisterPlugin(sizeof(rwImmediGlobals), rwID_IMMEDIATEMODULE, _rwIm3DOpen, _rwIm3DClose);
    state |=
        RwEngineRegisterPlugin(sizeof(rwResourcesGlobals), rwID_RESOURCESMODULE, _rwResourcesOpen, _rwResourcesClose);

    /* each registration returns its offset, or -1 on failure: OR-ing them leaves the sign bit set if any failed */
    if (state > -1)
    {
        return TRUE;
    }

    return FALSE;
}

/* inlined into RwEngineOpen: the PS2's globals are static (ourGlobals), so unlike the PC's it allocates no
   RwEngineInstance. Its requests are calls (0x33e8b4), not _rwDeviceSystemRequest's inline copy: it comes before
   that function's definition below (RwEngineOpen, which comes after, takes its saved body as it is) */
static inline RwBool EngineOpen(RwDevice *device, RwEngineOpenParams *initParams)
{
    /* TODO(#1427): RwEngineOpen's frame (0x33e848) has one more RwError slot than its two error sites, below theirs
       (they're at sp+0x10 and sp+0x20): an error site the compiler drops. The PC's EngineOpen fails here when it
       can't allocate RwEngineInstance, which the PS2's static globals can't: this never-taken check, its RwError set
       by hand (the do-while of SetEngineError leaves a loop note that aligns a later label), gives that slot */
    if (sizeof(RwGlobals) == 0)
    {
        RegistryError error;

        error.pluginID = rwID_COREPLUGIN;
        error.errorCode = _rwerror(E_RW_NOMEM, engineTKList.sizeOfStruct);
        RwErrorSet(&error);

        return FALSE;
    }

    _rwDeviceSystemRequest(device, rwDEVICESYSTEMREGISTER, &RWSRCGLOBAL(dOpenDevice), &RWSRCGLOBAL(memoryFuncs), 0);

    if (_rwDeviceSystemRequest(device, rwDEVICESYSTEMOPEN, NULL, initParams, 0))
    {
        _rwDeviceSystemRequest(device, rwDEVICESYSTEMSTANDARDS, RWSRCGLOBAL(stdFunc), NULL,
                               sizeof(RWSRCGLOBAL(stdFunc)) / sizeof(RwStandardFunc));

        engineInstancesOpened++;

        return TRUE;
    }

    return FALSE;
}

inline RwBool _rwDeviceSystemRequest(RwDevice *device, RwInt32 requestID, void *pOut, void *pInOut, RwInt32 numIn)
{
    RwBool result;

    result = ((RwDeviceSystemFn)device->fpSystem)(requestID, pOut, pInOut, numIn);
    if (!result)
    {
        /* requests the device doesn't handle: the defaults for a device with a single sub system */
        switch (requestID)
        {
        case rwDEVICESYSTEMGETNUMSUBSYSTEMS:
            *(RwInt32 *)pOut = 1;
            result = TRUE;
            break;

        case rwDEVICESYSTEMGETSUBSYSTEMINFO:
            result = (numIn == 0);
            if (result)
            {
                rwstrcpy((RwChar *)pOut, singleSubSystemName);
            }
            break;

        case rwDEVICESYSTEMGETCURRENTSUBSYSTEM:
            *(RwInt32 *)pOut = 0;
            /* Fall through. */
        case rwDEVICESYSTEMFINALIZESTART:
        case rwDEVICESYSTEMINITIATESTOP:
            result = TRUE;
            break;

        case rwDEVICESYSTEMSETSUBSYSTEM:
            result = (numIn == 0);
            break;

        default:
            break;
        }

        if (!result)
        {
            SetDeviceSystemError(requestID);
        }
    }

    return result;
}

RwUInt32 _rwGetNumEngineInstances(void)
{
    return engineInstancesOpened;
}

RwSubSystemInfo *RwEngineGetSubSystemInfo(RwSubSystemInfo *subSystemInfo, RwInt32 subSystemIndex)
{
    if (!_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETSUBSYSTEMINFO, subSystemInfo, NULL,
                                subSystemIndex))
    {
        subSystemInfo = NULL;
    }

    return subSystemInfo;
}

RwInt32 RwEngineGetNumSubSystems(void)
{
    RwInt32 numSubSystems = 1;

    _rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETNUMSUBSYSTEMS, &numSubSystems, NULL, 0);

    return numSubSystems;
}

RwInt32 RwEngineGetCurrentSubSystem(void)
{
    RwInt32 subSystemNumber;

    if (_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETCURRENTSUBSYSTEM, &subSystemNumber, NULL,
                                0))
    {
        return subSystemNumber;
    }

    return -1;
}

RwInt32 RwEngineGetNumVideoModes(void)
{
    RwInt32 numModes;

    if (_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETNUMMODES, &numModes, NULL, 0))
    {
        return numModes;
    }

    return -1;
}

RwInt32 RwEngineGetCurrentVideoMode(void)
{
    RwInt32 curMode;

    if (_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETMODE, &curMode, NULL, 0))
    {
        return curMode;
    }

    return -1;
}

/* the setters name the device, as RwEngineStop and RwEngineStart do: that's what puts RwEngineSetVideoMode and
   RwEngineSetFocus over ee-gcc's inlining limit, written where they're defined, as the original has them, while
   RwEngineSetSubSystem stays just under it and is held back */
RwBool RwEngineSetVideoMode(RwInt32 modeIndex)
{
    RwDevice *const device = &RWSRCGLOBAL(dOpenDevice);

    if (!_rwDeviceSystemRequest(device, rwDEVICESYSTEMUSEMODE, NULL, NULL, modeIndex))
    {
        return FALSE;
    }

    return TRUE;
}

RwInt32 RwEngineGetTextureMemorySize(void)
{
    RwInt32 texMem;

    if (_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETTEXMEMSIZE, &texMem, NULL, 0))
    {
        return texMem;
    }

    return -1;
}

RwInt32 RwEngineGetMaxTextureSize(void)
{
    RwInt32 maxTexSize;

    if (_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETMAXTEXTURESIZE, &maxTexSize, NULL, 0))
    {
        return maxTexSize;
    }

    return -1;
}

RwBool RwEngineSetSubSystem(RwInt32 subSystemIndex)
{
    RwDevice *const device = &RWSRCGLOBAL(dOpenDevice);

    if (!_rwDeviceSystemRequest(device, rwDEVICESYSTEMSETSUBSYSTEM, NULL, NULL, subSystemIndex))
    {
        return FALSE;
    }

    return TRUE;
}

RwBool RwEngineSetFocus(RwBool enable)
{
    RwDevice *const device = &RWSRCGLOBAL(dOpenDevice);

    if (!_rwDeviceSystemRequest(device, rwDEVICESYSTEMFOCUS, NULL, NULL, enable))
    {
        return FALSE;
    }

    return TRUE;
}

RwVideoMode *RwEngineGetVideoModeInfo(RwVideoMode *modeinfo, RwInt32 modeIndex)
{
    if (!_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETMODEINFO, modeinfo, NULL, modeIndex))
    {
        modeinfo = NULL;
    }

    return modeinfo;
}

RwUInt32 RwEngineGetVersion(void)
{
    return rwLIBRARYCURRENTVERSION;
}

RwInt32 RwEngineRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor initCB,
                               RwPluginObjectDestructor termCB)
{
    return _rwPluginRegistryAddPlugin(&engineTKList, size, pluginID, initCB, termCB, NULL);
}

RwInt32 RwEngineGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&engineTKList, pluginID);
}

RwMetrics *RwEngineGetMetrics(void)
{
    return RWSRCGLOBAL(metrics);
}

RwBool RwEngineStop(void)
{
    RwBool result;
    RwDevice *const device = &RWSRCGLOBAL(dOpenDevice);

    _rwDeviceSystemRequest(device, rwDEVICESYSTEMINITIATESTOP, NULL, NULL, 0);

    _rwPluginRegistryDeInitObject(&engineTKList, RwEngineInstance);

    result = _rwDeviceSystemRequest(device, rwDEVICESYSTEMSTOP, NULL, NULL, 0);
    if (result)
    {
        RWSRCGLOBAL(engineStatus) = rwENGINESTATUSOPENED;
    }

    return result;
}

RwBool RwEngineStart(void)
{
    RwDevice *const device = &RWSRCGLOBAL(dOpenDevice);

    if (_rwDeviceSystemRequest(device, rwDEVICESYSTEMSTART, NULL, NULL, 0))
    {
        if (_rwPluginRegistryInitObject(&engineTKList, RwEngineInstance))
        {
            RwImageSetGamma(RWSRCGLOBAL(dOpenDevice).gammaCorrection);

            _rwDeviceSystemRequest(device, rwDEVICESYSTEMFINALIZESTART, NULL, NULL, 0);

            RWSRCGLOBAL(engineStatus) = rwENGINESTATUSSTARTED;

            return TRUE;
        }

        _rwDeviceSystemRequest(device, rwDEVICESYSTEMSTOP, NULL, NULL, 0);
    }

    return FALSE;
}

RwBool RwEngineClose(void)
{
    RwBool result = FALSE;
    RwDevice *target = &RWSRCGLOBAL(dOpenDevice);

    result = _rwDeviceSystemRequest(target, rwDEVICESYSTEMCLOSE, NULL, NULL, 0);
    if (result)
    {
        engineInstancesOpened--;
        RWSRCGLOBAL(engineStatus) = rwENGINESTATUSINITED;
    }

    return result;
}

RwBool RwEngineOpen(RwEngineOpenParams *initParams)
{
    RwBool result = FALSE;

    result = (RWSRCGLOBAL(engineStatus) == rwENGINESTATUSINITED);
    if (result)
    {
        result = (initParams != NULL);
        if (result)
        {
            RwDevice *const device = _rwDeviceGetHandle();

            result = (NULL != device);
            if (result)
            {
                result = EngineOpen(device, initParams);
                if (result)
                {
                    RWSRCGLOBAL(engineStatus) = rwENGINESTATUSOPENED;
                }
            }
        }
        else
        {
            SetEngineError((E_RW_NULLP));
        }
    }
    else
    {
        SetEngineError((E_RW_BADENGINESTATE));
    }

    return result;
}

RwBool RwEngineTerm(void)
{
    RwBool result = (engineInstancesOpened == 0);

    if (result)
    {
        _rwPluginRegistryClose();
        _rwFileSystemClose();
        _rwMemoryClose();

        RWSRCGLOBAL(engineStatus) = rwENGINESTATUSIDLE;
    }

    return result;
}

static void *MallocWrapper(RwFreeList *fl, RwUInt32 hint)
{
    return RwMalloc(fl->entrySize, hint);
}

static RwFreeList *FreeWrapper(RwFreeList *fl, void *pData)
{
    RwFree(pData);

    return fl;
}

RwBool RwEngineInit(const RwMemoryFunctions *memFuncs, RwUInt32 initFlags, RwUInt32 resArenaSize)
{
    RwBool result = FALSE;

    if (initFlags & rwENGINEINITNOFREELISTS)
    {
        RWSRCGLOBAL(memoryAlloc) = MallocWrapper;
        RWSRCGLOBAL(memoryFree) = FreeWrapper;
        _rwFreeListEnable(FALSE);
    }
    else
    {
        RWSRCGLOBAL(memoryAlloc) = _rwFreeListAllocReal;
        RWSRCGLOBAL(memoryFree) = _rwFreeListFreeReal;
        _rwFreeListEnable(TRUE);
    }

    RWSRCGLOBAL(resArenaInitSize) = resArenaSize;

    if (RWSRCGLOBAL(engineStatus) == rwENGINESTATUSIDLE)
    {
        /* open each module in turn; on a failure, close the ones already opened, in reverse order */
        result = _rwStringOpen();
        if (result)
        {
            result = _rwMemoryOpen(memFuncs);
            if (result)
            {
                result = _rwFileSystemOpen();
                if (result)
                {
                    result = _rwPluginRegistryOpen();
                    if (result)
                    {
                        result = CorePluginAttach();
                        if (result)
                        {
                            result = _rwDeviceRegisterPlugin();
                            if (result)
                            {
                                RWSRCGLOBAL(engineStatus) = rwENGINESTATUSINITED;

                                return result;
                            }
                        }

                        _rwPluginRegistryClose();
                    }

                    _rwFileSystemClose();
                }

                _rwMemoryClose();
            }

            _rwStringClose();
        }
    }

    return result;
}
