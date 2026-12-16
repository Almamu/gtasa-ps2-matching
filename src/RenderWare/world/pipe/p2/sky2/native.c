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
   (the arena frees it later), any other is freed here (0x38feb8; real name unknown). The unit's
   -funroll-loops -freduce-all-givs give the count its own register, copied into the loop's (0x38fee4) */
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

/* The mesh cache plugin's offsets in a geometry and a world sector */
extern RwInt32 meshCacheGeometryOffset;
extern RwInt32 D_0066C3F0;

extern RpWorld *RpWorldSectorGetWorld(const RpWorldSector *sector);

/* Defined last: the game calls it rather than inlining it (0x390e44) */
RwMeshCache **func_0038FD98(RwMeshCache **meshCacheRef, RwUInt32 numMeshes);

/* An object's mesh cache, sized for its mesh header's meshes (as ps2meshcache.c's) */
#define SkyMeshCacheGet(_cacheRef, _mesh)                                                                              \
    (((NULL != *(_cacheRef)) && ((*(_cacheRef))->lengthOfMeshesArray == (_mesh)->numMeshes))                           \
         ? (_cacheRef)                                                                                                 \
         : func_0038FD98((_cacheRef), (_mesh)->numMeshes))

/* The bytes of a mesh's instance data in the stream: from its DMA chain to the end of its resource entry */
#define SkyResEntryDataSize(_entry)                                                                                    \
    ((_entry)->size - ((RwUInt8 *)((rwPS2AllResEntryHeader *)((_entry) + 1))->data - (RwUInt8 *)(_entry)))

/* _rpGeometryNativeSize: the native data chunk's size, a 16-byte header and each mesh's data after its size and
   alignment words (0x390c98) */
RwInt32 func_00390C98(const RpGeometry *geometry)
{
    RwInt32 size = 0;

    if (geometry->flags & rpGEOMETRYNATIVE)
    {
        RwMeshCache *meshCache = *RWPLUGINOFFSET(RwMeshCache *, geometry, meshCacheGeometryOffset);
        RwUInt32 i;

        size = 16;
        for (i = 0; i < meshCache->lengthOfMeshesArray; i++)
        {
            RwResEntry *entry = meshCache->meshes[i];

            size += 8 + SkyResEntryDataSize(entry);
        }
    }

    return size;
}

/* Frees a geometry's instanced meshes, its mesh cache resized for its mesh header first (0x390df0; real name
   unknown) */
RwBool func_00390DF0(RpGeometry *geometry)
{
    RwMeshCache *meshCache;
    RwUInt32 numMeshes;
    RwUInt32 i;

    meshCache = *SkyMeshCacheGet(RWPLUGINOFFSET(RwMeshCache *, geometry, meshCacheGeometryOffset), geometry->mesh);
    numMeshes = meshCache->lengthOfMeshesArray;
    for (i = 0; i < numMeshes; i++)
    {
        if (meshCache->meshes[i] != NULL)
        {
            RwResourcesFreeResEntry(meshCache->meshes[i]);
        }
    }

    return TRUE;
}

/* _rpWorldSectorNativeSize: as the geometry's, for a sector of a native world (0x390f58) */
RwInt32 func_00390F58(const RpWorldSector *sector)
{
    RwInt32 size = 0;

    if (RpWorldSectorGetWorld(sector)->flags & rpGEOMETRYNATIVE)
    {
        RwMeshCache *meshCache = *RWPLUGINOFFSET(RwMeshCache *, sector, D_0066C3F0);
        RwUInt32 i;

        size = 16;
        for (i = 0; i < meshCache->lengthOfMeshesArray; i++)
        {
            RwResEntry *entry = meshCache->meshes[i];

            size += 8 + SkyResEntryDataSize(entry);
        }
    }

    return size;
}

/* Frees a world sector's instanced meshes (0x3910d8; real name unknown) */
RwBool func_003910D8(RpWorldSector *sector)
{
    RwMeshCache *meshCache;
    RwUInt32 numMeshes;
    RwUInt32 i;

    meshCache = *RWPLUGINOFFSET(RwMeshCache *, sector, D_0066C3F0);
    numMeshes = meshCache->lengthOfMeshesArray;
    for (i = 0; i < numMeshes; i++)
    {
        if (meshCache->meshes[i] != NULL)
        {
            RwResourcesFreeResEntry(meshCache->meshes[i]);
        }
    }

    return TRUE;
}

/* Gives an object a new, empty mesh cache for this many meshes, freeing the one it had (0x38fd98; real name unknown).
   Its callers in this file call it (0x390e44), so it's defined after them */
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
