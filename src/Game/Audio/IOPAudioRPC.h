// Partial: declarations are added as decompiled units need them.
#pragma once

// the audio hardware's virtual channels, one for each of CAESoundManager's virtual sounds (MAX_VIRTUAL_SOUNDS,
// AESoundManager.h, which this header doesn't include): the PS2's 200 (the RPC buffer's arrays, 0x6E4-0xA04). Real
// name unknown: Android has the literal
#define AE_NUM_VIRTUAL_CHANNELS 200  // real name unknown

typedef struct
{
    short BankSlotIDs[AE_NUM_VIRTUAL_CHANNELS];
    short SoundIDs[AE_NUM_VIRTUAL_CHANNELS];
} tVirtualChannelSettings;

typedef struct
{
    int Time;
    int Type;
} tBeatInfoBeat;

// the beats around the current one that GetBeatInfo gives: BEAT_WINDOW_HALF before it (the last at
// BEAT_WINDOW_HALF - 1) and BEAT_WINDOW_HALF from it on. Real names unknown: Android has the literals
#define BEAT_WINDOW_HALF 10  // real name unknown
#define BEAT_WINDOW_SIZE (BEAT_WINDOW_HALF * 2)  // real name unknown

typedef struct
{
    tBeatInfoBeat BeatWindow[BEAT_WINDOW_SIZE];
    int bBeatInfoPresent;
    int BeatTypeThisFrame;
    int BeatNumber;
} tBeatInfo;

// libkernl's (the SDK's sifrpc.h)
struct sceSifRpcData
{
    void *paddr;
    unsigned int pid;
    int tid;
    unsigned int mode;
};

typedef void (*sceSifEndFunc)(void *);

struct sceSifClientData
{
    sceSifRpcData rpcd;
    unsigned int command;
    void *buff;
    void *cbuff;
    sceSifEndFunc func;
    void *para;
    struct _sif_serve_data *serve;
};

#define SIF_RPCM_NOWAIT 0x01

extern "C" void sceSifInitRpc(unsigned int mode);
extern "C" int sceSifBindRpc(sceSifClientData *bd, unsigned int request, unsigned int mode);
extern "C" int sceSifCallRpc(sceSifClientData *bd, unsigned int fno, unsigned int mode, void *send, int ssize,
                             void *receive, int rsize, sceSifEndFunc end_function, void *end_param);
extern "C" int sceSifCheckStatRpc(sceSifRpcData *cd);

// The IOP sound module's (IOPAUDIO.IRX) RPC: server 0x65686580, function 0 starts it up (a 16-byte buffer each way,
// whose first word comes back nonzero when it's up) and function 1 swaps the frame's state, CAEAudioHardware's
// requests in a buffer of this layout and the module's state back in another (0x8754C0 and 0x875FC0, 0xAD0 bytes
// each way). Names invented
#define IOP_AUDIO_RPC_SERVER 0x65686580  // name invented
#define IOP_AUDIO_RPC_INIT 0  // name invented
#define IOP_AUDIO_RPC_UPDATE 1  // name invented

#define IOP_AUDIO_NUM_BANK_SLOTS 60  // name invented: the bank slots the module has (the loader's 46 and the rest)
#define IOP_AUDIO_NUM_CHANNELS 48  // name invented: the PS2's physical channels (AE_NUM_PHYSICAL_CHANNELS)
#define IOP_AUDIO_MAX_SOUNDS 400  // name invented: a bank's sounds (SFX_BANK_MAX_SOUNDS, AEBankLoader.h)

// names invented
typedef struct
{
    short Left;
    short Right;
} tIOPAudioChannelVolume;

// Names invented: the requests' meanings (the module's replies are the same fields' state)
typedef struct
{
    short BankSlotBankIDs[IOP_AUDIO_NUM_BANK_SLOTS];  // 0x000: the bank each slot has (or is to load)
    short BankSlotSoundIDs[IOP_AUDIO_NUM_BANK_SLOTS];  // 0x078: a lone sound's, -1 for the whole bank
    short SoundHeadrooms[IOP_AUDIO_MAX_SOUNDS];  // 0x0F0: the headrooms (in hundredths of a dB) of a loaded slot's sounds
    short SoundHeadroomBankSlot;  // 0x410: which slot's, -1 for none
    unsigned int ChannelFrequencies[IOP_AUDIO_NUM_CHANNELS];  // 0x414: 4096 is 1.0
    tIOPAudioChannelVolume ChannelVolumes[IOP_AUDIO_NUM_CHANNELS];  // 0x4D4: negative inverts the phase
    short ChannelPlayTimes[IOP_AUDIO_NUM_CHANNELS];  // 0x594: the start offsets (ms) going, the play times back
    short ChannelBankSlotIDs[IOP_AUDIO_NUM_CHANNELS];  // 0x5F4
    short ChannelSoundIDs[IOP_AUDIO_NUM_CHANNELS];  // 0x654
    unsigned char ChannelStartPercentage[IOP_AUDIO_NUM_CHANNELS];  // 0x6B4: the start offset is a percentage
    tVirtualChannelSettings VirtualChannels;  // 0x6E4: the sounds' lengths and loop start times back
    tBeatInfo BeatInfo;  // 0xA04
    int TrackID;  // 0xAB0
    int NextTrackID;  // 0xAB4
    int PlayingTrackID;  // 0xAB8
    int TrackPlayTime;  // 0xABC: the start offset going
    int TrackLengthMs;  // 0xAC0
    unsigned char bStreamingPaused;  // 0xAC4
    char TrackFlags;  // 0xAC5
} tIOPAudioRPCData;

// the size each RPC transfer is: the SIF DMA's 16-byte units (name invented)
#define IOP_AUDIO_RPC_DATA_SIZE ((sizeof(tIOPAudioRPCData) + 15) & ~15)
