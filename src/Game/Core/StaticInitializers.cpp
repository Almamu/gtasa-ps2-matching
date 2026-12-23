typedef void (*StaticInitializer)();

extern "C" void __initialize_cpp_rts_overlay(StaticInitializer *begin, StaticInitializer *end,
    void *exceptionsBegin, void *exceptionsEnd);
extern "C" StaticInitializer __static_init[];
extern "C" StaticInitializer __static_init_end[];
extern "C" char __exception_table_start__[];
extern "C" char __exception_table_end__[];

#pragma auto_inline on
static void CallStaticInitializers(StaticInitializer *begin, StaticInitializer *end)
{
    for (; begin < end; ++begin)
    {
        StaticInitializer initializer = *begin;
        initializer();
    }
}

// not inlined into InitialiseGlobalObjects, which follows it (556790)
#pragma auto_inline off
extern "C" void __initialize_cpp_rts_overlay(StaticInitializer *begin, StaticInitializer *end,
    void *exceptionsBegin, void *exceptionsEnd)
{
    CallStaticInitializers(begin, end);
}

void InitialiseGlobalObjects()
{
    __initialize_cpp_rts_overlay(__static_init, __static_init_end,
        __exception_table_start__, __exception_table_end__);
}
