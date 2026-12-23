#include <rwplcore.h>
#include <ctype.h>
#include <string.h>

#include "batkreg.h"

enum
{
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwLIBRARYBUILD = 0xFFFF,
    rwMEMHINTDUR_EVENT = 0x30000,
    E_RW_BADVERSION = 0x80000004,
    E_RW_NOMEM = 0x80000013
};

extern int sprintf(char *buffer, const char *format, ...);
extern int vsprintf(char *buffer, const char *format, void *argptr); /* newlib's (GTA III's name) */
extern int sscanf(const char *buffer, const char *format, ...);
extern RwBool _rwStreamReadChunkHeader(RwStream *stream, RwUInt32 *type, RwUInt32 *length, RwUInt32 *version, RwUInt32 *build);
extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);

#define SetStringError(args) \
    do \
    { \
        RegistryError error; \
        error.pluginID = 1; \
        error.errorCode = _rwerror args; \
        RwErrorSet(&error); \
    } while (0)

#define RwStreamWriteChunkHeader(stream, type, size) \
    _rwStreamWriteVersionedChunkHeader(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)

/* the string readers' buffers: a streamed string is read and converted this many characters at a time */
#define rwSTRINGSTREAMBUFFERLENGTH 64  /* real name unknown */

const RwChar nullString[1] = "";

typedef union RwPtrChar
{
    RwChar *ptrChar;
    const RwChar *constptrChar;
} RwPtrChar;

/* the string module's functions, in the original's order: ee-gcc writes the small ones at the end of the file in the
   order of these first declarations */
void _rwStringClose(void);
RwBool _rwStringDestroy(RwChar *string);
RwUInt32 _rwStringStreamGetSize(const RwChar *string);
const RwChar *_rwStringStreamWrite(const RwChar *string, RwStream *stream);
static int StrICmp(const RwChar *s1, const RwChar *s2);
static RwChar *StrUpr(RwChar *s);
static RwChar *StrLwr(RwChar *s);
RwChar *StrChr(const RwChar *s, int c);
RwChar *StrRChr(const RwChar *s, int c);
RwBool _rwpathisabsolute(const RwChar *path);
RwBool _rwStringOSStub(void);

RwChar *StrChr(const RwChar *s, int c)
{
    RwPtrChar result;
    const RwChar match = (RwChar)c;
    RwChar ch;

    result.ptrChar = NULL;

    do
    {
        ch = *s;

        if (ch == match)
        {
            result.constptrChar = s;
            break;
        }

        s++;
    } while (ch);

    return result.ptrChar;
}

RwChar *StrRChr(const RwChar *s, int c)
{
    RwPtrChar result;
    const RwChar match = (RwChar)c;
    RwChar ch;

    result.ptrChar = NULL;

    do
    {
        ch = *s;

        if (ch == match)
        {
            result.constptrChar = s;
        }

        s++;
    } while (ch);

    return result.ptrChar;
}

/* The loop leaves on the first difference and the difference is returned after it (0x33a918) */
static int StrICmp(const RwChar *s1, const RwChar *s2)
{
    if (s1 && s2)
    {
        RwChar c1, c2;

        do
        {
            c1 = *s1;
            c2 = *s2;

            if (c1 >= 'A' && c1 <= 'Z')
            {
                c1 = (RwChar)(c1 + ('a' - 'A'));
            }

            if (c2 >= 'A' && c2 <= 'Z')
            {
                c2 = (RwChar)(c2 + ('a' - 'A'));
            }

            if (c1 != c2)
            {
                break;
            }

            s1++;
            s2++;
        } while (c1);

        if (c1 != c2)
        {
            return c1 - c2;
        }
    }

    return 0;
}

static RwChar *StrUpr(RwChar *s)
{
    if (s)
    {
        RwChar *p;

        for (p = s; *p; p++)
        {
            RwChar c = *p;

            if (c >= 'a' && c <= 'z')
            {
                *p = (RwChar)(c - ('a' - 'A'));
            }
        }
    }

    return s;
}

static RwChar *StrLwr(RwChar *s)
{
    if (s)
    {
        RwChar *p;

        for (p = s; *p; p++)
        {
            RwChar c = *p;

            if (c >= 'A' && c <= 'Z')
            {
                *p = (RwChar)(c + ('a' - 'A'));
            }
        }
    }

    return s;
}

RwBool _rwStringOpen(void)
{
    RWSRCGLOBAL(stringFuncs).vecSprintf = sprintf;
    RWSRCGLOBAL(stringFuncs).vecVsprintf = vsprintf;
    RWSRCGLOBAL(stringFuncs).vecStrcpy = strcpy;
    RWSRCGLOBAL(stringFuncs).vecStrncpy = strncpy;
    RWSRCGLOBAL(stringFuncs).vecStrcat = strcat;
    RWSRCGLOBAL(stringFuncs).vecStrncat = strncat;
    RWSRCGLOBAL(stringFuncs).vecStrrchr = StrRChr;
    RWSRCGLOBAL(stringFuncs).vecStrchr = StrChr;
    RWSRCGLOBAL(stringFuncs).vecStrstr = strstr;
    RWSRCGLOBAL(stringFuncs).vecStrcmp = strcmp;
    RWSRCGLOBAL(stringFuncs).vecStrncmp = strncmp;
    RWSRCGLOBAL(stringFuncs).vecStricmp = StrICmp;
    RWSRCGLOBAL(stringFuncs).vecStrlen = strlen;
    RWSRCGLOBAL(stringFuncs).vecStrUpr = StrUpr;
    RWSRCGLOBAL(stringFuncs).vecStrLwr = StrLwr;
    RWSRCGLOBAL(stringFuncs).vecStrtok = strtok;
    RWSRCGLOBAL(stringFuncs).vecSscanf = sscanf;

    return TRUE;
}

