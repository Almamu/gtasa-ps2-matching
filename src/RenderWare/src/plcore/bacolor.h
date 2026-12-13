#ifndef RW_BACOLOR_H
#define RW_BACOLOR_H

#include <rwcore.h>

/* functions (defined in bacolor.c) that other files use, not in the SDK's headers */
void *_rwColorOpen(void *instance, RwInt32 offset, RwInt32 size);
void *_rwColorClose(void *instance, RwInt32 offset, RwInt32 size);

#endif /* RW_BACOLOR_H */
