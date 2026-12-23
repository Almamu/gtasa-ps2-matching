#include "Game/Core/Pad.h"
#include "Game/RwStuff/MemoryMgr.h"

struct MoviePlaybackWork;

struct MoviePlayerMemory
{
    unsigned char displayBuffers[0x800];
    int countVblanks;
    int vblankCount;
    int frameComplete;
    int oddField;
    int displayError;
    unsigned char playbackBuffers[0x672F40 - 0x814];
    int videoThread;
    int defaultThread;
    unsigned char decoderWork[0x673030 - 0x672F48];
    int endImageHandler;
    int vblankHandler;
    unsigned char audioWork[0x6730AC - 0x673038];
    int useAudio;
    int playbackFlags;
    char version[4];
    unsigned char drawState[0x673300 - 0x6730B8];
};

MoviePlaybackWork *gMoviePlaybackWork;  // (in main's .sbss)

extern "C" char *strcpy(char *, const char *);
extern "C" void sceSifInitRpc(unsigned int);
extern "C" int sceSifInitIopHeap();
extern "C" void sceGsResetPath();
extern "C" void sceDmaReset(int);
extern "C" int sceGsResetGraph(short, short, short, short);
extern "C" void clearGsMem(int, int, int, int, int);
extern "C" int sceGsSetDefDBuff(void *, short, short, short, short, short, short);
extern "C" void FlushCache(int);
extern "C" int sceMpegInit(void);
extern "C" int sceSdRemoteInit();
extern "C" int sceSdRemote(int, int, ...);

static inline MoviePlayerMemory *moviePlayerMemory()
{
    return reinterpret_cast<MoviePlayerMemory *>(gMoviePlaybackWork);
}

// Descriptive names for the game-specific player entry points and allocation helpers.
// 0x899F70: name invented.
extern "C" void allocateMoviePlayerWork()
{
    const unsigned int dmaAlignment = 64;
    gMoviePlaybackWork = static_cast<MoviePlaybackWork *>(
        CMemoryMgr::MallocAlign(sizeof(MoviePlayerMemory), dmaAlignment, 0));
    moviePlayerMemory()->countVblanks = 0;
    moviePlayerMemory()->vblankCount = 0;
    moviePlayerMemory()->frameComplete = 0;
    moviePlayerMemory()->oddField = 0;
    moviePlayerMemory()->displayError = 0;
    moviePlayerMemory()->useAudio = 1;
    strcpy(moviePlayerMemory()->version, "1.2");
    moviePlayerMemory()->playbackFlags = 0;
}

// 0x89A000: name invented.
extern "C" void freeMoviePlayerWork()
{
    CMemoryMgr::FreeAlign(gMoviePlaybackWork);
}

// 0x89A010: name invented.
extern "C" void initializeMoviePlayer()
{
    const int displayWidth = 640;
    const int displayHeight = 480;
    const unsigned int movieDrawBufferOffset = 0x6730C0;

    allocateMoviePlayerWork();
    sceSifInitRpc(0);
    sceSifInitIopHeap();
    sceGsResetPath();
    sceDmaReset(1);
    sceGsResetGraph(0, 1, 3, 1);
    clearGsMem(0, 0, 0, displayWidth, displayHeight);
    sceGsSetDefDBuff(reinterpret_cast<unsigned char *>(gMoviePlaybackWork) + movieDrawBufferOffset,
        0, displayWidth, displayHeight / 2, 0, 0, 1);
    FlushCache(0);
    sceMpegInit();
    sceSdRemoteInit();
    sceSdRemote(1, 0x8000, 0);
}

// 0x89A0D0: name invented.
extern "C" void shutdownMoviePlayer()
{
    freeMoviePlayerWork();
}

struct VideoDecoder;
struct MovieReadRing;
struct MovieStreamFile;

void MakeCdFileName(char *, const char *);
extern "C" int printf(const char *, ...);
extern "C" void initAll(const char *);
extern "C" int readMpeg(VideoDecoder *, MovieReadRing *, MovieStreamFile *, bool, int);
extern "C" void termAll();
int gMovieDecodeCount;  // (in main's .sbss)

