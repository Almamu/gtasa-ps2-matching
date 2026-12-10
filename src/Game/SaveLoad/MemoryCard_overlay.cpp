// MC.PM inlines the small calls defined ahead of their callers (CloseMemCardFile in LoadIconFiles, 0x890458)
#pragma auto_inline on
// The PS2's memory card (MC.PM, from 0x88F5E0). No PC source has it: the names are invented, after GTA III's PS2
// CMemoryCard's (re3's MemoryCard.cpp).
#include "MemoryCard.h"
#include "GenericGameStorage.h"
#include "../Core/FileMgr.h"
#include "../Maths/Maths.h"
#include <string.h>

// the save directory (our name)
#define SAVE_CARD_DIRECTORY "/BESLES-52541GTA50000"
// the file names the directory listing finds (our name)
#define MC_FILENAME_LENGTH 100
// the icon's size (saicon.icn; our name)
#define MC_ICON_FILE_SIZE 0x10108
// a gallery picture's room in GALLERY.DAT (JPEG.PM's JPEG_CARD_SLOT_SIZE; our name)
#define MC_GALLERY_PICTURE_SIZE 0x14000
// CreateDummyFile's file (our name)
#define MC_DUMMY_FILE_SIZE 0x400

// the level of the save CheckForValidSave found (0x66C4B4; our name)
static int32 ms_SavedLevel;

void AsciiToSjisString(const char *pAscii, unsigned short *pSjis);

// 0x88F5E0
int32 CMemoryCard::Init()
{
    return McInit();
}

// 0x88F5F0: whether the card's most recent save checks out; its level is kept
bool8 CMemoryCard::CheckForValidSave(int8 cardID)
{
    char FileName[MC_FILENAME_LENGTH];
    CSimpleVariablesSaveStructure SimpleVars;

    Cards[cardID].bHasValidSave = false;
    if (CheckCardInserted(cardID) == MC_ERR_SUCCESS)
    {
        if (ChangeDirectory(cardID, SAVE_CARD_DIRECTORY))
        {
            if (FindMostRecentFileName(0, FileName) == true)
            {
                if (CGenericGameStorage::CheckDataNotCorrupt(0, FileName) == true)
                {
                    Cards[cardID].bHasValidSave = true;
                    CGenericGameStorage::OpenFileForReading(NULL, 0);
                    CGenericGameStorage::LoadDataFromWorkBuffer(&SimpleVars, sizeof(SimpleVars));
                    CGenericGameStorage::CloseFile();
                    ms_SavedLevel = SimpleVars.m_CurrLevel;
                    return true;
                }
            }
        }
    }
    return false;
}

// 0x88F6F0
int8 CMemoryCard::CheckCardInserted(int8 cardID)
{
    int32 Result;
    int32 Command = sceMcFuncNoCardInfo;
    int32 Type = sceMcTypeNoCard;

    sceMcGetInfo(Cards[cardID].port, 0, &Type, NULL, NULL);
    sceMcSync(0, &Command, &Result);
    if (Type == sceMcTypePS2)
    {
        if (Result == sceMcResSucceed || Result == sceMcResChangedCard)
        {
            nError = MC_ERR_SUCCESS;
            return nError;
        }
        else if (Result == sceMcResNoFormat)
        {
            nError = MC_ERR_NOFORMAT;
            return nError;
        }
        else if (Result == sceMcResDeniedPermit)
        {
            nError = MC_ERR_NOCARD_DENIED;
            return nError;
        }
    }
    nError = MC_ERR_NONE;
    return nError;
}

// 0x88F7D0
int8 CMemoryCard::PopulateCardFlags(int8 cardID, bool bSlotFlag, bool bTypeFlag, bool bFreeFlag, bool bFormatFlag)
{
    int32 Result;
    int32 Command = sceMcFuncNoCardInfo;
    int32 Type = sceMcTypeNoCard;
    int32 Free = 0;
    int32 Format = 0;

    Cards[cardID].type = 0;
    Cards[cardID].free = 0;
    Cards[cardID].format = 0;
    sceMcGetInfo(Cards[cardID].port, 0, &Type, &Free, &Format);
    sceMcSync(0, &Command, &Result);
    if (Type == sceMcTypePS2)
    {
        if (Result == sceMcResSucceed || Result == sceMcResChangedCard)
        {
            if (bSlotFlag)
                Cards[cardID].slot = 0;
            Cards[cardID].type = Type;
            if (bFreeFlag)
                Cards[cardID].free = Free;
            if (bFormatFlag)
                Cards[cardID].format = Format;
            nError = MC_ERR_SUCCESS;
            return nError;
        }
        else if (Result == sceMcResNoFormat)
        {
            nError = MC_ERR_NOFORMAT;
            return nError;
        }
    }
    nError = MC_ERR_NONE;
    return nError;
}

