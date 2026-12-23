#include <rwcore.h>
#include "rtdictschema.h"

extern RwSList *_rwSListCreate(RwInt32 size, RwUInt32 hint);
extern RwBool _rwSListDestroy(RwSList *sList);
extern void *_rwSListGetNewEntry(RwSList *sList, RwUInt32 hint);
extern void *_rwSListGetEntry(RwSList *sList, RwInt32 entry);
extern RwInt32 _rwSListGetNumEntries(const RwSList *sList);
extern void _rwSListDestroyEndEntries(RwSList *sList, RwInt32 amount);
extern void *_rwSListGetBegin(RwSList *sList);
extern void *_rwSListGetEnd(RwSList *sList);

extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);

#define RwStreamWriteChunkHeader(stream, type, size) \
    _rwStreamWriteVersionedChunkHeader(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)

/* rwplcore.h's byte-order macros, which do nothing on a little-endian machine */
#define RwMemNative32(_mem, _size) (_mem)
#define RwMemLittleEndian32(_mem, _size) (_mem)

/* RWERROR, release build: _rwerror and RwErrorSet are still unnamed in the game */
extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);

enum
{
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwID_DICTTOOLKIT = 0x1BF,
    E_RW_NOMEM = 0x80000013,
    rwCHUNKHEADERSIZE = 12,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwLIBRARYBUILD = 0xFFFF
};

/* the toolkit's plugin ID (rpdbgerr.h's RWERROR) */
#define RWERROR(ecode) \
    do \
    { \
        RwError _rwErrorCode; \
        _rwErrorCode.pluginID = rwID_DICTTOOLKIT; \
        _rwErrorCode.errorCode = _rwerror ecode; \
        RwErrorSet(&_rwErrorCode); \
    } while (0)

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

/* A list walk's position: the list's entries from cur up to end */
typedef struct Iterator Iterator;
struct Iterator
{
    void **cur;
    void **end;
};

/* Starts a walk over a list's entries. The do/while (0) is the game's own: its loop notes keep gcc's scheduler from
   moving the load of iter.end (the first test) above the store of iter.cur, which the game does in every walk
   (0x4fd68c: sw v0,0(sp); lw v1,4(sp); beq) */
#define IteratorInit(iter, list)                      \
    do                                                \
    {                                                 \
        (iter).end = (void **)_rwSListGetEnd(list);   \
        (iter).cur = (void **)_rwSListGetBegin(list); \
    } while (0)

/* Starts a walk over a dictionary's entries (name invented): a statement macro around IteratorInit, so the two loads
   of dict->entries in it count three times in the register allocators' priorities. TODO(#1565): the nesting is
   inferred from RtDictRemoveEntry's registers (global-alloc gives dict $s0 ahead of the entry pointer only with
   dict's references at 16, one level of loop notes more than IteratorInit alone gives), not from RenderWare's
   headers; the other dictionary walks come out the same either way. */
#define DictIteratorInit(iter, dict)         \
    do                                       \
    {                                        \
        IteratorInit(iter, (dict)->entries); \
    } while (0)

/* the memory hint for a dictionary and its lists; the schema's list of dictionaries is rwMEMHINTDUR_GLOBAL */
#define rtDICTSLISTHINT rwMEMHINTDUR_EVENT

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

