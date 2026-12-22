// The PS2's memory card (MC.PM's code from 0x88F5E0, TheMemoryCard at 0x83D780). No PC source has it: the class is
// GTA III's PS2 CMemoryCard (re3's MemoryCard.h) in its shape, and its names are invented after that one's.
#pragma once

#include "MemoryCardCalls.h"

// the directory entries GetDir lists into each card's table (the loops' bound)
#define MC_MAX_DIRENTRIES 24  // invented name

// libmc's (the SDK's libmc.h: 64-byte aligned)
struct sceMcStDateTime
{
    unsigned char Resv2, Sec, Min, Hour;
    unsigned char Day, Month;
    unsigned short Year;
};

struct sceMcTblGetDir
{
    sceMcStDateTime _Create;
    sceMcStDateTime _Modify;
    unsigned int FileSizeByte;
    unsigned short AttrFile;
    unsigned short Reserve1;
    unsigned int Reserve2;
    unsigned int PdaAplNo;
    unsigned char EntryName[32];
} __attribute__((aligned(64)));

// the directory entries' attributes (libmc.h)
#define sceMcFileAttrClosed 0x0080

// libcdvd's (the SDK's libcdvd.h) and libscf's (libscf.h)
struct sceCdCLOCK
{
    unsigned char stat;
    unsigned char second;
    unsigned char minute;
    unsigned char hour;
    unsigned char pad;
    unsigned char day;
    unsigned char month;
    unsigned char year;
};
extern "C" void sceScfGetLocalTimefromRTC(sceCdCLOCK *rtc);

class CDate;

typedef int _iconVu0IVECTOR[4];
typedef float _iconVu0FVECTOR[4];

struct sceMcIconSys
{
    unsigned char Head[4];
    unsigned short Reserv1;
    unsigned short OffsLF;
    unsigned int Reserv2;
    unsigned int TransRate;
    _iconVu0IVECTOR BgColor[4];
    _iconVu0FVECTOR LightDir[3];
    _iconVu0FVECTOR LightColor[3];
    _iconVu0FVECTOR Ambient;
    unsigned char TitleName[68];
    unsigned char FnameView[64];
    unsigned char FnameCopy[64];
    unsigned char FnameDel[64];
    unsigned char Reserve3[512];
};

// the save directory (our name)
#define SAVE_CARD_DIRECTORY "/BESLES-52541GTA50000"
// a gallery picture's room in GALLERY.DAT (JPEG.PM's JPEG_CARD_SLOT_SIZE; our name)
#define MC_GALLERY_PICTURE_SIZE 0x14000

// the memory card errors (nError): their names are invented
enum
{
    MC_ERR_NONE,  // 0: a result none of the cases knows
    MC_ERR_NOFORMAT,  // 1: sceMcResNoFormat
    MC_ERR_NOCARD_DENIED,  // 2: sceMcResDeniedPermit, getting the card's info
    MC_ERR_NODIR = 3,  // sceMcResNoEntry, changing directory
    MC_ERR_WRITE_FULL = 8,  // sceMcResFullDevice, writing
    MC_ERR_WRITE_NOENTRY = 9,  // sceMcResNoEntry, writing
    MC_ERR_WRITE_DENIED = 0xA,  // sceMcResDeniedPermit, writing
    MC_ERR_DELETE_NOENTRY = 5,  // sceMcResNoEntry, deleting
    MC_ERR_DELETE_DENIED = 6,  // sceMcResDeniedPermit, deleting
    MC_ERR_DELETE_NOTEMPTY = 7,  // sceMcResNotEmpty, deleting
    MC_ERR_WRITE_FAILREPLACE = 0xC,  // sceMcResFailReplace, writing
    MC_ERR_FORMAT = 0xD,  // formatting failed
    MC_ERR_GETDIR_NOENTRY = 0xE,  // sceMcResNoEntry, listing the directory
    MC_ERR_DELETE = 0xF,  // (SetErrorMessage's)
    MC_ERR_SPACE = 0x18,  // (SetErrorMessage's)
    MC_ERR_MKDIR_NOENTRY = 0x10,  // sceMcResNoEntry, making a directory
    MC_ERR_FULL = 0x11,  // sceMcResFullDevice, opening
    MC_ERR_NOENTRY = 0x12,  // sceMcResNoEntry
    MC_ERR_DENIED = 0x13,  // sceMcResDeniedPermit, opening
    MC_ERR_UPLIMIT = 0x14,  // sceMcResUpLimitHandle
    MC_ERR_READ_NOENTRY = 0x15,  // sceMcResNoEntry, reading
    MC_ERR_READ_DENIED = 0x16,  // sceMcResDeniedPermit, reading
    MC_ERR_NOFILES = 0x1A,  // the directory is empty (ReadDirectory's result)
    MC_ERR_SUCCESS = 0x1B,
};