// 0x88F940
int8 CMemoryCard::FormatCard(int8 cardID)
{
    int32 Command = sceMcFuncNoFormat;
    int32 Result;

    int32 Error = CheckCardInserted(cardID);
    if (Error == MC_ERR_SUCCESS)
    {
        sceMcFormat(Cards[cardID].port, 0);
        sceMcSync(0, &Command, &Result);
        if (Result < sceMcResSucceed)
        {
            nError = MC_ERR_FORMAT;
            return MC_ERR_FORMAT;
        }
        nError = MC_ERR_SUCCESS;
        return MC_ERR_SUCCESS;
    }
    return Error;
}

// 0x88FA00: lists the directory's entries into the card's table
int8 CMemoryCard::PopulateFileTable(int8 cardID, const char *path)
{
    int32 Result;
    int32 Command = sceMcFuncNoGetDir;

    ClearFileTableBuffer(cardID);
    sceMcGetDir(Cards[cardID].port, 0, path, 0, MC_MAX_DIRENTRIES, Cards[cardID].table);
    sceMcSync(0, &Command, &Result);
    if (Result >= sceMcResSucceed)
    {
        nError = MC_ERR_SUCCESS;
        return MC_ERR_SUCCESS;
    }
    else if (Result == sceMcResNoFormat)
    {
        nError = MC_ERR_NOFORMAT;
        return nError;
    }
    else if (Result == sceMcResNoEntry)
    {
        nError = MC_ERR_GETDIR_NOENTRY;
        return nError;
    }
    nError = MC_ERR_NONE;
    return MC_ERR_NONE;
}

// 0x88FAE0
int32 CMemoryCard::ChangeDirectory(int8 cardID, const char *dir)
{
    switch (McChangeDirectory(Cards[cardID].port, dir))
    {
    case sceMcResSucceed:
        nError = MC_ERR_SUCCESS;
        return MC_ERR_SUCCESS;
    case sceMcResNoFormat:
        nError = MC_ERR_NOFORMAT;
        return MC_ERR_NOFORMAT;
    case sceMcResNoEntry:
        nError = MC_ERR_NODIR;
        return MC_ERR_NODIR;
    default:
        nError = MC_ERR_NONE;
        return MC_ERR_NONE;
    }
}

// 0x88FB90
int32 CMemoryCard::CloseMemCardFile(int32 file)
{
    switch (McCloseFile(file))
    {
    case sceMcResSucceed:
        nError = MC_ERR_SUCCESS;
        return MC_ERR_SUCCESS;
    case sceMcResNoFormat:
        nError = MC_ERR_NOFORMAT;
        return MC_ERR_NOFORMAT;
    case sceMcResNoEntry:
        nError = MC_ERR_NOENTRY;
        return MC_ERR_NOENTRY;
    default:
        nError = MC_ERR_NONE;
        return MC_ERR_NONE;
    }
}

// 0x88FC20: the file's descriptor, or the error
int8 CMemoryCard::OpenMemCardFile(int8 cardID, const char *filename, int32 mode)
{
    int32 Result = McOpenFile(Cards[cardID].port, filename, mode);
    if (Result >= 0)
        return Result;

    switch (Result)
    {
    case sceMcResNoFormat:
        nError = MC_ERR_NOFORMAT;
        return MC_ERR_NOFORMAT;
    case sceMcResFullDevice:
        nError = MC_ERR_FULL;
        return MC_ERR_FULL;
    case sceMcResNoEntry:
        nError = MC_ERR_NOENTRY;
        return MC_ERR_NOENTRY;
    case sceMcResDeniedPermit:
        nError = MC_ERR_DENIED;
        return MC_ERR_DENIED;
    case sceMcResUpLimitHandle:
        nError = MC_ERR_UPLIMIT;
        return MC_ERR_UPLIMIT;
    default:
        nError = MC_ERR_NONE;
        return MC_ERR_NONE;
    }
}

