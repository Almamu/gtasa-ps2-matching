#include <rwcore.h>
#include <rpcriter.h>
#include "rtdictschema.h"
/* RWERROR: rpdbgerr.h's release one, with the dictionary toolkit's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes (a path but no revision) */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/dev/rwsdk/plugin/uvanim/dict.c";

/* The dictionary toolkit (the SDK's tool/dict/rtdict.obj in rtdict.lib, which has the game's bytes). Its functions were
   filed under rtbmp's chunk (#355), as they follow rtbmp.obj in the game. The rest of the toolkit is in
   rtdictschema.cpp (0x004FD2D8-0x004FDCD8), which is built; these two precede that range. */

typedef union _rwPtrDictEntry _rwPtrDictEntry;
union _rwPtrDictEntry
{
    RtDictEntryType ptrEntry;
    RtDictEntryConstType constptrEntry;
};

typedef union _rwPtrDict _rwPtrDict;
union _rwPtrDict
{
    RtDict *ptrDict;
    const RtDict *constptrDict;
};

typedef struct BinaryDict BinaryDict;
struct BinaryDict
{
    RwUInt32 size;
};

typedef struct Iterator Iterator;
struct Iterator
{
    void **cur;
    void **end;
};

/* the memory hint for a dictionary and its lists; the schema's list of dictionaries is rwMEMHINTDUR_GLOBAL */
#define rtDICTSLISTHINT rwMEMHINTDUR_EVENT

RtDict *RtDictSchemaStreamReadDict(RtDictSchema *schema, RwStream *stream)
{
    RwUInt32 size, version;
    BinaryDict binDict;
    RtDict *dict;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
        return NULL;

    if (version < schema->compatibilityVersion)
        return schema->streamReadCompatibilityCB(stream);

    if (!RwStreamRead(stream, &binDict, size))
        return NULL;

    (void)RwMemNative32(&binDict, sizeof(BinaryDict));

    dict = RtDictSchemaCreateDict(schema);
    if (dict == NULL)
        return NULL;

    while (binDict.size--)
    {
        RtDictEntryType entry;

        if (!RwStreamFindChunk(stream, schema->entryChunkType, &size, &version) ||
            (entry = schema->streamReadCB(stream)) == NULL)
        {
            RtDictDestroy(dict);
            return NULL;
        }

        RtDictAddEntry(dict, entry);
        schema->destroyCB(entry);
    }

    return dict;
}

const RtDict *RtDictStreamWrite(const RtDict *dict, RwStream *stream)
{
    RwUInt32 length;
    BinaryDict binDict;
    Iterator iter;

    length = RtDictStreamGetSize(dict);
    if (!length)
        return NULL;

    if (!RwStreamWriteChunkHeader(stream, dict->schema->dictChunkType, length))
        return NULL;

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(BinaryDict)))
        return NULL;

    binDict.size = 0;
    iter.end = (void **)_rwSListGetEnd(dict->entries);
    iter.cur = (void **)_rwSListGetBegin(dict->entries);
    while (iter.cur != iter.end)
    {
        binDict.size++;
        iter.cur++;
    }

    (void)RwMemLittleEndian32(&binDict, sizeof(BinaryDict));
    if (!RwStreamWrite(stream, &binDict, sizeof(BinaryDict)))
        return NULL;

    iter.end = (void **)_rwSListGetEnd(dict->entries);
    iter.cur = (void **)_rwSListGetBegin(dict->entries);
    while (iter.cur != iter.end)
    {
        RtDictEntryConstType entry = *iter.cur;

        if (!dict->schema->streamWriteCB(entry, stream))
            return NULL;
        iter.cur++;
    }

    return dict;
}