class CMemoryCardInfo
{
public:
    CMemoryCardInfo();

    int8 bReadyAtStartUp;  // 0x00: CheckCardStateAtGameStartUp sets it when the card can take a save (name ours, was field_0)
    bool8 bHasValidSave;  // 0x01: the card's save checked out (0x88F698)
    int32 port;  // 0x04
    int32 slot;  // 0x08
    int32 type;  // 0x0c
    int32 free;  // 0x10
    int32 format;  // 0x14
    sceMcTblGetDir table[MC_MAX_DIRENTRIES];  // 0x40
};

class CMemoryCard
{
public:
    CMemoryCard();

    CMemoryCardInfo Cards[2];  // 0x000
    int8 CurrentCard;  // 0xc80
    const char *pErrorMessage;  // 0xc84: the GXT key of the error's message (0x890600)
    int32 nError;  // 0xc88

    // the error's low byte (GenericGameStorage's tests load it with lb, MC.PM 0x88EA48)
    int8 GetError() { return nError; }

    int32 Init();
    bool8 CheckForValidSave(int8 cardID);
    int8 CheckCardInserted(int8 cardID);
    int8 PopulateCardFlags(int8 cardID, bool bSlotFlag, bool bTypeFlag, bool bFreeFlag, bool bFormatFlag);
    int8 FormatCard(int8 cardID);
    int8 PopulateFileTable(int8 cardID, const char *path);
    int32 ChangeDirectory(int8 cardID, const char *dir);
    int32 CloseMemCardFile(int32 file);
    int8 OpenMemCardFile(int8 cardID, const char *filename, int32 mode);
    int32 GetFileSize(int8 cardID, const char *filename);
    int32 ReadFromMemCard(int32 file, void *buff, int32 size);
    int32 WritetoMemCard(int32 file, void *buff, int32 size);
    bool8 CreateIconFile(int8 cardID);
    bool8 LoadIconFiles(int8 cardID);
    int32 DeleteMemoryCardFile(int8 cardID, const char *filename);
    bool8 CheckSpaceForFile(int8 cardID, uint32 size);
    int32 GetNumberOfGalleryPictures(uint8 cardID);
    uint8 CheckForExistingFiles(uint8 cardID, uint8 type);
    bool8 DoesFileExist(uint8 cardID, const char *filename);
    int8 ReadDirectory(int8 cardID, const char *path);
    bool8 CreateDummyFile(int8 cardID, const char *filename);
    void SetErrorMessage();
    bool8 FindMostRecentFileName(int8 cardID, char *filename);
    void ClearFileTableBuffer(int8 cardID);
    bool8 GetEntSpace(int8 port, int32 *pSpace);
    bool8 DeleteSaveDirectory(int8 cardID);
    bool8 CreateSaveDirectory(int8 cardID);
    bool8 CheckSaveDirectory(int8 cardID);
    int8 PopulateSlotInfo(int8 cardID);
    int32 GetSlotStatus(int8 slot);
    void CopyString(const char *pSrc, char *pDst);
    // the names from here on are invented (after GTA III's PS2 CMemoryCard's where it has one)
    void GetLocalFileDate(int32 entry, CDate &date);
    int32 GetSavedLevel();
    int8 CreateDirectory(int8 cardID, const char *dir);
    bool8 FindFileInTable(int8 cardID, const char *filename);
    char *GetSlotSaveDate(int8 slot);
    int8 CheckCardStateAtGameStartUp(int8 cardID);  // main's callers take a byte (0x240A18)
    // main's front end passes the card (ProcessFileActions, 0x23D590); the game's body doesn't read it
    bool8 ValidateSaveDirectory(int8 cardID);
    void SaveSlot(int8 slot);
    void DeleteSlot(int8 slot, bool bKeepDirectory);
    void SaveToSlot(int8 slot);
};

extern CMemoryCard TheMemoryCard;