// 0x88FD20: the size of the file in the card's table, -1 if it isn't there
int32 CMemoryCard::GetFileSize(int8 cardID, const char *filename)
{
    for (int32 i = 0; i < MC_MAX_DIRENTRIES; i++)
    {
        if (strcmp(filename, (char *)Cards[cardID].table[i].EntryName) == 0)
            return Cards[cardID].table[i].FileSizeByte;
    }
    return -1;
}

// 0x88FDD0
int32 CMemoryCard::ReadFromMemCard(int32 file, void *buff, int32 size)
{
    int32 Result = McRead(file, buff, size);
    if (Result >= 0 && Result <= size)
    {
        nError = MC_ERR_SUCCESS;
        return Result;
    }

    switch (Result)
    {
    case sceMcResNoFormat:
        nError = MC_ERR_NOFORMAT;
        return MC_ERR_NOFORMAT;
    case sceMcResNoEntry:
        nError = MC_ERR_READ_NOENTRY;
        return MC_ERR_READ_NOENTRY;
    case sceMcResDeniedPermit:
        nError = MC_ERR_READ_DENIED;
        return MC_ERR_READ_DENIED;
    default:
        nError = MC_ERR_NONE;
        return MC_ERR_NONE;
    }
}

// 0x88FE90
int32 CMemoryCard::WritetoMemCard(int32 file, void *buff, int32 size)
{
    int32 Result = McWrite(file, buff, size);
    switch (Result)
    {
    case sceMcResNoFormat:
        nError = MC_ERR_NOFORMAT;
        return MC_ERR_NOFORMAT;
    case sceMcResFullDevice:
        nError = MC_ERR_WRITE_FULL;
        return MC_ERR_WRITE_FULL;
    case sceMcResNoEntry:
        nError = MC_ERR_WRITE_NOENTRY;
        return MC_ERR_WRITE_NOENTRY;
    case sceMcResDeniedPermit:
        nError = MC_ERR_WRITE_DENIED;
        return MC_ERR_WRITE_DENIED;
    case sceMcResFailReplace:
        nError = MC_ERR_WRITE_FAILREPLACE;
        return MC_ERR_WRITE_FAILREPLACE;
    }
    if (Result < 0)
    {
        nError = MC_ERR_NONE;
        return MC_ERR_NONE;
    }
    nError = MC_ERR_SUCCESS;
    return MC_ERR_SUCCESS;
}

// 0x88FF70: writes icon.sys and the icons (the SDK's mc sample's icon.sys, with the game's colours)
bool8 CMemoryCard::CreateIconFile(int8 cardID)
{
    char head[] = "PS2D";
    char title[] = "SanAndreas";
    sceMcIconSys icon_sys;
    _iconVu0IVECTOR bgcolor[4] = {
        {0x80, 0, 0, 0},
        {0, 0x80, 0, 0},
        {0, 0, 0x80, 0},
        {0x80, 0x80, 0x80, 0},
    };
    _iconVu0FVECTOR lightdir[3] = {
        {0.5f, 0.5f, 0.5f, 0.0f},
        {0.0f, -0.4f, -0.1f, 0.0f},
        {-0.5f, -0.5f, 0.5f, 0.0f},
    };
    _iconVu0FVECTOR lightcol[3] = {
        {0.48f, 0.48f, 0.03f, 0.0f},
        {0.5f, 0.33f, 0.2f, 0.0f},
        {0.14f, 0.14f, 0.38f, 0.0f},
    };
    static _iconVu0FVECTOR ambient = {0.5f, 0.5f, 0.5f, 0.0f};

    if (!LoadIconFiles(Cards[cardID].port))
        return false;

    memset(&icon_sys, 0, sizeof(icon_sys));
    memcpy(icon_sys.BgColor, bgcolor, sizeof(bgcolor));
    memcpy(icon_sys.LightColor, lightcol, sizeof(lightcol));
    memcpy(icon_sys.LightDir, lightdir, sizeof(lightdir));
    memcpy(icon_sys.Ambient, ambient, sizeof(ambient));
    icon_sys.OffsLF = 24;
    icon_sys.TransRate = 0x60;
    AsciiToSjisString(title, (unsigned short *)icon_sys.TitleName);
    strncpy((char *)icon_sys.FnameView, "saicon.icn", sizeof(icon_sys.FnameView) - 1);
    strncpy((char *)icon_sys.FnameCopy, "saicon2.icn", sizeof(icon_sys.FnameCopy) - 1);
    strncpy((char *)icon_sys.FnameDel, "saicon3.icn", sizeof(icon_sys.FnameDel) - 1);
    strncpy((char *)icon_sys.Head, head, sizeof(icon_sys.Head));

    int32 file = OpenMemCardFile(Cards[cardID].port, "icon.sys", SCE_RDWR | SCE_CREAT);
    if (nError != MC_ERR_SUCCESS)
        return false;

    WritetoMemCard(file, &icon_sys, sizeof(icon_sys));
    if (nError != MC_ERR_SUCCESS)
        return false;

    CloseMemCardFile(file);
    return nError == MC_ERR_SUCCESS;
}

