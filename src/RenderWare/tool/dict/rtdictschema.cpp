#include "rtdictschema.h"

extern "C" RwSList *_rwSListCreate(RwInt32 size, RwUInt32 hint);
extern "C" RwBool _rwSListDestroy(RwSList *sList);
extern "C" void *_rwSListGetNewEntry(RwSList *sList, RwUInt32 hint);

enum
{
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTDUR_GLOBAL = 0x40000
};

RtDictSchema *RtDictSchemaInit(RtDictSchema *schema)
{
    schema->dictionaries = _rwSListCreate(sizeof(RtDict *), schema->dictChunkType | rwMEMHINTDUR_GLOBAL);
    if (schema->dictionaries == NULL)
        return NULL;
    schema->current = NULL;
    return schema;
}

RwBool RtDictSchemaDestruct(RtDictSchema *schema)
{
    _rwSListDestroy(schema->dictionaries);
    return TRUE;
}

RtDictSchema *RtDictSchemaAddDict(RtDictSchema *schema, RtDict *dict)
{
    RtDict **placeInSchemaDictList =
        (RtDict **)_rwSListGetNewEntry(schema->dictionaries, schema->dictChunkType | rwMEMHINTDUR_EVENT);

    if (placeInSchemaDictList == NULL)
        return NULL;

    *placeInSchemaDictList = dict;
    return schema;
}

RtDict *RtDictSchemaGetCurrentDict(RtDictSchema *schema)
{
    return schema->current;
}

RtDictSchema *RtDictSchemaSetCurrentDict(RtDictSchema *schema, RtDict *dict)
{
    schema->current = dict;
    return schema;
}

RtDict *_rtDictSchemaInitDict(RtDictSchema *schema, RtDict *dict)
{
    dict->entries = _rwSListCreate(sizeof(RtDictEntryType), schema->dictChunkType | rwMEMHINTDUR_EVENT);
    if (dict->entries == NULL)
        return NULL;

    dict->schema = schema;

    if (RtDictSchemaAddDict(schema, dict) == NULL)
    {
        _rwSListDestroy(dict->entries);
        return NULL;
    }

    return dict;
}

RtDictEntryType RtDictAddEntry(RtDict *dict, RtDictEntryType entry)
{
    *(RtDictEntryType *)_rwSListGetNewEntry(dict->entries, dict->schema->dictChunkType | rwMEMHINTDUR_EVENT) = entry;
    dict->schema->addRefCB(entry);

    return (RtDictEntryType)dict;
}
