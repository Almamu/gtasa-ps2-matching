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