// 0x890220: writes the icon (data\icons\saicon.icn, read whole) to the card three times, under each name icon.sys
// gives (Cards[cardID].port is passed on as the card)
bool8 CMemoryCard::LoadIconFiles(int8 cardID)
{
    char path1[80];
    char path2[80];
    char path3[80];
    char icon1[32];
    char icon2[32];
    char icon3[32];
    char name[32];

    uint8 *pBuffer = new uint8[MC_ICON_FILE_SIZE];
    strncpy(icon1, "saicon.icn", sizeof(icon1) - 1);
    strncpy(icon2, "saicon2.icn", sizeof(icon2) - 1);
    strncpy(icon3, "saicon3.icn", sizeof(icon3) - 1);
    int32 len = strlen("data\\icons\\");
    strncpy(path1, "data\\icons\\", sizeof(path1) - 1);
    strncpy(path2, "data\\icons\\", sizeof(path2) - 1);
    strncpy(path3, "data\\icons\\", sizeof(path3) - 1);
    strncpy(&path1[len], "saicon.icn", sizeof(path1) - 1 - len);
    strncpy(&path2[len], "saicon2.icn", sizeof(path2) - 1 - len);
    strncpy(&path3[len], "saicon3.icn", sizeof(path3) - 1 - len);

    // the same variable holds both files
    int32 file = CFileMgr::OpenFile(path1, "r");
    CFileMgr::Read(file, (char *)pBuffer, MC_ICON_FILE_SIZE);
    CFileMgr::CloseFile(file);

    for (int32 i = 1; i < 4; i++)
    {
        switch (i)
        {
        case 1:
            strncpy(name, icon1, sizeof(name) - 1);
            break;
        case 2:
            strncpy(name, icon2, sizeof(name) - 1);
            break;
        case 3:
            strncpy(name, icon3, sizeof(name) - 1);
            break;
        }

        file = OpenMemCardFile(Cards[cardID].port, name, SCE_RDWR | SCE_CREAT);
        if (nError != MC_ERR_SUCCESS)
        {
            delete[] pBuffer;
            return false;
        }

        WritetoMemCard(file, pBuffer, MC_ICON_FILE_SIZE);
        if (nError != MC_ERR_SUCCESS)
        {
            delete[] pBuffer;
            return false;
        }

        CloseMemCardFile(file);
        if (nError != MC_ERR_SUCCESS)
        {
            delete[] pBuffer;
            return false;
        }
    }

    delete[] pBuffer;
    return true;
}