// 0x89A0E0: name invented.
extern "C" void playMovie(const char *filename, bool canSkip, int skipAfterBytes)
{
    char path[128];
    MakeCdFileName(path, filename);
    printf("========================== decode MPEG2 ============= %d ===========\n", gMovieDecodeCount++);
    initAll(path);
    unsigned char *work = reinterpret_cast<unsigned char *>(gMoviePlaybackWork);
    readMpeg(reinterpret_cast<VideoDecoder *>(work + 0x672F80),
        reinterpret_cast<MovieReadRing *>(work + 0x58FF00),
        reinterpret_cast<MovieStreamFile *>(work + 0x672F48), canSkip, skipAfterBytes);
    termAll();
    CPad::GetPad(0)->Clear(false, true);
}

struct AudioDecoder;
struct VideoOutputBuffer;

struct MovieReadRing
{
    unsigned char data[0x50000];
    int put;
    int count;
    int size;
};

struct sceCdlFILE
{
    unsigned int lsn;
    unsigned int size;
    char name[16];
    unsigned char date[8];
    unsigned int flag;
};

struct MovieStreamFile
{
    int isOnCD;
    int size;
    sceCdlFILE record;
};

extern "C" int readBufBeginPut(MovieReadRing *, unsigned char **);
extern "C" int readBufEndPut(MovieReadRing *, int);
extern "C" int readBufBeginGet(MovieReadRing *, unsigned char **);
extern "C" int readBufEndGet(MovieReadRing *, int);
extern "C" int strFileRead(MovieStreamFile *, void *, int);
/* sceMpegDemuxPssRing (demux_controls.c), declared with the player's own types */
extern "C" int sceMpegDemuxPssRing(VideoDecoder *, unsigned char *, int, MovieReadRing *, int);
extern "C" void switchThread();
extern "C" void proceedAudio();
extern "C" unsigned int videoDecGetState(VideoDecoder *);
extern "C" unsigned int videoDecSetState(VideoDecoder *, unsigned int);
extern "C" int videoDecFlush(VideoDecoder *);
extern "C" int videoDecIsFlushed(VideoDecoder *);
extern "C" int voBufIsFull(VideoOutputBuffer *);
extern "C" void audioDecResume(AudioDecoder *);
extern "C" void audioDecReset(AudioDecoder *);
extern "C" void changeMasterVolume(unsigned int);
extern "C" void changeInputVolume(unsigned int);
extern "C" void startDisplay(int);
extern "C" void endDisplay();

extern "C" int isAudioOK();
extern "C" int readMpeg(VideoDecoder *video, MovieReadRing *ring, MovieStreamFile *file,
    bool canSkip, int skipAfterBytes)
{
    const int readSize = 64 * 1024;
    const int abortState = 1;
    const int endState = 3;
    const int endCodeSize = 4;
    int displayStarted = 0;
    bool reading = true;
    int fileRemaining = file->size;
    int streamRemaining = file->size;
    skipAfterBytes = fileRemaining - skipAfterBytes;

    while (reading == true && streamRemaining > endCodeSize && videoDecGetState(video) != endState)
    {
        CPad::UpdatePads();
        if (!canSkip && streamRemaining < skipAfterBytes)
            canSkip = true;
        if (canSkip && CPad::GetPad(0)->ButtonCrossJustDown())
        {
            changeMasterVolume(0);
            changeInputVolume(0);
            reading = false;
            videoDecSetState(video, abortState);
        }

        unsigned char *put;
        int available = readBufBeginPut(ring, &put);
        if (fileRemaining > 0 && available >= readSize)
        {
            int read = strFileRead(file, put, readSize);
            readBufEndPut(ring, read);
            fileRemaining -= read;
        }

        switchThread();
        unsigned char *get;
        available = readBufBeginGet(ring, &get);
        if (available > 0)
        {
            int consumed = sceMpegDemuxPssRing(video, get, available, ring, ring->size);
            readBufEndGet(ring, consumed);
            streamRemaining -= consumed;
        }

        proceedAudio();
        if (!displayStarted && voBufIsFull(reinterpret_cast<VideoOutputBuffer *>(
            reinterpret_cast<unsigned char *>(gMoviePlaybackWork) + 0x673094)) && isAudioOK())
        {
            startDisplay(1);
            if (moviePlayerMemory()->useAudio)
                audioDecResume(reinterpret_cast<AudioDecoder *>(reinterpret_cast<unsigned char *>(gMoviePlaybackWork) + 0x673038));
            displayStarted = 1;
        }
    }

    while (!videoDecFlush(video))
        switchThread();
    while (!videoDecIsFlushed(video) && videoDecGetState(video) != endState)
        switchThread();

    endDisplay();
    if (moviePlayerMemory()->useAudio)
        audioDecReset(reinterpret_cast<AudioDecoder *>(reinterpret_cast<unsigned char *>(gMoviePlaybackWork) + 0x673038));
    return 1;
}

