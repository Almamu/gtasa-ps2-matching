#include <rpworld.h>

enum
{
    rwCHUNKHEADERSIZE = 12,
    rwID_WORLDPLUGIN = 2,
    rwID_MATERIALMODULE = 0x501,
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwLIBRARYBUILD = 0xFFFF,
    rwMEMHINTDUR_FUNCTION = 0x10000,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTFLAG_RESIZABLE = 0x1000000,
    E_RW_BADVERSION = 0x80000004,
    E_RW_NOMEM = 0x80000013
};

extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);
extern RwStream *func_00332E50(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern RwStream *func_00332F40(RwStream *stream, const RwInt32 *data, RwUInt32 size);
extern RwStream *func_00332FE0(RwStream *stream, void *data, RwUInt32 size);
extern RwUInt32 RpMaterialStreamGetSize(const RpMaterial *material);
extern RpMaterial *RpMaterialStreamRead(RwStream *stream);
extern const RpMaterial *RpMaterialStreamWrite(const RpMaterial *material, RwStream *stream);

#define SetWorldError(args) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_WORLDPLUGIN; \
        error.errorCode = func_003331D8 args; \
        func_003332A0(&error); \
    } while (0)

#define RwStreamWriteChunkHeader(stream, type, size) \
    func_00332E50(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)

/* how many entries a full material list grows by: name ours, not the original's (unconfirmed) */
#define rpMATERIALLISTGRANULARITY 20

RpMaterialList *_rpMaterialListDeinitialize(RpMaterialList *matList)
{
    RpMaterial **materialArray = matList->materials;

    if (materialArray)
    {
        RwInt32 materialCount = matList->numMaterials;
        RwInt32 nI;

        for (nI = 0; nI < materialCount; nI++)
        {
            RpMaterialDestroy(materialArray[nI]);
            materialArray[nI] = NULL;
        }

        RwFree(materialArray);
        matList->materials = NULL;
    }

    matList->numMaterials = 0;
    matList->space = 0;

    return matList;
}

RpMaterialList *_rpMaterialListInitialize(RpMaterialList *matList)
{
    matList->space = 0;
    matList->materials = NULL;
    matList->numMaterials = 0;

    return matList;
}

RpMaterial **_rpMaterialListAlloc(RwUInt32 count)
{
    RpMaterial **result;
    RwUInt32 memSize = sizeof(RpMaterial *) * count;

    result = (RpMaterial **)RwMalloc(memSize, rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_EVENT | rwID_MATLIST);

    return result;
}

RpMaterialList *_rpMaterialListCopy(RpMaterialList *matListOut, const RpMaterialList *matListIn)
{
    RwInt32 i;

    matListOut->numMaterials = matListIn->numMaterials;
    matListOut->space = matListIn->space;
    matListOut->materials = NULL;

    if (matListIn->materials)
    {
        matListOut->materials = _rpMaterialListAlloc(matListOut->space);
        if (!matListOut->materials)
        {
            size_t memSize = sizeof(RpMaterial *) * matListOut->space;
            SetWorldError((E_RW_NOMEM, memSize));
            return NULL;
        }

        for (i = 0; i < matListOut->numMaterials; i++)
        {
            matListOut->materials[i] = matListIn->materials[i];
            matListOut->materials[i]->refCount++;
        }

        for (; i < matListOut->space; i++)
            matListOut->materials[i] = NULL;
    }

    return matListOut;
}

RpMaterial *_rpMaterialListGetMaterial(const RpMaterialList *matList, RwInt32 matIndex)
{
    return matList->materials[matIndex];
}

RpMaterialList *_rpMaterialListSetSize(RpMaterialList *matList, RwInt32 size)
{
    if (matList->space < size)
    {
        RpMaterial **materials;
        size_t memSize = sizeof(RpMaterial *) * size;

        if (matList->materials)
            materials = (RpMaterial **)RwRealloc(matList->materials, memSize,
                                                 rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_EVENT | rwID_MATLIST);
        else
            materials = (RpMaterial **)RwMalloc(memSize, rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_EVENT | rwID_MATLIST);

        if (!materials)
        {
            SetWorldError((E_RW_NOMEM, memSize));
            return NULL;
        }

        matList->materials = materials;
        matList->space = size;
    }

    return matList;
}

/* Not matched yet: the grow branch matches, but in the branch with room the game keeps the slot's address in its own
   register ($a3, the list's array in $a0 and the index in $a1), where this source reuses the index's. */