// 0x890520
int32 CMemoryCard::DeleteMemoryCardFile(int8 cardID, const char *filename)
{
    int32 Command = sceMcFuncNoDelete;
    int32 Result;

    sceMcDelete(Cards[cardID].port, 0, filename);
    sceMcSync(0, &Command, &Result);
    if (Result == sceMcResSucceed)
    {
        nError = MC_ERR_SUCCESS;
        return MC_ERR_SUCCESS;
    }
    else if (Result == sceMcResNoFormat)
    {
        nError = MC_ERR_NOFORMAT;
        return MC_ERR_NOFORMAT;
    }
    else if (Result == sceMcResNoEntry)
    {
        nError = MC_ERR_DELETE_NOENTRY;
        return MC_ERR_DELETE_NOENTRY;
    }
    else if (Result == sceMcResDeniedPermit)
    {
        nError = MC_ERR_DELETE_DENIED;
        return MC_ERR_DELETE_DENIED;
    }
    else if (Result == sceMcResNotEmpty)
    {
        nError = MC_ERR_DELETE_NOTEMPTY;
        return MC_ERR_DELETE_NOTEMPTY;
    }
    nError = MC_ERR_NONE;
    return MC_ERR_NONE;
}

// 0x890600
void CMemoryCard::SetErrorMessage()
{
    switch (nError)
    {
    case MC_ERR_FORMAT:
        pErrorMessage = "FESZ_FF";
        break;
    case MC_ERR_SPACE:
        pErrorMessage = "SLNSP";
        break;
    case MC_ERR_DELETE:
    case MC_ERR_WRITE_FULL:
        pErrorMessage = "SLONDR";
        break;
    default:
        pErrorMessage = NULL;
        break;
    }
}

// 0x890970: whether size bytes fit on the card (its free space, and a cluster more if the save directory has room)
bool8 CMemoryCard::CheckSpaceForFile(int8 cardID, uint32 size)
{
    PopulateCardFlags(cardID, false, false, true, true);

    int32 Space = 0;
    GetEntSpace(CurrentCard, &Space);
    if (Space > 1)
        Space = 1;

    if (size <= Cards[cardID].free + CMaths::Max(0.0f, Space))
        return true;
    return false;
}

// 0x890A80: the pictures in the gallery file (each JPEG_CARD_SLOT_SIZE bytes)
int32 CMemoryCard::GetNumberOfGalleryPictures(uint8 cardID)
{
    if (PopulateSlotInfo(cardID) == 0)
        return 0;
    if (McChangeDirectory(cardID, SAVE_CARD_DIRECTORY) != sceMcResSucceed)
        return 0;

    PopulateFileTable(cardID, "*.DAT");
    int32 file = McOpenFile(cardID, "GALLERY.DAT", SCE_RDONLY);
    if (file < 0)
        return 0;

    int32 size = GetFileSize(cardID, "GALLERY.DAT");
    McCloseFile(file);
    if (size > 0)
        return size / MC_GALLERY_PICTURE_SIZE;
    return 0;
}

// 0x890C10: which of the game's files the card has (1 the gallery, 3 a save, 2 a mission pack; 0 none), of those
// type asks for (0 any)
uint8 CMemoryCard::CheckForExistingFiles(uint8 cardID, uint8 type)
{
    if (PopulateSlotInfo(cardID) == 0)
        return 0;
    if (McChangeDirectory(cardID, SAVE_CARD_DIRECTORY) != sceMcResSucceed)
        return 0;

    PopulateSlotInfo(cardID);

    if (type == 1 || type == 0)
    {
        if (DoesFileExist(cardID, "GALLERY.DAT"))
            return 1;
    }

    if (type == 3 || type == 0)
    {
        uint8 Found = 0;
        for (uint8 i = 0; i < NUM_SAVE_SLOTS; i++)
        {
            if (GetSlotStatus(i) != SLOT_FREE)
                Found = 3;
        }
        if (Found)
            return Found;
    }

    if (type == 2 || type == 0)
    {
        if (DoesFileExist(cardID, "MPACK.DAT"))
            return 2;
    }

    return 0;
}

// 0x890DA0
bool8 CMemoryCard::DoesFileExist(uint8 cardID, const char *filename)
{
    if (PopulateSlotInfo(cardID) == 0)
        return false;

    int32 file = McOpenFile(cardID, filename, SCE_RDONLY);
    if (file >= 0)
    {
        McCloseFile(file);
        return true;
    }
    return false;
}