extern "C" int audioDecIsPreset(AudioDecoder *);

extern "C" void readBufDelete(MovieReadRing *);

extern "C" void voBufDelete(VideoOutputBuffer *);

extern "C" int TerminateThread(int thread);

extern "C" int DeleteThread(int thread);

extern "C" int DisableDmac(int channel);

extern "C" int RemoveDmacHandler(int channel, int handler);

extern "C" int DisableIntc(int interrupt);

extern "C" int RemoveIntcHandler(int interrupt, int handler);

extern "C" int videoDecDelete(VideoDecoder *);

extern "C" int audioDecDelete(AudioDecoder *);

extern "C" int strFileClose(MovieStreamFile *);

extern "C" int RotateThreadReadyQueue(int priority);

extern "C" void switchThread()
{
    const int defaultThreadPriority = 2;
    RotateThreadReadyQueue(defaultThreadPriority);
}

extern "C" int isAudioOK()
{
    if (moviePlayerMemory()->useAudio)
    {
        const unsigned int audioDecoderOffset = 0x673038;
        return audioDecIsPreset(reinterpret_cast<AudioDecoder *>(
            reinterpret_cast<unsigned char *>(gMoviePlaybackWork) + audioDecoderOffset));
    }
    return 1;
}

struct MovieThreadParam
{
    int status;
    void (*entry)(void *);
    void *stack;
    int stackSize;
    void *gpReg;
    int initPriority;
    int currentPriority;
    unsigned int attr;
    unsigned int option;
    int waitType;
    int waitId;
    int wakeupCount;
};

struct VideoTimestamp;
struct VideoOutputFrame;
struct VideoOutputTag;
struct MpegDecoder;
struct MpegStreamPacket;
typedef int (*MovieMpegCallback)(MpegDecoder *, MpegStreamPacket *, void *);

extern "C" int _gp;
extern "C" void readBufCreate(MovieReadRing *);
extern "C" int videoDecCreate(VideoDecoder *, unsigned char *, int, void *, void *, int, VideoTimestamp *, int);
extern "C" int audioDecCreate(AudioDecoder *, unsigned char *, int, int);
extern "C" int videoDecSetStream(VideoDecoder *, int, int, MovieMpegCallback, void *);
extern "C" int videoCallback(MpegDecoder *, MpegStreamPacket *, void *);
extern "C" int pcmCallback(MpegDecoder *, MpegStreamPacket *, void *);
extern "C" void voBufCreate(VideoOutputBuffer *, VideoOutputFrame *, VideoOutputTag *, int);
extern "C" void defMain(void *);
extern "C" void videoDecMain(void *);
extern "C" int CreateThread(MovieThreadParam *);
extern "C" int StartThread(int, void *);
extern "C" int strFileOpen(MovieStreamFile *, const char *);
extern "C" int AddIntcHandler(int, int (*)(int), int);
extern "C" int AddDmacHandler(int, int (*)(int), int);
extern "C" int EnableIntc(int);
extern "C" int EnableDmac(int);
extern "C" int onMovieVBlank(int);
extern "C" int onMovieImageComplete(int);

static inline unsigned char *movieWorkBytes()
{
    return reinterpret_cast<unsigned char *>(gMoviePlaybackWork);
}

