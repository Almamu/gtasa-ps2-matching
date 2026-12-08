/* <stddef.h> for Metrowerks: the EE has 32-bit pointers (gcc's falls back to `unsigned long` for size_t, which
   changes C++ mangled names). */
#ifndef STDDEF_H
#define STDDEF_H

typedef unsigned int size_t;
typedef int ptrdiff_t;
/* MSVC's <stddef.h> has these too, which the PC sources rely on */
#ifndef _UINTPTR_T_DEFINED
#define _UINTPTR_T_DEFINED
typedef signed int intptr_t;
typedef unsigned int uintptr_t;
#endif
#ifndef __cplusplus
typedef unsigned short wchar_t;
#endif
#ifndef NULL
#define NULL 0
#endif
#define offsetof(type, member) ((size_t) & (((type *)0)->member))

#endif