// 0x890E30: lists the directory into the card's table; MC_ERR_NOFILES if it's empty
int8 CMemoryCard::ReadDirectory(int8 cardID, const char *path)
{
    int32 Result;
    int32 Command = sceMcFuncNoGetDir;

    sceMcGetDir(Cards[cardID].port, 0, path, 0, MC_MAX_DIRENTRIES, Cards[cardID].table);
    sceMcSync(0, &Command, &Result);
    if (Result == 0)
    {
        nError = MC_ERR_SUCCESS;
        return MC_ERR_NOFILES;
    }
    else if (Result > 0)
    {
        nError = MC_ERR_SUCCESS;
        return MC_ERR_SUCCESS;
    }
    else if (Result == sceMcResNoFormat)
    {
        nError = MC_ERR_NOFORMAT;
        return nError;
    }
    else if (Result == sceMcResNoEntry)
    {
        nError = MC_ERR_GETDIR_NOENTRY;
        return nError;
    }
    nError = MC_ERR_NONE;
    return MC_ERR_NONE;
}

// 0x890F10: writes a file of MC_DUMMY_FILE_SIZE bytes (the work buffer's, allocated for it if there's none)
bool8 CMemoryCard::CreateDummyFile(int8 cardID, const char *filename)
{
    int32 file;
    bool bAllocated = false;

    file = OpenMemCardFile(Cards[cardID].port, filename, SCE_RDWR | SCE_CREAT);
    if (nError != MC_ERR_SUCCESS)
        return false;

    if (CGenericGameStorage::ms_WorkBuffer == NULL)
    {
        CGenericGameStorage::ms_WorkBuffer = new uint8[MC_DUMMY_FILE_SIZE];
        bAllocated = true;
    }

    WritetoMemCard(file, CGenericGameStorage::ms_WorkBuffer, MC_DUMMY_FILE_SIZE);

    if (bAllocated)
    {
        delete[] CGenericGameStorage::ms_WorkBuffer;
        CGenericGameStorage::ms_WorkBuffer = NULL;
    }

    if (nError != MC_ERR_SUCCESS)
        return false;

    CloseMemCardFile(file);
    return nError == MC_ERR_SUCCESS;
}

// 0x8914A0
void CMemoryCard::ClearFileTableBuffer(int8 cardID)
{
    for (int32 i = 0; i < MC_MAX_DIRENTRIES; i++)
    {
        Cards[cardID].table[i].FileSizeByte = 0;
        Cards[cardID].table[i].AttrFile = 0;
        Cards[cardID].table[i]._Create.Sec = 0;
        Cards[cardID].table[i]._Create.Min = 0;
        Cards[cardID].table[i]._Create.Hour = 0;
        Cards[cardID].table[i]._Create.Day = 0;
        Cards[cardID].table[i]._Create.Month = 0;
        Cards[cardID].table[i]._Create.Year = 0;
        Cards[cardID].table[i]._Modify.Sec = 0;
        Cards[cardID].table[i]._Modify.Min = 0;
        Cards[cardID].table[i]._Modify.Hour = 0;
        Cards[cardID].table[i]._Modify.Day = 0;
        Cards[cardID].table[i]._Modify.Month = 0;
        Cards[cardID].table[i]._Modify.Year = 0;
        memset(Cards[cardID].table[i].EntryName, 0, sizeof(Cards[cardID].table[i].EntryName));
    }
}

// 0x891550: the free space for the save directory on the card in port, in *pSpace
bool8 CMemoryCard::GetEntSpace(int8 port, int32 *pSpace)
{
    int32 Command = sceMcFuncNoEntSpace;

    *pSpace = 0;
    sceMcGetEntSpace(port, 0, SAVE_CARD_DIRECTORY);
    sceMcSync(0, &Command, pSpace);
    if (*pSpace >= sceMcResSucceed)
    {
        nError = MC_ERR_SUCCESS;
        return true;
    }
    else if (*pSpace == sceMcResNoFormat)
    {
        nError = MC_ERR_NOFORMAT;
        return false;
    }
    nError = MC_ERR_NONE;
    return false;
}

