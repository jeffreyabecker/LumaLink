#pragma once

namespace lumalink::test
{

using UnityHook = void (*)();

inline UnityHook ActiveSetUpHook = nullptr;
inline UnityHook ActiveTearDownHook = nullptr;

inline void setActiveUnityHooks(UnityHook setUpHook, UnityHook tearDownHook)
{
    ActiveSetUpHook = setUpHook;
    ActiveTearDownHook = tearDownHook;
}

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

} // namespace lumalink::test