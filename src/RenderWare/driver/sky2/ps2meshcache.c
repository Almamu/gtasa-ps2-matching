#include <rwcore.h>

extern void func_0034DD70(void);

/* The native mesh reader installs this destroy notification at 0x003904B4. Name inferred. */
void SkyMeshEntryDestroyNotify(RwResEntry *entry)
{
    const rwPS2AllResEntryHeader *header = (const rwPS2AllResEntryHeader *)(entry + 1);
    if (header->refCnt)
    {
        func_0034DD70();
        func_0034DD70();
    }
}

extern void func_0038FEB8(RwMeshCache *cache);

/* The registrar at 0x00396E78 installs both callbacks for geometry, atomic and sector caches. Names inferred. */
void *SkyMeshCachePluginConstruct(void *object, RwInt32 offset, RwInt32 size)
{
    *RWPLUGINOFFSET(RwMeshCache *, object, offset) = NULL;
    return object;
}

void *SkyMeshCachePluginDestruct(void *object, RwInt32 offset, RwInt32 size)
{
    RwMeshCache *cache = *RWPLUGINOFFSET(RwMeshCache *, object, offset);
    if (cache)
        func_0038FEB8(cache);
    return object;
}
