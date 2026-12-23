#include <rwplcore.h>
#include <string.h>

typedef struct RwSList
{
    RwUInt8 *listElements;
    RwInt32 numElementsFilled;
    RwInt32 numElementsAlloced;
    RwInt32 entrySize;
} RwSList;

enum
{
    rwID_COREPLUGIN = 1,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTFLAG_RESIZABLE = 0x1000000,
    E_RW_NOMEM = 0x80000013
};

extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);

#define SetListError(args) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_COREPLUGIN; \
        error.errorCode = _rwerror args; \
        RwErrorSet(&error); \
    } while (0)

/* the list functions, in the original's order (alphabetical, as a header would list them): ee-gcc writes the small
   ones at the end of the file in
   order of these first declarations */
RwSList *_rwSListCreate(RwInt32 size, RwUInt32 hint);
RwBool _rwSListDestroy(RwSList *sList);
RwBool _rwSListDestroyArray(RwUInt8 *array);
void _rwSListDestroyEndEntries(RwSList *sList, RwInt32 amount);
RwBool _rwSListDestroyEntry(RwSList *sList, RwInt32 entry);
void _rwSListEmpty(RwSList *sList);
void *_rwSListGetArray(RwSList *sList);
void *_rwSListGetEntry(RwSList *sList, RwInt32 entry);
void *_rwSListGetNewEntry(RwSList *sList, RwUInt32 hint);
void *_rwSListGetNewEntries(RwSList *sList, RwInt32 count, RwUInt32 hint);
RwInt32 _rwSListGetNumEntries(const RwSList *sList);
RwBool _rwSListReleaseArray(RwSList *sList);
void *_rwSListToArray(RwSList *sList);
void *_rwSListGetBegin(RwSList *sList);
void *_rwSListGetEnd(RwSList *sList);

/* a new list's room, in entries, and its growth when full: by its size over this */
#define rwSLISTINITIALSIZE 20  /* real name unknown */
#define rwSLISTGROWTHDIVISOR 4  /* real name unknown */

RwSList *_rwSListCreate(RwInt32 size, RwUInt32 hint)
{
    RwSList *sList;

    /* Allocate the list for the event and mark its element buffer as resizable. */
    sList = (RwSList *)RwMalloc(sizeof(RwSList), rwMEMHINTDUR_EVENT);
    if (sList == NULL)
    {
        SetListError((E_RW_NOMEM, sizeof(RwSList)));
        return NULL;
    }

    /* room for 20 entries to start with; the list grows by a quarter when it fills up */
    sList->numElementsFilled = 0;
    sList->numElementsAlloced = rwSLISTINITIALSIZE;
    sList->entrySize = size;

    sList->listElements = (RwUInt8 *)RwMalloc(size * rwSLISTINITIALSIZE, hint | rwMEMHINTFLAG_RESIZABLE);
    if (sList->listElements == NULL)
    {
        SetListError((E_RW_NOMEM, sList->numElementsAlloced * sList->entrySize));
        RwFree(sList);
        return NULL;
    }

    return sList;
}

void _rwSListEmpty(RwSList *sList)
{
    sList->numElementsFilled = 0;
}

void *_rwSListGetNewEntry(RwSList *sList, RwUInt32 hint)
{
    void *pData;

    if (sList->numElementsFilled >= sList->numElementsAlloced)
    {
        RwUInt8 *cpNew;

        cpNew = (RwUInt8 *)RwRealloc(
            sList->listElements,
            (sList->numElementsAlloced + (sList->numElementsAlloced / rwSLISTGROWTHDIVISOR)) * sList->entrySize, hint);
        if (cpNew == NULL)
        {
            SetListError((E_RW_NOMEM,
                         (sList->numElementsAlloced + (sList->numElementsAlloced / rwSLISTGROWTHDIVISOR)) *
                             sList->entrySize));
            return NULL;
        }

        sList->listElements = cpNew;
        sList->numElementsAlloced += sList->numElementsAlloced / rwSLISTGROWTHDIVISOR;
    }

    pData = &sList->listElements[sList->numElementsFilled * sList->entrySize];
    sList->numElementsFilled++;

    return pData;
}

void *_rwSListGetNewEntries(RwSList *sList, RwInt32 count, RwUInt32 hint)
{
    void *pData;

    if ((sList->numElementsFilled + count) >= sList->numElementsAlloced)
    {
        RwUInt8 *cpNew;

        cpNew = (RwUInt8 *)RwRealloc(
            sList->listElements,
            (sList->numElementsAlloced + count + (sList->numElementsAlloced / rwSLISTGROWTHDIVISOR)) * sList->entrySize,
            hint);
        if (cpNew == NULL)
        {
            SetListError(
                (E_RW_NOMEM,
                 (sList->numElementsAlloced + count + (sList->numElementsAlloced / rwSLISTGROWTHDIVISOR)) *
                     sList->entrySize));
            return NULL;
        }

        sList->listElements = cpNew;
        sList->numElementsAlloced =
            sList->numElementsAlloced + count + (sList->numElementsAlloced / rwSLISTGROWTHDIVISOR);
    }

    pData = &sList->listElements[sList->numElementsFilled * sList->entrySize];
    sList->numElementsFilled += count;

    return pData;
}

RwBool _rwSListDestroyEntry(RwSList *sList, RwInt32 entry)
{
    RwInt32 nAfter;
    RwUInt8 *listElements;

    /* move the entries after this one down by one */
    nAfter = sList->numElementsFilled - entry - 1;
    listElements = &sList->listElements[entry * sList->entrySize];

    while (nAfter-- > 0)
    {
        memcpy(listElements, listElements + sList->entrySize, sList->entrySize);
        listElements += sList->entrySize;
    }

    sList->numElementsFilled--;

    return TRUE;
}

void _rwSListDestroyEndEntries(RwSList *sList, RwInt32 amount)
{
    sList->numElementsFilled -= amount;
}

void *_rwSListGetArray(RwSList *sList)
{
    if (sList->numElementsFilled)
    {
        return sList->listElements;
    }

    return NULL;
}

RwBool _rwSListReleaseArray(RwSList *sList)
{
    return TRUE;
}

RwBool _rwSListDestroy(RwSList *sList)
{
    if (sList->listElements && sList->numElementsAlloced)
    {
        RwFree(sList->listElements);
        sList->listElements = NULL;
        sList->numElementsAlloced = 0;
    }

    RwFree(sList);

    return TRUE;
}

RwBool _rwSListDestroyArray(RwUInt8 *array)
{
    RwFree(array);

    return TRUE;
}

RwInt32 _rwSListGetNumEntries(const RwSList *sList)
{
    return sList->numElementsFilled;
}

void *_rwSListToArray(RwSList *sList)
{
    RwUInt8 *cpNew = NULL;

    if (sList->numElementsFilled)
    {
        cpNew = sList->listElements;
    }
    else
    {
        if (sList->listElements)
        {
            RwFree(sList->listElements);
            sList->listElements = NULL;
        }
    }

    RwFree(sList);

    return cpNew;
}

void *_rwSListGetEntry(RwSList *sList, RwInt32 entry)
{
    return &sList->listElements[sList->entrySize * entry];
}

void *_rwSListGetBegin(RwSList *sList)
{
    return sList->listElements;
}

void *_rwSListGetEnd(RwSList *sList)
{
    return &sList->listElements[sList->entrySize * sList->numElementsFilled];
}
