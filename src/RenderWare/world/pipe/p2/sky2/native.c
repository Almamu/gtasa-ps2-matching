#include <rwcore.h>
#include <rpworld.h>

#include <string.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/sky2/native.c#1 $";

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
   (the arena frees it later), any other is freed here (0x38feb8; name invented). The unit's
   -funroll-loops -freduce-all-givs give the count its own register, copied into the loop's (0x38fee4) */
void _rwMeshCacheDestroy(RwMeshCache *meshCache)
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
extern RwInt32 meshCacheWorldSectorOffset;

extern RpWorld *RpWorldSectorGetWorld(const RpWorldSector *sector);

/* Defined last: the game calls it rather than inlining it (0x390e44) */
RwMeshCache **_rwMeshCacheReset(RwMeshCache **meshCacheRef, RwUInt32 numMeshes);

/* An object's mesh cache, sized for its mesh header's meshes (as ps2meshcache.c's) */
#define SkyMeshCacheGet(_cacheRef, _mesh)                                                                              \
    (((NULL != *(_cacheRef)) && ((*(_cacheRef))->lengthOfMeshesArray == (_mesh)->numMeshes))                           \
         ? (_cacheRef)                                                                                                 \
         : _rwMeshCacheReset((_cacheRef), (_mesh)->numMeshes))

/* A mesh cache's entry for a mesh (rwcore.h's rwMeshCacheGetEntryRefMacro) */
#define rwMeshCacheGetEntryRefMacro(_meshCache, _meshIndex) (&((_meshCache)->meshes[(_meshIndex)]))

/* The same for a count of meshes */
#define SkyMeshCacheGetN(_cacheRef, _numMeshes)                                                                        \
    (((NULL != *(_cacheRef)) && ((*(_cacheRef))->lengthOfMeshesArray == (RwUInt32)(_numMeshes)))                      \
         ? (_cacheRef)                                                                                                 \
         : _rwMeshCacheReset((_cacheRef), (_numMeshes)))

/* The bytes of a mesh's instance data in the stream: from its DMA chain to the end of its resource entry */
#define SkyResEntryDataSize(_entry)                                                                                    \
    ((_entry)->size - ((RwUInt8 *)((rwPS2AllResEntryHeader *)((_entry) + 1))->data - (RwUInt8 *)(_entry)))

enum
{
    rwID_WORLDPLUGIN = 2,
    E_RW_BADVERSION = 0x80000004,
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwPS2PLATFORMID = 4 /* the native data's platform word (rwID_PS2) */
};

extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);


#define RWERROR(ecode)                                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        RwError _rwErrorCode;                                                                                          \
        _rwErrorCode.pluginID = rwID_WORLDPLUGIN;                                                                      \
        _rwErrorCode.errorCode = _rwerror ecode;                                                                       \
        RwErrorSet(&_rwErrorCode);                                                                                     \
    } while (0)

/* in the sky2 driver */
extern void SyncDCache(void *start, void *end);

/* sizeof(rwPS2AllResEntryHeader), the whole of it (ps2allmaterial.c's SkyPS2AllResEntryHeader): rwcore.h lays out
   only its first members */
#define rwPS2ALLRESENTRYHEADERSIZE 0x1B0

/* The DMA tag ids a mesh's instanced chain uses (sceDmaTag's id) */
enum
{
    skyDMAIdRefe = 0,
    skyDMAIdCnt = 1,
    skyDMAIdRef = 3,
    skyDMAIdRet = 6,
    skyDMAIdEnd = 7
};

extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwInt32 type, RwInt32 size, RwUInt32 version, RwUInt32 buildNum);

/* The platform words the native data start with (rwID_PS2 (4), the geometry's and the sector's) */
static RwUInt32 geometryNativePlatformID = 4;
static RwUInt32 worldSectorNativePlatformID = 4;

/* _rpGeometryNativeWrite: a geometry's instanced meshes to the stream, each mesh's size, whether its data needs no
   fixing up and its DMA chain with the ref tags made relative to the data (then made absolute again). The chunk's
   size counts each mesh's header as well, which isn't written (0x38ff78) */
