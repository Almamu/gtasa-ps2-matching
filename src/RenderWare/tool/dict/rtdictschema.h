#ifndef RTDICTSCHEMA_H
#define RTDICTSCHEMA_H

#include <rtdict.h>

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

/* the toolkit's own, after the API (rtdict.c) */
extern RtDict *_rtDictSchemaInitDict(RtDictSchema *schema, RtDict *dict);
extern RwBool _rtDictDestruct(RtDict *dict);

#endif
