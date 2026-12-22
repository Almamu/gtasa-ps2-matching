#include <rwcore.h>
#include <rpworld.h>
#include "CollisionPlugin.h"
#include "ColModel.h"
#include "../Core/FileLoader.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../RwStuff/MemoryMgr.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (849390-849430, PC #383)
#include "../Vehicles/handlingMgr.h"

// PC_Scratch
#include "../win/osw.h"

// the plugin's RenderWare ID: Rockstar's vendor ID (0x253F2) and plugin 0xFA; name ours, not the original's (unconfirmed)
#define rwID_COLLISIONPLUGIN 0x253F2FA

// what RpClumpRegisterPlugin returns, which Android doesn't keep
// in the reverse of the original's .bss order, as the precompiled header lays out the last defined first
static CClumpModelInfo *gpCollisionModelInfo;
static int32 gPluginOffset;

void *ClumpCollisionConstructor(void *pClump, RwInt32 offset, RwInt32 size)
{
    return pClump;
}

void *ClumpCollisionCopyConstructor(void *pDestClump, const void *pSrcClump, RwInt32 offset, RwInt32 size)
{
    return pDestClump;
}

void *ClumpCollisionDestructor(void *pClump, RwInt32 offset, RwInt32 size)
{
    return pClump;
}

// the header's name and ID bytes, which its `size` counts besides the model's
#define COL_TAG_NAME_SIZE 24  // real name unknown

// The numbers left bare in this file (PC #4452): ColTag's four-character tag, and the first version's model at
// PC_Scratch[8], just past the header's 32 bytes (sizeof(ColTag), counted in PC_Scratch's ints)

// the record's header: a four-character tag, the size of what follows and the model's name and ID, as libGTASA's DWARF
// declares it here (CollisionPlugin.cpp:66-70)
typedef struct
{
    char tag[4];
    int32 size;
    char name[COL_TAG_NAME_SIZE];
} ColTag;

// the record's version, as libGTASA's DWARF declares it here (CollisionPlugin.cpp:78, just ahead of
// ClumpCollisionStreamRead at 93; its own numbering, one up from FileLoader.cpp's COLLTYPE1-4)
enum
{
    COLLTYPE0,
    COLLTYPE1,
    COLLTYPE2,
    COLLTYPE3,
};

// the EE's scratchpad RAM, which the PS2's reader loads the record into (lui 0x7000). Name ours
#define SCRATCHPAD_ADDR 0x70000000  // real name unknown

// The PS2's record is the first version's model alone, at the scratchpad's start: no tag to tell the version by, no
// MakeMultipleAlloc (the game's reader, 0x4D63A0). ColTag and the versions above are libGTASA's
static RwStream *ClumpCollisionStreamRead(RwStream *pStream, RwInt32 len, void *pData, RwInt32 offset, RwInt32 size)
{
    CMemoryMgr::LockScratchPad();

    RwStreamRead(pStream, (void *)SCRATCHPAD_ADDR, len);

    CColModel *pColModel = new CColModel;

    CFileLoader::LoadCollisionModel((uint8 *)SCRATCHPAD_ADDR, *pColModel, NULL);

    gpCollisionModelInfo->SetColModel(pColModel, true);
    gpCollisionModelInfo->SetCollisionWasStreamedWithModel(true);

    CMemoryMgr::ReleaseScratchPad();

    return pStream;
}

static RwStream *ClumpCollisionStreamWrite(RwStream *pStream, RwInt32 len, const void *pData,
                                           RwInt32 offset, RwInt32 size)
{
    return pStream;
}

static int32 ClumpCollisionStreamGetSize(const void *pData, RwInt32 offset, RwInt32 size)
{
    return -1;
}

bool CCollisionPlugin::PluginAttach()
{
    gPluginOffset = RpClumpRegisterPlugin(0, rwID_COLLISIONPLUGIN, ClumpCollisionConstructor, ClumpCollisionDestructor,
                                       ClumpCollisionCopyConstructor);

    RpClumpRegisterPluginStream(rwID_COLLISIONPLUGIN, ClumpCollisionStreamRead, ClumpCollisionStreamWrite,
                                ClumpCollisionStreamGetSize);

    return true;
}

void CCollisionPlugin::SetModelInfo(CClumpModelInfo *pModelInfo)
{
    gpCollisionModelInfo = pModelInfo;
}
