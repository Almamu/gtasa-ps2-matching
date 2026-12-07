/* RenderWare 3.6 functions decompiled by hand, to identify the compiler Criterion built RW with
 * (tools/try-compilers.py, docs/compiler.md). Names from RW's public API; layouts from the code.
 *
 *   python tools/try-compilers.py tools/probes/rw_probe.c func_00338D10=0x338D10 func_00338458=0x338458 \
 *       func_00338498=0x338498 --compilers 'ee-gcc*'
 */

typedef struct PluginEntry {
    int offset;                     /* 0x00 */
    int size;                       /* 0x04 */
    unsigned int pluginID;          /* 0x08 */
    void *readCB;                   /* 0x0C */
    void *writeCB;                  /* 0x10 */
    void *getSizeCB;                /* 0x14 */
    void *alwaysCB;                 /* 0x18 */
    char pad[0x30 - 0x1C];
    struct PluginEntry *next;       /* 0x30 */
} PluginEntry;

typedef struct PluginRegistry {
    int sizeOfStruct, origSizeOfStruct, maxSizeOfStruct, staticAlloc;
    PluginEntry *firstRegEntry;     /* 0x10 */
} PluginRegistry;

/* 0x338D10: _rwPluginRegistryGetPluginOffset */
int func_00338D10(const PluginRegistry *reg, unsigned int pluginID) {
    const PluginEntry *entry = reg->firstRegEntry;
    while (entry) {
        if (entry->pluginID == pluginID)
            return entry->offset;
        entry = entry->next;
    }
    return -1;
}

/* 0x338458: _rwPluginRegistryAddPluginStream */
int func_00338458(PluginRegistry *reg, unsigned int pluginID, void *readCB, void *writeCB, void *getSizeCB) {
    PluginEntry *entry = reg->firstRegEntry;
    while (entry && entry->pluginID != pluginID)
        entry = entry->next;
    if (entry) {
        entry->readCB = readCB;
        entry->writeCB = writeCB;
        entry->getSizeCB = getSizeCB;
        return entry->offset;
    }
    return -1;
}

/* 0x338498: _rwPluginRegistryAddPlgnStrmlwysCB */
int func_00338498(PluginRegistry *reg, unsigned int pluginID, void *alwaysCB) {
    PluginEntry *entry = reg->firstRegEntry;
    while (entry && entry->pluginID != pluginID)
        entry = entry->next;
    if (entry) {
        entry->alwaysCB = alwaysCB;
        return entry->offset;
    }
    return -1;
}
