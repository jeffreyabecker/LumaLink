# LumaLink Test Layout

Top-level folders under `test/` represent root-owned test lanes and shared harness support:

- `test/test_native/` consolidated host lane root containing the harness plus explicit `app/` and `integration/` subfolders
- `test/test_native/app/` app-owned and kernel-owned native host suites
- `test/test_native/integration/` cross-module integration suites and temporary holdouts
- `test/test_smoke/` device smoke lane
- `test/test_smoke_native/` native smoke lane
- `test/native/include/` shared native-host shims
- `test/support/include/` shared suite support and fixtures

Module-owned native host tests should live beside the owning module under `modules/<name>/tests/native/` and be declared through `TEST_SOURCE_ROOTS` in that module's `Module.cmake`.

The CMake native test target now combines:

- root-owned suites from `test/test_native/`
- selected module-owned suites from `modules/<name>/tests/native/`
- a generated consolidated suite registry consumed by `test/test_native/test_main.cpp`

Keep `test/test_native/` focused on code that is genuinely app-owned or spans multiple modules. Do not use it as the default home for module-local behavior tests.