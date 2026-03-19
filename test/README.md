# PicoLED Test Layout

Top-level folders under `test/` should represent actual PlatformIO test suites:

- `test/test_native_control/` native consolidated control/runtime lane
- `test/test_native_render/` native consolidated rendering lane
- `test/test_smoke/` device smoke lane
- `test/test_smoke_native/` native smoke lane

Native PlatformIO execution is consolidated to avoid recompiling the full app for every architecture-track suite:

- `test/test_native_control/` inlines the former `test_a1_*`, `test_a2_*`, `test_a3_*`, `test_a5_*`, `test_a6_*`, and `test_a8_*` suite bodies into one executable.
- `test/test_native_render/` inlines the former `test_a4_*` suite bodies into one executable.
- `test/test_smoke_native/` remains a standalone lane smoke suite.

The consolidated native runner files now contain the legacy suite bodies directly, so there is no separate source-only test tree left to maintain.