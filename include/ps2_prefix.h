/* Prefixed onto every unit Metrowerks compiles (-prefix, the Makefile's MWCC_COMMON_FLAGS): maps the MSVC extensions the PC
   version's sources use onto what the PS2 compiler has, so the shared sources compile unchanged. */
#ifndef PS2_PREFIX_H
#define PS2_PREFIX_H

#define GTA_PS2 1

/* the PS2 build's plain char is unsigned (-char unsigned): BreakableStreamRead, ProcObjectMan_c::LoadDataFile and
   CMenuSystem::ActivateItems test char strings' first characters with lbu */
#pragma unsigned_char on

/* and without C++ exceptions: a new-expression keeps the constructor's return value (CFileLoader::LoadCollisionFile,
   3c7b3c: move $s4, $v0 after CColModel's constructor), which Metrowerks does only with exceptions off */
#pragma exceptions off

/* and without static objects' destructors: the game registers none (no __register_global_object in its code), a
   function's static object (CAEGlobalWeaponAudioEntity::ServiceAmbientGunFire's CPhysical, 598490) included */
#pragma no_static_dtors on

/* and without run-time type information: every vtable's first word is 0 where Metrowerks puts the class's
   __RTTI__ descriptor (__vt__14CAEAudioEntity at 663050), and the game has no descriptors */
#pragma RTTI off

/* the EE's quadwords as CodeWarrior's own PS2 prefix (PREFIX_PS2.h) types them for the SDK's headers, whose
   eetypes.h has them only for gcc */
typedef signed __int128 long128;
typedef unsigned __int128 u_long128;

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

/* MSVC's case-insensitive compares, which the PC version calls by these names: the PS2 calls newlib's */
#ifdef __cplusplus
extern "C" {
#endif
int strcasecmp(const char *, const char *);
int strncasecmp(const char *, const char *, unsigned int);
#ifdef __cplusplus
}
#endif
#define stricmp strcasecmp
#define strnicmp strncasecmp
#define _stricmp strcasecmp
#define _strnicmp strncasecmp

/* gcc keywords in the SDK's newlib headers */
#define __extension__

#endif
