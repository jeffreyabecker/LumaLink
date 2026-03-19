#pragma once

namespace PicoLED::Test
{

using UnityHook = void (*)();

void setActiveUnityHooks(UnityHook setUpHook, UnityHook tearDownHook);

template <typename EntryPoint>
int runConsolidatedSuite(UnityHook setUpHook, UnityHook tearDownHook, EntryPoint entryPoint)
{
    setActiveUnityHooks(setUpHook, tearDownHook);
    return entryPoint();
}

template <typename EntryPoint>
int runConsolidatedSuite(UnityHook setUpHook, UnityHook tearDownHook, EntryPoint entryPoint, int argc, char** argv)
{
    setActiveUnityHooks(setUpHook, tearDownHook);
    return entryPoint(argc, argv);
}

} // namespace PicoLED::Test

extern "C" void setUp();
extern "C" void tearDown();