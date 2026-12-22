#include <string.h>
#include <rwcore.h>

#include "batextur.h"
#include "plcore/baerr.h"

/* The numbers left in this file: image depths in bits a pixel (4 and 8 palettised, 32 true colour), the free lists'
   block sizes (128 textures, 5 dictionaries) and the mip level name's 3 characters (PC #4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/batextur.c#2 $";

/* Reversed from this binary, with the RW36 SDK's headers for the types; names of statics from the SDK's batextur.obj. What
 * isn't in the headers keeps a plain name of ours. */

#define RWTEXTUREGLOBAL(var) (RWPLUGINOFFSET(rwTextureGlobals, RwEngineInstance, textureModule.globalsOffset)->var)

/* the most mip levels a texture's raster is built with (mipArray), and the levels a mip map's name can number
   (m1 to mf) */
#define rwTEXTUREMAXMIPLEVELS 16  /* real name unknown */

/* a palette's most entries (an 8-bit one's) */
#define rwTEXTUREMAXPALETTEENTRIES 256  /* real name unknown */

/* PalettizeMipmaps sets the level to this, past any count, when two levels' palettes differ */
#define rwTEXTUREMIPPALETTEMISMATCH 64  /* real name unknown */

/* Android's (sizeof(RwTexture) is the original's 0x58, sizeof(RwTexDictionary) 0x18): the first of the file's .data
   (8e23cc) */
RwPluginRegistry textureTKList = {sizeof(RwTexture), sizeof(RwTexture), 0, 0, NULL, NULL};
RwPluginRegistry texDictTKList = {sizeof(RwTexDictionary), sizeof(RwTexDictionary), 0, 0, NULL, NULL};

extern RwModuleInfo textureModule;

extern RwTexDictionary *dummyTexDict;

/* Still in asm, or drafts: static in the SDK's object */
extern RwTexture *TextureDefaultRead(const RwChar *name, const RwChar *maskName);
extern RwImage *TextureImageReadAndSize(const RwChar *name, const RwChar *maskName, RwInt32 format, RwInt32 *width,
                                        RwInt32 *height, RwInt32 *depth, RwInt32 *flags);
RwTexture *TextureDefaultMipmapRead(const RwChar *name, const RwChar *maskName);
extern RwBool PalettizeMipmaps(RwRGBA *MipPalette, RwImage *sourceImage, RwImage **mipArray, RwInt32 totalMipLevels,
                               RwInt32 depth);

/* RenderWare's bounded string copy (Android's form: its DWARF has the block locals n and trunc) */
#define rwstrncpyChecked(_dst, _src, _size)                                                                           \
    {                                                                                                                  \
        const size_t n = (_size);                                                                                      \
        rwstrncpy(_dst, _src, n);                                                                                      \
        {                                                                                                              \
            const size_t trunc = n - 1;                                                                                \
            if (rwstrlen(_src) >= n)                                                                                   \
            {                                                                                                          \
                RWERRORCORE((E_RW_STRING_TRUNCATION, _src, n, trunc, (_src)[trunc]));                                  \
                (_dst)[trunc] = '\0';                                                                                  \
            }                                                                                                          \
        }                                                                                                              \
    }

RwTexture *RwTextureSetName(RwTexture *texture, const RwChar *name)
{
    rwstrncpyChecked(texture->name, name, rwTEXTUREBASENAMELENGTH);

    return texture;
}

RwTexture *RwTextureSetMaskName(RwTexture *texture, const RwChar *maskName)
{
    rwstrncpyChecked(texture->mask, maskName, rwTEXTUREBASENAMELENGTH);

    return texture;
}

/* The last test returns TRUE or FALSE from an if, as the original branches on the compare (cmp cl, dl / je to the found
   return in its inlined copies); Android's return *cpA == *cpB, or a ?:, gives VC6's sete and a test (PC #1875) */
static RwBool StringCompare(const RwChar *cpA, const RwChar *cpB)
{
    while (*cpA && *cpB)
    {
        RwChar cA = *cpA;
        RwChar cB = *cpB;

        if ((cA >= 'a') && (cA <= 'z'))
        {
            cA = cA - 'a' + 'A';
        }

        if ((cB >= 'a') && (cB <= 'z'))
        {
            cB = cB - 'a' + 'A';
        }

        if (cA != cB)
        {
            return FALSE;
        }

        cpA++;
        cpB++;
    }

    if (*cpA == *cpB)
    {
        return TRUE;
    }

    return FALSE;
}

