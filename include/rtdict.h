/* RenderWare Graphics 3.6: our own header for the PS2 build, filled in as the game needs it. */
#ifndef RTDICT_H
#define RTDICT_H

#include "rpworld.h"

/* the toolkit's dictionaries (the UV animation plugin keeps its animations in one): only as pointers */
typedef struct RtDict RtDict;
typedef struct RtDictSchema RtDictSchema;
extern RtDict *RtDictSchemaStreamReadDict(RtDictSchema *schema, RwStream *stream);
extern RtDictSchema *RtDictSchemaSetCurrentDict(RtDictSchema *schema, RtDict *dict);
extern RtDict *RtDictSchemaGetCurrentDict(RtDictSchema *schema);
extern RwBool RtDictDestroy(RtDict *dict);

#endif