RtDict *RtDictSchemaCreateDict(RtDictSchema *schema)
{
    RwUInt32 size;

    RtDict *dict;
    size = sizeof(RtDict);

    dict = (RtDict *)RwMalloc(size, schema->dictChunkType | rtDICTSLISTHINT);
    if (dict == NULL)
    {
        RWERROR((E_RW_NOMEM, size));
        return NULL;
    }

    if (_rtDictSchemaInitDict(schema, dict) == NULL)
    {
        RwFree(dict);
        return NULL;
    }

    return dict;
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

RtDictSchema *RtDictSchemaRemoveDict(RtDictSchema *schema, RtDict *dict)
{
    RtDict **current = (RtDict **)_rwSListGetBegin(schema->dictionaries);
    RtDict **end = (RtDict **)_rwSListGetEnd(schema->dictionaries);

    while (current != end)
    {
        if (dict == *current)
        {
            /* the last dictionary takes the removed one's place */
            *current =
                *(RtDict **)_rwSListGetEntry(schema->dictionaries, _rwSListGetNumEntries(schema->dictionaries) - 1);
            _rwSListDestroyEndEntries(schema->dictionaries, 1);
            return schema;
        }
        current++;
    }

    return NULL;
}

RwBool RtDictSchemaForAllDictionaries(RtDictSchema *schema, RtDictCallBack *callBack, void *data)
{
    Iterator iter;

    IteratorInit(iter, schema->dictionaries);
    while (iter.cur != iter.end)
    {
        _rwPtrDict ptrDict;
        ptrDict.ptrDict = (RtDict *)*iter.cur++;
        if (callBack(ptrDict.ptrDict, data) == NULL)
            return TRUE;
    }

    return TRUE;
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

/* The toolkit's internal API (as _rtDictSchemaInitDict), not static: besides the copy RtDictDestroy inlines, the game
   has its own out-of-line copy, after _rtDictSchemaInitDict and called by nothing (0x004FDCD8) */
RwBool _rtDictDestruct(RtDict *dict)
{
    Iterator iter;

    DictIteratorInit(iter, dict);
    while (iter.cur != iter.end)
    {
        _rwPtrDictEntry ptrDictEntry;
        ptrDictEntry.ptrEntry = *iter.cur++;
        dict->schema->destroyCB(ptrDictEntry.ptrEntry);
    }

    _rwSListDestroy(dict->entries);
    return TRUE;
}

/* Defined ahead of the reader, which inlines it (0x004FCDC0): small enough for ee-gcc to hold back, it comes out
   with the other held-back functions in rtdict.h's order, between RtDictSchemaSetCurrentDict and RtDictAddEntry
   (0x004FD700), as the original's. The schema is read into a local for the current-dictionary test only: the rest
   reads it through dict again (the game reloads it after the test), and the local keeps the function under the
   limit (71 of 72 insns, one under going through dict->schema twice). */
RwBool RtDictDestroy(RtDict *dict)
{
    RtDictSchema *schema = dict->schema;

    if (dict == schema->current)
        schema->current = NULL;

    RtDictSchemaRemoveDict(dict->schema, dict);
    _rtDictDestruct(dict);

    RwFree(dict);

    return TRUE;
}

RtDictEntryType RtDictAddEntry(RtDict *dict, RtDictEntryType entry)
{
    *(RtDictEntryType *)_rwSListGetNewEntry(dict->entries, dict->schema->dictChunkType | rwMEMHINTDUR_EVENT) = entry;
    dict->schema->addRefCB(entry);

    return (RtDictEntryType)dict;
}

RtDictEntryType RtDictFindNamedEntry(RtDict *dict, const RwChar *name)
{
    Iterator iter;

    {
        RtDictEntryGetNameCallBack *getNameCB = dict->schema->getNameCB;

        DictIteratorInit(iter, dict);
        while (iter.cur != iter.end)
        {
            _rwPtrDictEntry ptrDictEntry;
            ptrDictEntry.ptrEntry = *iter.cur;
            if (rwstrcmp(getNameCB(ptrDictEntry.constptrEntry), name) == 0)
                return ptrDictEntry.ptrEntry;
            iter.cur++;
        }
    }

    return NULL;
}

/* returning in the loop, not breaking out of it: the original has a return of its own there */
const RtDict *RtDictForAllEntries(const RtDict *dict, RtDictEntryCallBack *callBack, void *data)
{
    Iterator iter;

    DictIteratorInit(iter, dict);
    while (iter.cur != iter.end)
    {
        _rwPtrDictEntry ptrDictEntry;
        ptrDictEntry.ptrEntry = *iter.cur++;
        if (callBack(ptrDictEntry.ptrEntry, data) == NULL)
            return dict;
    }

    return dict;
}

/* Steps a walk on to its next entry and leaves the function with RESULT at the end of the list (name invented): a
   MACRO_START/MACRO_STOP statement macro. TODO(#1591): inferred from RtDictRemoveEntry's end test (see there), not
   from RenderWare's source. */
#define IteratorNextOrReturn(iter, result)     \
    MACRO_START                                \
    {                                          \
        (iter).cur++;                          \
        if ((iter).cur == (iter).end)          \
            return (result);                   \
    }                                          \
    MACRO_STOP

/* The game enters the loop at its end test with a jump (0x4FDB3C) and keeps the increment and that test in one block
   ahead of the entry test (0x4FDB48-0x4FDB64): the loop ends in a break after the removal, which makes expand_end_loop
   rotate the entry test and the removal together (its exit test is the last jump to the loop's end within 30 insns),
   and the empty-list test before the loop, an early return like the loop's own, is cross-jumped into it by jump2.
   The advance and the end test are one statement macro (IteratorNextOrReturn): its loop note keeps loop.c from moving
   the return NULL out of the loop and inverting the test, so the end test's bne still targets the body at reorg,
   predicted not taken (its target is outside the macro's loop); its slot takes the return's v0 = 0 (0x4FDB54) and
   relax_delay_slots turns it around the jump to the epilogue into the game's beq. With the test outside a macro the
   bne is predicted taken and fills from the body (4 lines differ, 9 with only the advance in one); with the
   empty-list test as an if around the loop, loop.c's move and jump2 delete the body's label (4). */
RtDict *RtDictRemoveEntry(RtDict *dict, RtDictEntryType entry)
{
    Iterator iter;

    DictIteratorInit(iter, dict);
    if (iter.cur == iter.end)
        return NULL;
    for (;;)
    {
        RtDictEntryType *dictEntry = (RtDictEntryType *)iter.cur;
        if (*dictEntry == entry)
        {
            dict->schema->destroyCB(*dictEntry);

            /* original bug: meant to move the last entry into the removed one's place (as RtDictSchemaRemoveDict
               does), this stores the address of the slot one past the last instead */
            *dictEntry = _rwSListGetEntry(dict->entries, _rwSListGetNumEntries(dict->entries));
            _rwSListDestroyEndEntries(dict->entries, 1);
            break;
        }
        IteratorNextOrReturn(iter, NULL);
    }
    return dict;
}

RwUInt32 RtDictStreamGetSize(const RtDict *dict)
{
    RwUInt32 size = sizeof(BinaryDict) + rwCHUNKHEADERSIZE;
    Iterator iter;

    DictIteratorInit(iter, dict);
    while (iter.cur != iter.end)
    {
        RtDictEntryConstType entry = *iter.cur;

        size += dict->schema->streamGetSizeCB(entry) + rwCHUNKHEADERSIZE;
        iter.cur++;
    }

    return size;
}

/* The reader inlines RtDictDestroy (0x004FCDC0).
   Moving all loop invariants retains the globals address, allocation hint and -1 sentinel across this loop. */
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
    DictIteratorInit(iter, dict);
    while (iter.cur != iter.end)
    {
        binDict.size++;
        iter.cur++;
    }

    (void)RwMemLittleEndian32(&binDict, sizeof(BinaryDict));
    if (!RwStreamWrite(stream, &binDict, sizeof(BinaryDict)))
        return NULL;

    DictIteratorInit(iter, dict);
    while (iter.cur != iter.end)
    {
        RtDictEntryConstType entry = *iter.cur;

        if (!dict->schema->streamWriteCB(entry, stream))
            return NULL;
        iter.cur++;
    }

    return dict;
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
