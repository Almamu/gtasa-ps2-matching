#include <rwcore.h>
#include <rpworld.h>

#include <string.h>

/* The PS2 build of RenderWare's world/pipe/p2/sky2/native.c (its RCS id is in the exe, 0x64f830): the objects' mesh
   caches and the native geometry and world sector streaming */

enum
{
    rwMEMHINTDUR_EVENT = 0x30000,
    rwID_WORLDPIPEMODULE = 0x50D
};

/* in baresour.c */
extern RwBool RwResourcesFreeResEntry(RwResEntry *entry);

/* in ps2meshcache.c */
extern void SkyMeshEntryDestroyNotify(RwResEntry *entry);

/* Frees a mesh cache and the entries it holds, last to first: an entry still in the resource arena only loses its owner
   (the arena frees it later), any other is freed here (0x38feb8; real name unknown).
   Draft, near-miss (two instructions short of 47): the original reads the count into a register of its own and
   copies it into the loop's (0x38fee4), the loop label then lands one nop later */
void func_0038FEB8(RwMeshCache *meshCache)
{
    RwInt32 n = meshCache->lengthOfMeshesArray;

    while (n--)
    {
        RwResEntry *entry = meshCache->meshes[n];

        if (entry != NULL)
        {
            if (entry->link.next == NULL && entry->link.prev == NULL)
            {
                SkyMeshEntryDestroyNotify(entry);
                RwResourcesFreeResEntry(entry);
            }
            else
            {
                entry->ownerRef = NULL;
            }
        }
    }

    RwFree(meshCache);
}

/* Gives an object a new, empty mesh cache for this many meshes, freeing the one it had (0x38fd98; real name unknown).
   Draft, near-miss: the inlined destroy differs as above (0x38fde0) */
RwMeshCache **func_0038FD98(RwMeshCache **meshCacheRef, RwUInt32 numMeshes)
{
    if (*meshCacheRef != NULL)
    {
        func_0038FEB8(*meshCacheRef);
        *meshCacheRef = NULL;
    }

    *meshCacheRef = (RwMeshCache *)RwMalloc(sizeof(RwMeshCache) + (numMeshes - 1) * sizeof(RwResEntry *),
                                            rwMEMHINTDUR_EVENT | rwID_WORLDPIPEMODULE);
    if (*meshCacheRef != NULL)
    {
        (*meshCacheRef)->lengthOfMeshesArray = numMeshes;
        memset((*meshCacheRef)->meshes, 0, numMeshes * sizeof(RwResEntry *));
    }

    return meshCacheRef;
}
