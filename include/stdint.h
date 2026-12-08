#ifndef STDINT_H
#define STDINT_H

/* Minimal <stdint.h> for Metrowerks until the PS2 SDK's own headers are set up (the compilers ship without
   headers). EE: int is 32 bits, long 32 (EABI64 with 32-bit pointers), long long 64. */
typedef signed char int8_t;
typedef unsigned char uint8_t;
typedef signed short int16_t;
typedef unsigned short uint16_t;
typedef signed int int32_t;
typedef unsigned int uint32_t;
typedef signed long long int64_t;
typedef unsigned long long uint64_t;
#ifndef _UINTPTR_T_DEFINED
#define _UINTPTR_T_DEFINED
typedef signed int intptr_t;
typedef unsigned int uintptr_t;
#endif

#endif
