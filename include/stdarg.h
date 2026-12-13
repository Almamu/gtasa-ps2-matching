/* Minimal PS2 stdarg support for integer and pointer arguments in eight-byte slots. */
#ifndef STDARG_H
#define STDARG_H

typedef char *va_list;
#if defined(__GNUC__) && __GNUC__ == 2 && defined(__R5900__) && defined(__mips_eabi)
/* EE GCC points past the argument-register save area. Skip only the registers used by named arguments. */
#define va_start(ap, last) \
    ((ap) = (va_list)__builtin_next_arg(last) - \
        (__builtin_args_info(2) < 8 ? (8 - __builtin_args_info(2)) * 8 : 0))
#else
#define va_start(ap, last) ((ap) = (va_list)__builtin_next_arg(last))
#endif
#define __va_slot(type) ((sizeof(type) + 7) & ~7)
#define va_arg(ap, type) (*(type *)(((ap) += __va_slot(type)) - __va_slot(type)))
#define va_end(ap) ((void)0)
#define va_copy(dst, src) ((dst) = (src))

#endif