// 0x891600: deletes the save directory's files (all but its first two entries, "." and "..") and the directory
bool8 CMemoryCard::DeleteSaveDirectory(int8 cardID)
{
    ChangeDirectory(CurrentCard, SAVE_CARD_DIRECTORY);
    if (nError != MC_ERR_SUCCESS)
        return false;

    PopulateFileTable(cardID, "*");
    for (int32 i = MC_MAX_DIRENTRIES - 1; i > 1; i--)
    {
        if (Cards[cardID].table[i].FileSizeByte != 0)
            DeleteMemoryCardFile(cardID, (char *)Cards[cardID].table[i].EntryName);
    }

    ChangeDirectory(CurrentCard, "/");
    DeleteMemoryCardFile(cardID, SAVE_CARD_DIRECTORY);
    return nError == MC_ERR_SUCCESS;
}

// 0x892D90
int32 CMemoryCard::GetSlotStatus(int8 slot)
{
    return CGenericGameStorage::ms_Slots[slot];
}

// 0x893BD0
void CMemoryCard::CopyString(const char *pSrc, char *pDst)
{
    if (pSrc)
    {
        while (*pSrc)
            *pDst++ = *pSrc++;
        *pDst = '\0';
    }
}

// The SDK's mc sample's ASCII to Shift-JIS conversion (its ascii2sjis), for icon.sys's title
static const unsigned short ascii_special[33][2] = {
    {0x8140, 0x20}, {0x8149, 0x21}, {0x8168, 0x22}, {0x8194, 0x23}, {0x8190, 0x24}, {0x8193, 0x25}, {0x8195, 0x26},
    {0x8166, 0x27}, {0x8169, 0x28}, {0x816a, 0x29}, {0x8196, 0x2a}, {0x817b, 0x2b}, {0x8143, 0x2c}, {0x817c, 0x2d},
    {0x8144, 0x2e}, {0x815e, 0x2f}, {0x8146, 0x3a}, {0x8147, 0x3b}, {0x8171, 0x3c}, {0x8181, 0x3d}, {0x8172, 0x3e},
    {0x8148, 0x3f}, {0x8197, 0x40}, {0x816d, 0x5b}, {0x818f, 0x5c}, {0x816e, 0x5d}, {0x814f, 0x5e}, {0x8151, 0x5f},
    {0x8165, 0x60}, {0x816f, 0x7b}, {0x8162, 0x7c}, {0x8170, 0x7d}, {0x8150, 0x7e},
};

static const unsigned short ascii_table[3][2] = {
    {0x824f, 0x30},  // 0-9
    {0x8260, 0x41},  // A-Z
    {0x8281, 0x61},  // a-z
};

// 0x893C20
unsigned short ascii2sjis(unsigned char ascii_code)
{
    unsigned char stmp;
    unsigned char stmp2 = 0;
    unsigned short sjis_code;

    if ((ascii_code >= 0x20) && (ascii_code <= 0x2f))
        stmp2 = 1;
    else if ((ascii_code >= 0x30) && (ascii_code <= 0x39))
        stmp = 0;
    else if ((ascii_code >= 0x3a) && (ascii_code <= 0x40))
        stmp2 = 11;
    else if ((ascii_code >= 0x41) && (ascii_code <= 0x5a))
        stmp = 1;
    else if ((ascii_code >= 0x5b) && (ascii_code <= 0x60))
        stmp2 = 37;
    else if ((ascii_code >= 0x61) && (ascii_code <= 0x7a))
        stmp = 2;
    else if ((ascii_code >= 0x7b) && (ascii_code <= 0x7e))
        stmp2 = 63;
    else
        return 0;

    if (stmp2)
        sjis_code = ascii_special[ascii_code - 0x20 - (stmp2 - 1)][0];
    else
        sjis_code = ascii_table[stmp][0] + ascii_code - ascii_table[stmp][1];

    return sjis_code;
}

// 0x893D80: pAscii in Shift-JIS, its characters' bytes swapped as icon.sys has them (our name)
void AsciiToSjisString(const char *pAscii, unsigned short *pSjis)
{
    int32 i;
    int32 len = strlen(pAscii);

    for (i = 0; i < len; i++)
    {
        unsigned short sjis = ascii2sjis(pAscii[i]);
        pSjis[i] = ((sjis >> 8) & 0xFF) | ((sjis & 0xFF) << 8);
    }
    pSjis[i] = 0;
}