extern "C" void initAll(const char *filename)
{
    const int moviePriority = 2;
    const int gifChannel = 2;
    const int vblankInterrupt = 2;
    const int defaultStackSize = 0x800;
    const int videoStackSize = 0x4000;
    const int streamVideo = 0;
    const int streamPcm = 2;
    const int outputFrames = 2;
    MovieThreadParam thread;

    *reinterpret_cast<volatile unsigned int *>(0x1000E000) |= 3;
    *reinterpret_cast<volatile unsigned int *>(0x1000E010) = 1 << gifChannel;

    readBufCreate(reinterpret_cast<MovieReadRing *>(movieWorkBytes() + 0x58FF00));
    videoDecCreate(reinterpret_cast<VideoDecoder *>(movieWorkBytes() + 0x672F80),
        movieWorkBytes() + 0x3C5500, 0x1CA200, movieWorkBytes() + 0x5EBF40,
        movieWorkBytes() + 0x3C44C0, 256, reinterpret_cast<VideoTimestamp *>(movieWorkBytes() + 0x66FF40), 512);
    audioDecCreate(reinterpret_cast<AudioDecoder *>(movieWorkBytes() + 0x673038), movieWorkBytes() + 0x5DFF40,
        0xC000, 0x6000);

    videoDecSetStream(reinterpret_cast<VideoDecoder *>(movieWorkBytes() + 0x672F80), streamVideo, 0,
        videoCallback, movieWorkBytes() + 0x58FF00);
    if (moviePlayerMemory()->useAudio)
        videoDecSetStream(reinterpret_cast<VideoDecoder *>(movieWorkBytes() + 0x672F80), streamPcm, 0,
            pcmCallback, movieWorkBytes() + 0x58FF00);

    unsigned int frameData = reinterpret_cast<unsigned int>(movieWorkBytes() + 0x840);
    voBufCreate(reinterpret_cast<VideoOutputBuffer *>(movieWorkBytes() + 0x673094),
        reinterpret_cast<VideoOutputFrame *>((frameData & 0x0FFFFFFF) | 0x20000000),
        reinterpret_cast<VideoOutputTag *>(movieWorkBytes() + 0x32A840), outputFrames);

    thread.entry = defMain;
    thread.stack = movieWorkBytes() + 0x58F700;
    thread.stackSize = defaultStackSize;
    thread.initPriority = moviePriority;
    thread.gpReg = &_gp;
    thread.option = 0;
    int defaultThread = CreateThread(&thread);
    moviePlayerMemory()->defaultThread = defaultThread;
    StartThread(moviePlayerMemory()->defaultThread, 0);

    thread.entry = videoDecMain;
    thread.stack = movieWorkBytes() + 0x66BF40;
    thread.stackSize = videoStackSize;
    thread.initPriority = moviePriority;
    thread.gpReg = &_gp;
    thread.option = 0;
    int videoThread = CreateThread(&thread);
    moviePlayerMemory()->videoThread = videoThread;
    StartThread(moviePlayerMemory()->videoThread, movieWorkBytes() + 0x672F80);

    while (!strFileOpen(reinterpret_cast<MovieStreamFile *>(movieWorkBytes() + 0x672F48), filename))
        printf("Can't Open file %s\n", filename);

    int vblankHandler = AddIntcHandler(vblankInterrupt, onMovieVBlank, 0);
    moviePlayerMemory()->vblankHandler = vblankHandler;
    EnableIntc(vblankInterrupt);
    int endImageHandler = AddDmacHandler(gifChannel, onMovieImageComplete, 0);
    moviePlayerMemory()->endImageHandler = endImageHandler;
    EnableDmac(gifChannel);
}

extern "C" void termAll()
{
    const int gifDmaChannel = 2;
    const int vblankInterrupt = 2;
    readBufDelete(reinterpret_cast<MovieReadRing *>(reinterpret_cast<unsigned char *>(gMoviePlaybackWork) + 0x58FF00));
    voBufDelete(reinterpret_cast<VideoOutputBuffer *>(reinterpret_cast<unsigned char *>(gMoviePlaybackWork) + 0x673094));
    TerminateThread(moviePlayerMemory()->videoThread);
    DeleteThread(moviePlayerMemory()->videoThread);
    TerminateThread(moviePlayerMemory()->defaultThread);
    DeleteThread(moviePlayerMemory()->defaultThread);
    DisableDmac(gifDmaChannel);
    RemoveDmacHandler(gifDmaChannel, moviePlayerMemory()->endImageHandler);
    DisableIntc(vblankInterrupt);
    RemoveIntcHandler(vblankInterrupt, moviePlayerMemory()->vblankHandler);

    videoDecDelete(reinterpret_cast<VideoDecoder *>(reinterpret_cast<unsigned char *>(gMoviePlaybackWork) + 0x672F80));
    audioDecDelete(reinterpret_cast<AudioDecoder *>(reinterpret_cast<unsigned char *>(gMoviePlaybackWork) + 0x673038));
    strFileClose(reinterpret_cast<MovieStreamFile *>(reinterpret_cast<unsigned char *>(gMoviePlaybackWork) + 0x672F48));
}
