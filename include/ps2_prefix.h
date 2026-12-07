/* Prefixed onto every unit Metrowerks compiles (-prefix, tools/build.py): maps the MSVC extensions the PC
   version's sources use onto what the PS2 compiler has, so the shared sources compile unchanged. */
#ifndef PS2_PREFIX_H
#define PS2_PREFIX_H

#define GTA_PS2 1

#define __int64 long long
#define __forceinline inline
#define __inline inline
#define __cdecl
#define __stdcall
#define __fastcall
#define __thiscall
#define __declspec(x)

/* what the PC version got from the Windows headers */
#ifndef NULL
#define NULL 0
#endif

/* MSVC's case-insensitive compares, which the PC version calls by these names */
#ifdef __cplusplus
extern "C" {
#endif
int stricmp(const char *, const char *);
int strnicmp(const char *, const char *, unsigned int);
#ifdef __cplusplus
}
#endif
#define _stricmp stricmp
#define _strnicmp strnicmp

/* gcc keywords in the SDK's newlib headers */
#define __extension__

#endif
