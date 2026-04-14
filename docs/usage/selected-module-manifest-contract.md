# Selected-Module Manifest Contract

## What It Is

The **selected-module manifest** is a per-target JSON artifact that `cmake/ModuleMetadata.cmake` emits at configure time.  One manifest is produced for each active build profile: `native_app`, `native_tests`, and `pico2w`.

**Output path (relative to repository root):**

```
.out/build/<preset>/generated/<target>/module/module-selection.generated.json
```

For example:

```
.out/build/windows-msvc-debug/generated/native_app/module/module-selection.generated.json
.out/build/windows-msvc-debug/generated/native_tests/module/module-selection.generated.json
.out/build/windows-msvc-debug/generated/pico2w/module/module-selection.generated.json
```

## Schema

The manifest schema is formalized in `docs/schemas/module-selection-manifest.schema.json`.

Top-level fields:

| Field | Type | Description |
|---|---|---|
| `contractVersion` | integer | Always `1`. Increment on breaking structural changes. |
| `generatedBy` | string | Origin identifier; expected value: `cmake/ModuleMetadata.cmake`. |
| `target` | string | Active build target (`native_app`, `native_tests`, or `pico2w`). |
| `selectedModules` | array | Dependency-safe topological ordered module entries (see below). |
| `selectedSources` | array | All source file paths (repo-relative) contributed by selected modules. |
| `selectedIncludeDirs` | array | All include directory paths (repo-relative) contributed by selected modules. |

Each `selectedModules` entry:

| Field | Type | Description |
|---|---|---|
| `name` | string | Module name as declared in `Module.cmake`. |
| `path` | string | Module root directory path, relative to repository root. |
| `dependencies` | array | Direct dependencies as declared in `Module.cmake`. |
| `webDirectory` | string or null | Module web asset directory (repo-relative), or `null`. |

## Generation Flow

1. Root `CMakeLists.txt` calls `configure_lumalink_module_profile(<target>)` once per profile.
2. That function calls `lumalink_write_module_selection_manifest()` in `cmake/ModuleMetadata.cmake`.
3. The manifest is written to disk during the CMake configure phase.
4. Downstream tools consume it via `--selection-manifest <path>`.

## Consumer Contracts

| Consumer | How It Uses the Manifest |
|---|---|
| `tools/gen_module_list.py` | Reads `selectedModules` in order to emit `ModuleRegistry.h` with `#include` and registration entries. |
| `tools/gen_web_module_aliases.py` | Reads `selectedModules` entries with non-null `webDirectory` to produce module alias map. |
| CMake custom target `web_module_aliases_<target>` | Drives `gen_web_module_aliases.py` with the correct manifest path. |

## Visibility and Artifact Status

The selected-module manifest is an **internal build artifact**.

- It is written under `.out/build/` which is excluded from version control.
- It is regenerated every time CMake configures the project.
- It should not be committed to the repository or treated as a public contract across repos.
- External or downstream consumers that need module metadata should read `modules.json` (catalog) or module-level `module.json` files.

## Web Alias Artifact

`tools/gen_web_module_aliases.py` generates:

```
web/build-generated/module-aliases.generated.json
```

This file **is** checked into the source tree because Vite must be able to access it during `vite dev` and `vite build` without requiring a separate build-output access setup.  The file is generated into the source tree by design, not by accident.

`web/build-generated/` files are build-managed and should not be manually edited.  The CMake `web_module_aliases_<target>` targets regenerate this file whenever the selection manifest or module metadata changes.

## cmake/ModuleMetadata.cmake also emits a declared-module manifest

A separate manifest (not the selection manifest) captures all declared modules regardless of selection:

```
.out/build/<preset>/generated/module/module-declarations.generated.json
```

This is used only by `tools/validate_module_metadata.py` at configure time to check parity between `Module.cmake` declarations and `modules.json`.  It is not used by any generator or web tooling.
