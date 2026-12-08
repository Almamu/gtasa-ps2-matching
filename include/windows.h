// Not Windows: the PS2 has no Win32. The PC sources' shared headers declare PC-only classes (DirectSound's channels,
// DirectInput's pad, Win32 threads and files) with Win32 types as members, and most of the game reaches them through
// Frontend.h and the audio engine's headers. This declares those types (with Win32's sizes) so the files compile;
// the PC-only code itself is never the PS2's, so nothing that uses these will match.
#pragma once

#include <stddef.h>

typedef unsigned long DWORD;
typedef unsigned short WORD;
typedef unsigned char BYTE;
typedef int BOOL;
typedef unsigned int UINT;
typedef long LONG;
typedef unsigned long ULONG;
typedef long HRESULT;
typedef void *HANDLE;
typedef void *LPVOID;
typedef const char *LPCSTR;
typedef char *LPSTR;
typedef char CHAR;
typedef char TCHAR;
typedef wchar_t WCHAR;
typedef void *HWND;
typedef void *HINSTANCE;
typedef void *HMODULE;
typedef DWORD *LPDWORD;

#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define WINAPI
#define STDMETHODCALLTYPE
#define E_NOTIMPL ((HRESULT)0x80004001L)
#define S_OK ((HRESULT)0)
#define INFINITE 0xFFFFFFFF

typedef union _LARGE_INTEGER
{
    struct
    {
        DWORD LowPart;
        LONG HighPart;
    } u;
    long long QuadPart;
} LARGE_INTEGER;

typedef union _ULARGE_INTEGER
{
    struct
    {
        DWORD LowPart;
        DWORD HighPart;
    } u;
    unsigned long long QuadPart;
} ULARGE_INTEGER;

typedef struct _SYSTEMTIME
{
    WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
} SYSTEMTIME;

typedef struct _FILETIME
{
    DWORD dwLowDateTime, dwHighDateTime;
} FILETIME;

typedef struct _CRITICAL_SECTION
{
    void *DebugInfo;
    LONG LockCount, RecursionCount;
    HANDLE OwningThread, LockSemaphore;
    DWORD SpinCount;
} CRITICAL_SECTION;

typedef struct _GUID
{
    DWORD Data1;
    WORD Data2, Data3;
    BYTE Data4[8];
} GUID;
typedef GUID IID;
typedef const IID &REFIID;
typedef const GUID &REFGUID;

typedef struct tagRECT
{
    LONG left, top, right, bottom;
} RECT;

typedef struct tagPOINT
{
    LONG x, y;
} POINT;

typedef struct tagSTATSTG STATSTG;

// COM's interfaces: the PC classes derive from IStream and call DirectX's through them
struct IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppvObject) = 0;
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;
    virtual ULONG STDMETHODCALLTYPE Release() = 0;
};

struct IStream : public IUnknown
{
    virtual HRESULT STDMETHODCALLTYPE Read(void *pv, ULONG cb, ULONG *pcbRead) = 0;
    virtual HRESULT STDMETHODCALLTYPE Write(const void *pv, ULONG cb, ULONG *pcbWritten) = 0;
    virtual HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER dlibMove, DWORD dwOrigin, ULARGE_INTEGER *plibNewPosition) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetSize(ULARGE_INTEGER libNewSize) = 0;
    virtual HRESULT STDMETHODCALLTYPE CopyTo(IStream *pstm, ULARGE_INTEGER cb, ULARGE_INTEGER *pcbRead,
                                             ULARGE_INTEGER *pcbWritten) = 0;
    virtual HRESULT STDMETHODCALLTYPE Commit(DWORD grfCommitFlags) = 0;
    virtual HRESULT STDMETHODCALLTYPE Revert() = 0;
    virtual HRESULT STDMETHODCALLTYPE LockRegion(ULARGE_INTEGER libOffset, ULARGE_INTEGER cb, DWORD dwLockType) = 0;
    virtual HRESULT STDMETHODCALLTYPE UnlockRegion(ULARGE_INTEGER libOffset, ULARGE_INTEGER cb, DWORD dwLockType) = 0;
    virtual HRESULT STDMETHODCALLTYPE Stat(STATSTG *pstatstg, DWORD grfStatFlag) = 0;
    virtual HRESULT STDMETHODCALLTYPE Clone(IStream **ppstm) = 0;
};
