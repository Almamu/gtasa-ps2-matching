typedef void (*StaticInitializer)();

// Metrowerks' runtime (its StaticInitializers.cp, linked before __ptmf.c and this file)
extern "C" void __initialize_cpp_rts_overlay(StaticInitializer *begin, StaticInitializer *end, void *exceptionsBegin,
    void *exceptionsEnd);
extern "C" StaticInitializer __static_init[];
extern "C" StaticInitializer __static_init_end[];
extern "C" char __exception_table_start__[];
extern "C" char __exception_table_end__[];

void InitialiseGlobalObjects()
{
    __initialize_cpp_rts_overlay(__static_init, __static_init_end,
        __exception_table_start__, __exception_table_end__);
}