RwStream *_rpGeometryNativeWrite(RwStream *stream, const RpGeometry *geometry)
{
    if (geometry->flags & rpGEOMETRYNATIVE)
    {
        RwMeshCache *meshCache = *RWPLUGINOFFSET(RwMeshCache *, geometry, meshCacheGeometryOffset);
        RwUInt32 numMeshes = meshCache->lengthOfMeshesArray;
        RwUInt32 size = sizeof(RwUInt32);
        RwUInt32 i;

        for (i = 0; i < numMeshes; i++)
        {
            RwResEntry *entry = meshCache->meshes[i];

            SkyMeshEntryDestroyNotify(entry);
            size += sizeof(RwUInt32) * 3 + rwPS2ALLRESENTRYHEADERSIZE + SkyResEntryDataSize(entry);
        }

        if (!_rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, size, rwLIBRARYCURRENTVERSION, 0xFFFF))
        {
            return NULL;
        }
        if (!RwStreamWrite(stream, &geometryNativePlatformID, sizeof(geometryNativePlatformID)))
        {
            return NULL;
        }

        for (i = 0; i < meshCache->lengthOfMeshesArray; i++)
        {
            RwResEntry *entry = *rwMeshCacheGetEntryRefMacro(meshCache, i);
            rwPS2AllResEntryHeader *header = (rwPS2AllResEntryHeader *)(entry + 1);
            RwUInt32 dataSize;
            RwUInt32 alignedOut;
            RwBool aligned;
            RwUInt32 *tag;
            RwBool done;

            dataSize = entry->size - ((RwUInt8 *)header->data - (RwUInt8 *)entry);
            if (!RwStreamWrite(stream, &dataSize, sizeof(dataSize)))
            {
                return NULL;
            }

            done = FALSE;
            aligned = TRUE;
            tag = (RwUInt32 *)header->data;
            while (!done)
            {
                RwUInt32 qwc = tag[0] & 0xFFFF;

                switch ((tag[0] >> 28) & 7)
                {
                case skyDMAIdCnt:
                    tag += 4 * (qwc + 1);
                    break;
                case skyDMAIdRef:
                    tag++;
                    *tag = (RwInt32)(*tag - (RwUInt32)header->data) >> 4;
                    aligned = FALSE;
                    tag += 3;
                    break;
                case skyDMAIdRefe:
                case skyDMAIdRet:
                case skyDMAIdEnd:
                    done = TRUE;
                    break;
                }
            }

            alignedOut = aligned;
            if (!RwStreamWrite(stream, &alignedOut, sizeof(alignedOut)))
            {
                return NULL;
            }
            if (!RwStreamWrite(stream, header->data, dataSize))
            {
                return NULL;
            }

            {
                RwUInt32 *fixTag = (RwUInt32 *)header->data;
                RwBool fixDone = FALSE;

                while (!fixDone)
                {
                    RwUInt32 qwc = fixTag[0] & 0xFFFF;

                    switch ((fixTag[0] >> 28) & 7)
                    {
                    case skyDMAIdCnt:
                        fixTag += 4 * (qwc + 1);
                        break;
                    case skyDMAIdRef:
                        fixTag++;
                        *fixTag = (RwUInt32)header->data + (*fixTag << 4);
                        fixTag += 3;
                        break;
                    case skyDMAIdRefe:
                    case skyDMAIdRet:
                    case skyDMAIdEnd:
                        fixDone = TRUE;
                        break;
                    }
                }
            }

            SyncDCache(entry, (RwUInt8 *)entry + entry->size + sizeof(RwResEntry));
        }
    }

    return stream;
}

/* _rpWorldSectorNativeWrite: as the geometry's, for a sector of a native world, with a platform word of its own
   (0x390600) */