RwTexture *RwTexDictionaryFindNamedTexture(RwTexDictionary *dict, const RwChar *name)
{
    RwLLLink *cur, *end;

    cur = rwLinkListGetFirstLLLink(&dict->texturesInDict);
    end = rwLinkListGetTerminator(&dict->texturesInDict);

    while (cur != end)
    {
        /* the texture in a local: the original works it out first (lea eax, [ebx - 8]), returns it and takes the name
           from it (lea ecx, [eax + 10h]), where Android's rwLLLinkGetData(...)->name in the call and again in the
           return gives VC6's lea ecx, [ebx + 8] (PC #1875) */
        RwTexture *texture = rwLLLinkGetData(cur, RwTexture, lInDictionary);

        /* PC tests the name's address (Android doesn't) */
        if (texture->name && StringCompare(texture->name, name))
        {
            return texture;
        }

        cur = rwLLLinkGetNext(cur);
    }

    return NULL;
}

/* Storage shared by this module's initialization and the native free-list setters. */
extern RwInt32 _rwTextureFreeListBlockSize;
extern RwInt32 _rwTextureFreeListPreallocBlocks;
static RwFreeList _rwTextureFreeList;

extern RwInt32 _rwTexDictionaryFreeListBlockSize;
extern RwInt32 _rwTexDictionaryFreeListPreallocBlocks;
static RwFreeList _rwTexDictionaryFreeList;

/* The default find and mipmap callbacks installed by _rwTextureOpen. */
extern RwTexture *TextureDefaultFind(const RwChar *name);
extern RwBool TextureDefaultMipmapName(RwChar *name, RwChar *maskName, RwUInt8 mipLevel, RwInt32 format);
static RwRaster *TextureRasterDefaultBuildMipmaps(RwRaster *raster, RwImage *sourceImage);

void *_rwTextureOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    textureModule.globalsOffset = offset;

    RWTEXTUREGLOBAL(textureFreeList) =
        RwFreeListCreateAndPreallocateSpace(textureTKList.sizeOfStruct, _rwTextureFreeListBlockSize, sizeof(void *),
                                            _rwTextureFreeListPreallocBlocks, &_rwTextureFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_TEXTURE);
    if (!RWTEXTUREGLOBAL(textureFreeList))
    {
        return NULL;
    }

    RWTEXTUREGLOBAL(texDictFreeList) =
        RwFreeListCreateAndPreallocateSpace(texDictTKList.sizeOfStruct, _rwTexDictionaryFreeListBlockSize,
                                            sizeof(void *), _rwTexDictionaryFreeListPreallocBlocks,
                                            &_rwTexDictionaryFreeList, rwMEMHINTDUR_GLOBAL | rwID_TEXTUREMODULE);
    if (!RWTEXTUREGLOBAL(texDictFreeList))
    {
        RwFreeListDestroy(RWTEXTUREGLOBAL(textureFreeList));
        RWTEXTUREGLOBAL(textureFreeList) = NULL;
        return NULL;
    }

    rwLinkListInitialize(&RWTEXTUREGLOBAL(texDictList));

    textureModule.numInstances++;

    dummyTexDict = RwTexDictionaryCreate();
    RWTEXTUREGLOBAL(currentTexDict) = dummyTexDict;
    if (!RWTEXTUREGLOBAL(currentTexDict))
    {
        RwFreeListDestroy(RWTEXTUREGLOBAL(texDictFreeList));
        RWTEXTUREGLOBAL(texDictFreeList) = NULL;
        RwFreeListDestroy(RWTEXTUREGLOBAL(textureFreeList));
        RWTEXTUREGLOBAL(textureFreeList) = NULL;
        return NULL;
    }

    RWTEXTUREGLOBAL(mipmapping) = FALSE;
    RWTEXTUREGLOBAL(autoMipmapping) = FALSE;

    RwTextureSetFindCallBack(TextureDefaultFind);
    RwTextureSetReadCallBack(TextureDefaultRead);
    RwTextureSetMipmapGenerationCallBack(TextureRasterDefaultBuildMipmaps);
    RwTextureSetMipmapNameCallBack(TextureDefaultMipmapName);

    RWTEXTUREGLOBAL(scratchMem) = NULL;
    RWTEXTUREGLOBAL(scratchMemSize) = 0;

    return instance;
}

#define rwTEXTUREMIPMAPNAMELENGTH 256

