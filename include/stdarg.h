/* <stdarg.h> for Metrowerks (gcc's uses gcc builtins). __builtin_next_arg is Metrowerks' own: the address after the
   last named argument, the argument registers spilled to the stack in 8-byte slots. va_arg's stepping is UNVERIFIED. */
#ifndef STDARG_H
#define STDARG_H

typedef char *va_list;
#define va_start(ap, last) ((ap) = (va_list)__builtin_next_arg(last))
#define __va_slot(type) ((sizeof(type) + 7) & ~7)
#define va_arg(ap, type) (*(type *)(((ap) += __va_slot(type)) - __va_slot(type)))
#define va_end(ap) ((void)0)
#define va_copy(dst, src) ((dst) = (src))

#endif