void _rwStringClose(void)
{
}

RwBool _rwStringDestroy(RwChar *string)
{
    RwFree(string);

    return TRUE;
}

static inline RwUInt32 StringStreamGetSize(const RwChar *string)
{
    if (!string)
    {
        string = nullString;
    }

    /* Count the terminator and round up to a four-byte boundary. */
    return (RwUInt32)((rwstrlen(string) + 4) & ~3);
}

RwUInt32 _rwStringStreamGetSize(const RwChar *string)
{
    return StringStreamGetSize(string);
}

const RwChar *_rwStringStreamWrite(const RwChar *string, RwStream *stream)
{
    RwUInt32 size;

    if (!string)
    {
        string = nullString;
    }

    size = StringStreamGetSize(string);

    if (!RwStreamWriteChunkHeader(stream, rwID_STRING, size))
    {
        return NULL;
    }

    if (!RwStreamWrite(stream, string, size))
    {
        return NULL;
    }

    return string;
}

static inline RwChar *StringStreamRead(RwChar *nativeString, RwStream *stream, RwUInt32 length)
{
    char multiByteString[rwSTRINGSTREAMBUFFERLENGTH];
    RwChar *baseString;

    if (!nativeString)
    {
        nativeString = (RwChar *)RwMalloc(length, rwMEMHINTDUR_EVENT | rwID_STRING);
        if (!nativeString)
        {
            SetStringError((E_RW_NOMEM, length));
            return NULL;
        }
    }

    baseString = nativeString;

    while (length > 0)
    {
        RwUInt32 bytesToRead;
        RwUInt32 i;

        bytesToRead = (length > (RwUInt32)sizeof(multiByteString)) ? (RwUInt32)sizeof(multiByteString) : length;

        if (RwStreamRead(stream, multiByteString, bytesToRead) != bytesToRead)
        {
            return NULL;
        }

        length -= bytesToRead;

        for (i = 0; i < bytesToRead; i++)
        {
            baseString[i] = multiByteString[i];
        }

        baseString += bytesToRead;
    }

    return nativeString;
}

static inline RwChar *UnicodeStringStreamRead(RwChar *nativeString, RwStream *stream, RwUInt32 length)
{
    RwUInt16 uniCodeString[rwSTRINGSTREAMBUFFERLENGTH];
    RwBool mallocced = FALSE;
    RwChar *baseString;

    if (!nativeString)
    {
        nativeString = (RwChar *)RwMalloc(length, rwMEMHINTDUR_EVENT | rwID_STRING);
        if (!nativeString)
        {
            SetStringError((E_RW_NOMEM, length));
            return NULL;
        }
        mallocced = TRUE;
    }

    baseString = nativeString;

    while (length > 0)
    {
        RwUInt32 bytesToRead;
        RwUInt32 i;
        RwUInt32 CharCount;

        bytesToRead = (length > (RwUInt32)sizeof(uniCodeString)) ? (RwUInt32)sizeof(uniCodeString) : length;

        if (RwStreamRead(stream, uniCodeString, bytesToRead) != bytesToRead)
        {
            if (mallocced)
            {
                RwFree(nativeString);
            }
            return NULL;
        }

        length -= bytesToRead;

        CharCount = bytesToRead >> 1;
        for (i = 0; i < CharCount; i++)
        {
            baseString[i] = (RwChar)uniCodeString[i];
        }

        baseString += CharCount;
    }

    return nativeString;
}

RwChar *_rwStringStreamFindAndRead(RwChar *string, RwStream *stream)
{
    RwUInt32 type, length, version;

    while (_rwStreamReadChunkHeader(stream, &type, &length, &version, NULL))
    {
        const RwBool valid = (version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION);

        if (!valid)
        {
            SetStringError((E_RW_BADVERSION));
            return NULL;
        }

        if (type == rwID_STRING)
        {
            return StringStreamRead(string, stream, length);
        }

        if (type == rwID_UNICODESTRING)
        {
            return UnicodeStringStreamRead(string, stream, length);
        }

        if (!RwStreamSkip(stream, length))
        {
            return NULL;
        }
    }

    return NULL;
}

RwBool _rwpathisabsolute(const RwChar *path)
{
    RwBool absolute = FALSE;

    if (path)
    {
        if (path[0] == '\\' || (isalpha(path[0]) && path[1] == ':'))
        {
            absolute = TRUE;
        }
    }

    return absolute;
}

/* 0x33aa70: nothing in the game calls it; an OS stub that always fails (name invented) */
RwBool _rwStringOSStub(void)
{
    return FALSE;
}
