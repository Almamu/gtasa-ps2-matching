#ifndef RTDICTSCHEMA_H
#define RTDICTSCHEMA_H

#include <rtdict.h>

typedef struct RwSList RwSList;
typedef void *RtDictEntryType;
typedef const void *RtDictEntryConstType;

typedef RtDictEntryType RtDictEntryAddRefCallBack(RtDictEntryType entry);
typedef RwBool RtDictEntryDestroyCallBack(RtDictEntryType entry);
typedef const RwChar *RtDictEntryGetNameCallBack(RtDictEntryConstType entry);
typedef RwUInt32 RtDictEntryStreamGetSizeCallBack(RtDictEntryConstType entry);
typedef RtDictEntryType RtDictEntryStreamReadCallBack(RwStream *stream);
typedef RtDict *RtDictStreamReadCompatibilityCallBack(RwStream *stream);
typedef RwBool RtDictEntryStreamWriteCallBack(RtDictEntryConstType entry, RwStream *stream);
typedef RtDictEntryType RtDictEntryCallBack(RtDictEntryType entry, void *data);
typedef RtDict *RtDictCallBack(RtDict *dict, void *data);

struct RtDictSchema
{
    const RwChar *name;
    RwUInt32 dictChunkType;
    RwUInt32 entryChunkType;
    RwUInt32 compatibilityVersion;
    RwSList *dictionaries;
    RtDict *current;
    RtDictEntryAddRefCallBack *addRefCB;
    RtDictEntryDestroyCallBack *destroyCB;
    RtDictEntryGetNameCallBack *getNameCB;
    RtDictEntryStreamGetSizeCallBack *streamGetSizeCB;
    RtDictEntryStreamReadCallBack *streamReadCB;
    RtDictStreamReadCompatibilityCallBack *streamReadCompatibilityCB;
    RtDictEntryStreamWriteCallBack *streamWriteCB;
};

struct RtDict
{
    RtDictSchema *schema;
    RwSList *entries;
};

RtDictSchema *RtDictSchemaInit(RtDictSchema *schema);
RwBool RtDictSchemaDestruct(RtDictSchema *schema);
RtDictSchema *RtDictSchemaAddDict(RtDictSchema *schema, RtDict *dict);

RtDict *_rtDictSchemaInitDict(RtDictSchema *schema, RtDict *dict);
RwBool _rtDictDestruct(RtDict *dict);
RtDictEntryType RtDictAddEntry(RtDict *dict, RtDictEntryType entry);

#endif