RwStream *_rpWorldSectorNativeWrite(RwStream *stream, const RpWorldSector *sector)
{
    if (RpWorldSectorGetWorld(sector)->flags & rpGEOMETRYNATIVE)
    {
        RwMeshCache *meshCache = *RWPLUGINOFFSET(RwMeshCache *, sector, meshCacheWorldSectorOffset);
        RwUInt32 numMeshes = meshCache->lengthOfMeshesArray;
        RwUInt32 size = sizeof(RwUInt32);
        RwUInt32 i;

        for (i = 0; i < numMeshes; i++)
        {
            RwResEntry *entry = meshCache->meshes[i];

            SkyMeshEntryDestroyNotify(entry);
            size += sizeof(RwUInt32) * 3 + rwPS2ALLRESENTRYHEADERSIZE + SkyResEntryDataSize(entry);
        }

        if (!_rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, size, rwLIBRARYCURRENTVERSION, 0xFFFF))
        {
            return NULL;
        }
        if (!RwStreamWrite(stream, &worldSectorNativePlatformID, sizeof(worldSectorNativePlatformID)))
        {
            return NULL;
        }

        for (i = 0; i < meshCache->lengthOfMeshesArray; i++)
        {
            RwResEntry *entry = *rwMeshCacheGetEntryRefMacro(meshCache, i);
            rwPS2AllResEntryHeader *header = (rwPS2AllResEntryHeader *)(entry + 1);
            RwUInt32 dataSize;
            RwUInt32 alignedOut;
            RwBool aligned;
            RwUInt32 *tag;
            RwBool done;

            dataSize = entry->size - ((RwUInt8 *)header->data - (RwUInt8 *)entry);
            if (!RwStreamWrite(stream, &dataSize, sizeof(dataSize)))
            {
                return NULL;
            }

            done = FALSE;
            aligned = TRUE;
            tag = (RwUInt32 *)header->data;
            while (!done)
            {
                RwUInt32 qwc = tag[0] & 0xFFFF;

                switch ((tag[0] >> 28) & 7)
                {
                case skyDMAIdCnt:
                    tag += 4 * (qwc + 1);
                    break;
                case skyDMAIdRef:
                    tag++;
                    *tag = (RwInt32)(*tag - (RwUInt32)header->data) >> 4;
                    aligned = FALSE;
                    tag += 3;
                    break;
                case skyDMAIdRefe:
                case skyDMAIdRet:
                case skyDMAIdEnd:
                    done = TRUE;
                    break;
                }
            }

            alignedOut = aligned;
            if (!RwStreamWrite(stream, &alignedOut, sizeof(alignedOut)))
            {
                return NULL;
            }
            if (!RwStreamWrite(stream, header->data, dataSize))
            {
                return NULL;
            }

            {
                RwUInt32 *fixTag = (RwUInt32 *)header->data;
                RwBool fixDone = FALSE;

                while (!fixDone)
                {
                    RwUInt32 qwc = fixTag[0] & 0xFFFF;

                    switch ((fixTag[0] >> 28) & 7)
                    {
                    case skyDMAIdCnt:
                        fixTag += 4 * (qwc + 1);
                        break;
                    case skyDMAIdRef:
                        fixTag++;
                        *fixTag = (RwUInt32)header->data + (*fixTag << 4);
                        fixTag += 3;
                        break;
                    case skyDMAIdRefe:
                    case skyDMAIdRet:
                    case skyDMAIdEnd:
                        fixDone = TRUE;
                        break;
                    }
                }
            }

            SyncDCache(entry, (RwUInt8 *)entry + entry->size + sizeof(RwResEntry));
        }
    }

    return stream;
}

/* _rpGeometryNativeRead: a geometry's instanced meshes from the stream, one heap resource entry each, their DMA
   chains' ref tags made to point into the data again (0x390330) */
