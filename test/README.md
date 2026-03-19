# PicoLED Test Layout

Folder naming follows the architecture tracks so host and device coverage stay easy to map back to the backlog:

- `test/test_a1_*` hardware manager resources and platform composition seams
- `test/test_a2_*` configuration and CQRS control core
- `test/test_a3_*` output runtime
- `test/test_a4_*` rendering, effects, palettes
- `test/test_a5_*` control adapters
- `test/test_a6_*` web and HTTP contracts
- `test/test_a7_*` module ecosystem
- `test/test_a8_*` diagnostics and observability
- `test/test_a9_*` build, test, and delivery contracts
- `test/test_smoke*` smoke suites that validate the lane itself

Native PlatformIO execution is consolidated to avoid recompiling the full app for every architecture-track suite:

- `test/test_native_control/` wraps the `test_a1_*`, `test_a2_*`, `test_a3_*`, `test_a5_*`, `test_a6_*`, and `test_a8_*` native suites into one executable.
- `test/test_native_render/` wraps the `test_a4_*` native suites into one executable.
- `test/test_smoke_native/` remains a standalone lane smoke suite.

The original `test/test_a*` folders remain the source-of-truth for suite bodies. The consolidated native runners include those `test_main.cpp` files through thin wrappers so individual test logic stays isolated while PlatformIO only performs a few full app compilations.