#include "plcore/badevice.h"
#include "plcore/bamemory.h"
#include "plcore/batkreg.h"

extern RwPluginRegistry engineTKList;
extern RwUInt32 engineInstancesOpened;
extern RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 pluginID);
extern void _rwFileSystemClose(void);
extern RwBool _rwFileSystemOpen(void);
extern RwBool _rwStringOpen(void);
extern void _rwStringClose(void);
extern RwBool _rwDeviceRegisterPlugin(void);
extern RwBool func_0033E0D8(void);
extern void *func_003360A8(RwFreeList *freeList, RwUInt32 hint);
extern RwFreeList *func_00336618(RwFreeList *freeList, void *entry);

typedef RwBool (*RwDeviceSystemFn)(RwInt32 request, void *out, void *inOut, RwInt32 numIn);
enum
{
    rwDEVICESYSTEMCLOSE = 1,
    rwDEVICESYSTEMSTART = 2,
    rwDEVICESYSTEMSTOP = 3,
    rwDEVICESYSTEMGETNUMMODES = 5,
    rwDEVICESYSTEMGETMODEINFO = 6,
    rwDEVICESYSTEMUSEMODE = 7,
    rwDEVICESYSTEMFOCUS = 8,
    rwDEVICESYSTEMGETMODE = 10,
    rwDEVICESYSTEMGETTEXMEMSIZE = 12,
    rwDEVICESYSTEMGETNUMSUBSYSTEMS = 13,
    rwDEVICESYSTEMGETSUBSYSTEMINFO = 14,
    rwDEVICESYSTEMGETCURRENTSUBSYSTEM = 15,
    rwDEVICESYSTEMSETSUBSYSTEM = 16,
    rwDEVICESYSTEMFINALIZESTART = 17,
    rwDEVICESYSTEMINITIATESTOP = 18,
    rwDEVICESYSTEMGETMAXTEXTURESIZE = 19,
    rwID_COREPLUGIN = 1,
    E_RW_SYSTEMREQUEST = 0x18,
    rwENGINEINITNOFREELISTS = 1,
    rwLIBRARYCURRENTVERSION = 0x36003
};

#define SetDeviceSystemError(request) \
    do \
    { \
        RegistryError error; \
        error.pluginID = rwID_COREPLUGIN; \
        error.errorCode = func_003331D8(E_RW_SYSTEMREQUEST, (request)); \
        func_003332A0(&error); \
    } while (0)

static const RwChar singleSubSystemName[] = "Only rendering sub system";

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

RwBool RwEngineSetVideoMode(RwInt32 modeIndex)
{
    if (!_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMUSEMODE, NULL, NULL, modeIndex))
    {
        return FALSE;
    }

    return TRUE;
}

RwBool RwEngineSetSubSystem(RwInt32 subSystemIndex)
{
    if (!_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMSETSUBSYSTEM, NULL, NULL, subSystemIndex))
    {
        return FALSE;
    }

    return TRUE;
}

RwBool RwEngineSetFocus(RwBool enable)
{
    if (!_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMFOCUS, NULL, NULL, enable))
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
        RWSRCGLOBAL(memoryAlloc) = func_003360A8;
        RWSRCGLOBAL(memoryFree) = func_00336618;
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
                        result = func_0033E0D8();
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