RpGeometry *_rpGeometryNativeRead(RwStream *stream, RpGeometry *geometry)
{
    RwUInt32 version;
    RwUInt32 platform;
    RwMeshCache *meshCache;
    RwInt32 numMeshes;
    RwInt32 i;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, NULL, &version))
    {
        return NULL;
    }

    if (!((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION)))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    if (RwStreamRead(stream, &platform, sizeof(platform)) != sizeof(platform))
    {
        return NULL;
    }
    if (platform != rwPS2PLATFORMID)
    {
        return NULL;
    }

    meshCache = *SkyMeshCacheGetN(RWPLUGINOFFSET(RwMeshCache *, geometry, meshCacheGeometryOffset),
                                  geometry->matList.numMaterials);
    numMeshes = meshCache->lengthOfMeshesArray;

    for (i = 0; i < numMeshes; i++)
    {
        RwUInt32 size;
        RwUInt32 aligned;
        RwResEntry **entryRef;
        RwResEntry *resEntry;
        rwPS2AllResEntryHeader *header;
        RwUInt32 *tag;
        RwBool done;

        if (RwStreamRead(stream, &size, sizeof(size)) != sizeof(size))
        {
            return NULL;
        }

        entryRef = &meshCache->meshes[i];
        resEntry = (RwResEntry *)RwMalloc(sizeof(RwResEntry) + rwPS2ALLRESENTRYHEADERSIZE + 127 + size,
                                          rwMEMHINTDUR_EVENT | rwID_WORLDPIPEMODULE);
        *entryRef = resEntry;
        if (resEntry == NULL)
        {
            return NULL;
        }

        resEntry->link.next = NULL;
        resEntry->link.prev = NULL;
        resEntry->size = rwPS2ALLRESENTRYHEADERSIZE + 127 + size;
        resEntry->owner = geometry;
        resEntry->ownerRef = entryRef;
        resEntry->destroyNotify = SkyMeshEntryDestroyNotify;

        header = (rwPS2AllResEntryHeader *)(resEntry + 1);
        if (RwStreamRead(stream, &aligned, sizeof(aligned)) != sizeof(aligned))
        {
            return NULL;
        }

        header->refCnt = 0;
        header->clrCnt = 0;
        memset(header, 0, rwPS2ALLRESENTRYHEADERSIZE);

        header->data = (RwUInt128 *)(((RwUInt32)(resEntry + 1) + rwPS2ALLRESENTRYHEADERSIZE + 63) & ~63);
        if (aligned)
        {
            header->data = (RwUInt128 *)(((RwUInt32)header->data + 127) & ~127);
        }

        if (RwStreamRead(stream, header->data, size) != size)
        {
            return NULL;
        }

        tag = (RwUInt32 *)header->data;
        done = FALSE;
        while (!done)
        {
            RwUInt32 qwc = tag[0] & 0xFFFF;

            switch ((tag[0] >> 28) & 7)
            {
            case skyDMAIdCnt:
                tag += 4 * (qwc + 1);
                break;
            case skyDMAIdRef:
                tag++;
                *tag = (RwUInt32)header->data + (*tag << 4);
                tag += 3;
                break;
            case skyDMAIdRefe:
            case skyDMAIdRet:
            case skyDMAIdEnd:
                done = TRUE;
                break;
            }
        }

        SyncDCache(*entryRef, (RwUInt8 *)*entryRef + (*entryRef)->size + sizeof(RwResEntry));
    }

    return geometry;
}

/* _rpWorldSectorNativeRead: as the geometry's, for a world sector (0x3909c0). It looks up the sector's world first
   and doesn't use it */
