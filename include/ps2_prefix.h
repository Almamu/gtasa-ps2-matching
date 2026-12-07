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

#endif
