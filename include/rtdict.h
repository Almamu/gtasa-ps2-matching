/* RenderWare Graphics 3.6: our own header for the PS2 build, filled in as the game needs it. */
#ifndef RTDICT_H
#define RTDICT_H

#include "rpworld.h"

/* the toolkit's dictionaries (the UV animation plugin keeps its animations in one) */
typedef struct RtDict RtDict;
typedef struct RtDictSchema RtDictSchema;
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

#ifdef __cplusplus
extern "C" {
#endif

/* in rtdict.c's order: gcc writes its small functions in their first declaration's order */
extern RtDictSchema *RtDictSchemaInit(RtDictSchema *schema);
extern RwBool RtDictSchemaDestruct(RtDictSchema *schema);
extern RtDict *RtDictSchemaCreateDict(RtDictSchema *schema);
extern RtDictSchema *RtDictSchemaAddDict(RtDictSchema *schema, RtDict *dict);
extern RtDictSchema *RtDictSchemaRemoveDict(RtDictSchema *schema, RtDict *dict);
extern RwBool RtDictSchemaForAllDictionaries(RtDictSchema *schema, RtDictCallBack *callBack, void *data);
extern RtDict *RtDictSchemaGetCurrentDict(RtDictSchema *schema);
extern RtDictSchema *RtDictSchemaSetCurrentDict(RtDictSchema *schema, RtDict *dict);
extern RwBool RtDictDestroy(RtDict *dict);
extern RtDictEntryType RtDictAddEntry(RtDict *dict, RtDictEntryType entry);
extern RtDictEntryType RtDictFindNamedEntry(RtDict *dict, const RwChar *name);
extern const RtDict *RtDictForAllEntries(const RtDict *dict, RtDictEntryCallBack *callBack, void *data);
extern RtDict *RtDictRemoveEntry(RtDict *dict, RtDictEntryType entry);
extern RwUInt32 RtDictStreamGetSize(const RtDict *dict);
extern RtDict *RtDictSchemaStreamReadDict(RtDictSchema *schema, RwStream *stream);
extern const RtDict *RtDictStreamWrite(const RtDict *dict, RwStream *stream);

#ifdef __cplusplus
}
#endif

#endif