RpWorldSector *_rpWorldSectorNativeRead(RwStream *stream, RpWorldSector *sector)
{
    RwUInt32 version;
    RwUInt32 platform;
    RwMeshCache *meshCache;
    RwInt32 numMeshes;
    RwInt32 i;

    RpWorldSectorGetWorld(sector);

    if (!RwStreamFindChunk(stream, rwID_STRUCT, NULL, &version))
    {
        return NULL;
    }

    if (!((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION)))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    if (RwStreamRead(stream, &platform, sizeof(platform)) != sizeof(platform))
    {
        return NULL;
    }
    if (platform != rwPS2PLATFORMID)
    {
        return NULL;
    }

    meshCache = *SkyMeshCacheGet(RWPLUGINOFFSET(RwMeshCache *, sector, meshCacheWorldSectorOffset), sector->mesh);
    numMeshes = meshCache->lengthOfMeshesArray;

    for (i = 0; i < numMeshes; i++)
    {
        RwUInt32 size;
        RwUInt32 aligned;
        RwResEntry **entryRef;
        RwResEntry *resEntry;
        rwPS2AllResEntryHeader *header;
        RwUInt32 *tag;
        RwBool done;

        if (RwStreamRead(stream, &size, sizeof(size)) != sizeof(size))
        {
            return NULL;
        }

        entryRef = &meshCache->meshes[i];
        resEntry = (RwResEntry *)RwMalloc(sizeof(RwResEntry) + rwPS2ALLRESENTRYHEADERSIZE + 127 + size,
                                          rwMEMHINTDUR_EVENT | rwID_WORLDPIPEMODULE);
        *entryRef = resEntry;
        if (resEntry == NULL)
        {
            return NULL;
        }

        resEntry->link.next = NULL;
        resEntry->link.prev = NULL;
        resEntry->size = rwPS2ALLRESENTRYHEADERSIZE + 127 + size;
        resEntry->owner = sector;
        resEntry->ownerRef = entryRef;
        resEntry->destroyNotify = SkyMeshEntryDestroyNotify;

        header = (rwPS2AllResEntryHeader *)(resEntry + 1);
        if (RwStreamRead(stream, &aligned, sizeof(aligned)) != sizeof(aligned))
        {
            return NULL;
        }

        header->refCnt = 0;
        header->clrCnt = 0;
        memset(header, 0, rwPS2ALLRESENTRYHEADERSIZE);

        header->data = (RwUInt128 *)(((RwUInt32)(resEntry + 1) + rwPS2ALLRESENTRYHEADERSIZE + 63) & ~63);
        if (aligned)
        {
            header->data = (RwUInt128 *)(((RwUInt32)header->data + 127) & ~127);
        }

        if (RwStreamRead(stream, header->data, size) != size)
        {
            return NULL;
        }

        tag = (RwUInt32 *)header->data;
        done = FALSE;
        while (!done)
        {
            RwUInt32 qwc = tag[0] & 0xFFFF;

            switch ((tag[0] >> 28) & 7)
            {
            case skyDMAIdCnt:
                tag += 4 * (qwc + 1);
                break;
            case skyDMAIdRef:
                tag++;
                *tag = (RwUInt32)header->data + (*tag << 4);
                tag += 3;
                break;
            case skyDMAIdRefe:
            case skyDMAIdRet:
            case skyDMAIdEnd:
                done = TRUE;
                break;
            }
        }

        SyncDCache(*entryRef, (RwUInt8 *)*entryRef + (*entryRef)->size + sizeof(RwResEntry));
    }

    return sector;
}

/* _rpGeometryNativeSize: the native data chunk's size, a 16-byte header and each mesh's data after its size and
   alignment words (0x390c98) */
RwInt32 _rpGeometryNativeSize(const RpGeometry *geometry)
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

/* Frees a geometry's instanced meshes, its mesh cache resized for its mesh header first (0x390df0; name
   invented) */
RwBool _rpGeometryFreeInstanceData(RpGeometry *geometry)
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
RwInt32 _rpWorldSectorNativeSize(const RpWorldSector *sector)
{
    RwInt32 size = 0;

    if (RpWorldSectorGetWorld(sector)->flags & rpGEOMETRYNATIVE)
    {
        RwMeshCache *meshCache = *RWPLUGINOFFSET(RwMeshCache *, sector, meshCacheWorldSectorOffset);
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

/* Frees a world sector's instanced meshes (0x3910d8; name invented) */
RwBool _rpWorldSectorFreeInstanceData(RpWorldSector *sector)
{
    RwMeshCache *meshCache;
    RwUInt32 numMeshes;
    RwUInt32 i;

    meshCache = *RWPLUGINOFFSET(RwMeshCache *, sector, meshCacheWorldSectorOffset);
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

/* Gives an object a new, empty mesh cache for this many meshes, freeing the one it had (0x38fd98; name invented).
   Its callers in this file call it (0x390e44), so it's defined after them */
RwMeshCache **_rwMeshCacheReset(RwMeshCache **meshCacheRef, RwUInt32 numMeshes)
{
    if (*meshCacheRef != NULL)
    {
        _rwMeshCacheDestroy(*meshCacheRef);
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