RwInt32 _rpMaterialListAppendMaterial(RpMaterialList *matList, RpMaterial *material)
{
    if (matList->space > matList->numMaterials)
    {
        matList->materials[matList->numMaterials] = material;
        RpMaterialAddRef(material);
        matList->numMaterials++;
        return matList->numMaterials - 1;
    }
    else
    {
        RpMaterial **materials;
        RwUInt32 memSize = sizeof(RpMaterial *) * (matList->space + rpMATERIALLISTGRANULARITY);

        if (matList->materials)
            materials = (RpMaterial **)RwRealloc(matList->materials, memSize,
                                                 rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_EVENT | rwID_MATLIST);
        else
            materials = (RpMaterial **)RwMalloc(memSize, rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_EVENT | rwID_MATLIST);

        if (!materials)
        {
            SetWorldError((E_RW_NOMEM, memSize));
            return -1;
        }

        matList->materials = materials;
        matList->space += rpMATERIALLISTGRANULARITY;

        matList->materials[matList->numMaterials] = material;
        RpMaterialAddRef(material);
        matList->numMaterials++;
        return matList->numMaterials - 1;
    }
}

RwInt32 _rpMaterialListFindMaterialIndex(const RpMaterialList *matList, const RpMaterial *material)
{
    RwInt32 numMats = matList->numMaterials;

    while (numMats-- > 0)
    {
        if (matList->materials[numMats] == material)
            break;
    }

    return numMats;
}

static RwUInt32 MaterialListStreamGetSizeActual(const RpMaterialList *matList)
{
    RwUInt32 size = sizeof(RwInt32) + sizeof(RwInt32) * matList->numMaterials;

    return size;
}

RwUInt32 _rpMaterialListStreamGetSize(const RpMaterialList *matList)
{
    RwInt32 i;
    RwUInt32 size = rwCHUNKHEADERSIZE + MaterialListStreamGetSizeActual(matList);

    for (i = 0; i < matList->numMaterials; i++)
    {
        RwInt32 j = i;

        while (j--)
        {
            if (matList->materials[j] == matList->materials[i])
                break;
        }

        if (j < 0)
            size += RpMaterialStreamGetSize(matList->materials[i]) + rwCHUNKHEADERSIZE;
    }

    return size;
}

const RpMaterialList *_rpMaterialListStreamWrite(const RpMaterialList *matList, RwStream *stream)
{
    RwInt32 i, j;

    if (!RwStreamWriteChunkHeader(stream, rwID_MATLIST, _rpMaterialListStreamGetSize(matList)))
        return NULL;

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, MaterialListStreamGetSizeActual(matList)))
        return NULL;

    if (!func_00332F40(stream, &matList->numMaterials, sizeof(RwInt32)))
        return NULL;

    for (i = 0; i < matList->numMaterials; i++)
    {
        j = i;
        while (j--)
        {
            if (matList->materials[j] == matList->materials[i])
                break;
        }

        if (!func_00332F40(stream, &j, sizeof(RwInt32)))
            return NULL;
    }

    for (i = 0; i < matList->numMaterials; i++)
    {
        j = i;
        while (j--)
        {
            if (matList->materials[j] == matList->materials[i])
                break;
        }

        if (j < 0)
        {
            if (!RpMaterialStreamWrite(matList->materials[i], stream))
                return NULL;
        }
    }

    return matList;
}

RpMaterialList *_rpMaterialListStreamRead(RwStream *stream, RpMaterialList *matList)
{
    RwInt32 len;
    RwInt32 *matindex;
    RwInt32 i;
    RwUInt32 size, version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
        return NULL;

    if (version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION)
    {
        RwBool status;

        status = func_00332FE0(stream, &len, sizeof(RwInt32)) != NULL;
        if (!status)
            return NULL;

        _rpMaterialListInitialize(matList);

        if (len == 0)
            return matList;

        if (!_rpMaterialListSetSize(matList, len))
        {
            _rpMaterialListDeinitialize(matList);
            return NULL;
        }

        matindex = (RwInt32 *)RwMalloc(sizeof(RwInt32) * len, rwMEMHINTDUR_FUNCTION | rwID_MATERIALMODULE);

        status = func_00332FE0(stream, matindex, sizeof(RwInt32) * len) != NULL;
        if (!status)
        {
            RwFree(matindex);
            _rpMaterialListDeinitialize(matList);
            return NULL;
        }

        for (i = 0; i < len; i++)
        {
            RpMaterial *material;

            if (matindex[i] < 0)
            {
                if (!RwStreamFindChunk(stream, rwID_MATERIAL, NULL, &version))
                {
                    RwFree(matindex);
                    _rpMaterialListDeinitialize(matList);
                    return NULL;
                }

                if (version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION)
                {
                    material = RpMaterialStreamRead(stream);
                    if (!material)
                    {
                        RwFree(matindex);
                        _rpMaterialListDeinitialize(matList);
                        return NULL;
                    }
                }
                else
                {
                    SetWorldError((E_RW_BADVERSION));
                    RwFree(matindex);
                    _rpMaterialListDeinitialize(matList);
                    return NULL;
                }
            }
            else
            {
                material = _rpMaterialListGetMaterial(matList, matindex[i]);
                material->refCount++;
            }

            _rpMaterialListAppendMaterial(matList, material);
            RpMaterialDestroy(material);
        }

        RwFree(matindex);

        return matList;
    }

    SetWorldError((E_RW_BADVERSION));
    return NULL;
}
