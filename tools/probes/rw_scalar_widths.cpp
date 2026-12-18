/* Compile with both PS2 compilers: these widths are part of the RenderWare ABI. */
#include <rwcore.h>

typedef char RwInt64Width[(sizeof(RwInt64) == 8) ? 1 : -1];
typedef char RwUInt64Width[(sizeof(RwUInt64) == 8) ? 1 : -1];
typedef char RwInt128Width[(sizeof(RwInt128) == 16) ? 1 : -1];
typedef char RwUInt128Width[(sizeof(RwUInt128) == 16) ? 1 : -1];
