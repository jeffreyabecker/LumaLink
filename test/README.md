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

Each suite should live in its own folder and expose a `test_main.cpp` entry point.