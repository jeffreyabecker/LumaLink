# LumaLink Rename Replace Mapping

Purpose: track the concrete rename and replace work required to cut the repo over from PicoLED and the old HTTP or platform dependency layout to the canonical `LumaLink`, `lumalink::http`, and `lumalink::platform` names.

This is a supporting document for [../task-lists/005-lumalink-rename-and-namespacing-backlog.md](../task-lists/005-lumalink-rename-and-namespacing-backlog.md). It is not a backlog itself. Use it as the working inventory and progress tracker for rename-sensitive surfaces.

Hard-cutover rules:

- Do not keep compatibility layers, aliases, forwarding headers, bridge macros, or shim namespaces.
- Use `LumaLinkHttp.h` for HTTP-library imports.
- Use `LumaLinkPlatform.h` for platform-library imports.
- Do not include dependency-internal headers from either library.
- Filesystem-dependent tests, fixtures, and support helpers must use `lumalink::platform::memory::MemoryFileSystem`.

Status legend:

- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on prerequisite work outside this repo
- `n/a`: not applicable after later design decisions

## Detailed File Mappings

Use this section as the concrete file rename or replace worksheet. The `To` column is the intended canonical target. Where the exact destination file name still needs a final naming decision, keep the entry and resolve it before implementation.

| From | To | Status | Notes |
|---|---|---|---|
| `src/PicoLedBuild.h` | `src/LumaLinkBuild.h` | todo | High-fan-out header rename. Must move all direct includes at the same time. |
| `src/PicoLedConfig.h` | `src/LumaLinkConfig.h` | todo | Identity and default-device settings live here. |
| `src/platform/HttpServerAdvancedCompat.h` | remove; replace includes with `LumaLinkHttp.h` or `LumaLinkPlatform.h` at call sites | todo | This file must not survive as a forwarding or bridge layer. |
| `src/platform/IHttpServer.h` | keep file or rename after namespace policy lock; replace internals to use canonical `lumalink::http` types | todo | File may stay if it remains a project-owned seam, but it must stop depending on the old compat header. |
| `src/platform/ITransportFactory.h` | keep file or rename after namespace policy lock; replace internals to use canonical `lumalink::platform` types | todo | Same seam rule as `IHttpServer.h`. |
| `src/platform/IByteStream.h` | keep file or rename after namespace policy lock; replace internals to use canonical `lumalink::platform` types | todo | Project-owned seam is acceptable; compatibility alias behavior is not. |
| `src/platform/IFileSystem.h` | keep file or rename after namespace policy lock; replace internals to use canonical `lumalink::platform` types | todo | Project-owned seam is acceptable; compatibility alias behavior is not. |
| `test/support/include/HostFsFixture.h` | same file, but replace in-memory filesystem type with `lumalink::platform::memory::MemoryFileSystem` via `LumaLinkPlatform.h` | todo | First required filesystem-test cutover site. |
| `tools/gen_module_list.py` generated `namespace PicoLED` text | generated `namespace LumaLink` text in `src/module/ModuleRegistry.h` | todo | Generator output change, not just hand edit of generated file. |
| `modules/*/module.json` namespace fields | canonical `LumaLink` namespace family in each module manifest | todo | Update every module manifest together with schema/template updates. |
| `docs/schemas/module.template.json` namespace default | canonical `LumaLink` namespace default | todo | Prevents newly generated modules from reintroducing old names. |
| `web/package.json` package name `picoled-ui` | canonical package name, likely `lumalink-ui` | todo | Keep `package-lock.json` in sync. |
| `web/package-lock.json` package name `picoled-ui` | canonical package name, likely `lumalink-ui` | todo | Lockfile must match package manifest. |
| `web/index.html` title `PicoLED` | `LumaLink` | todo | Static top-level web title. |
| `modules/web_frontend/web/index.html` title and `picoled:*` meta tags | canonical title and metadata prefix | todo | Includes `nav-root`, `current-page`, and nav label metadata. |
| `web/vite.config.ts` proxy target `picoled.local` | canonical host target, likely `lumalink.local` | todo | Also review env-var names in the same file. |
| `tools/ResolveNativeBuildLocks.ps1` namespace `PicoLed.NativeBuildLocks` | canonical PowerShell namespace under `LumaLink` | todo | Mixed-case special case. |
| `web/build-generated/http-openapi.json` title `PicoLED HTTP API` | canonical generated API title | todo | Generated artifact; fix generator or source contract, not just the artifact. |

## Detailed Include Mappings

These are direct include-level replacements required by the hard cutover.

| From | To | Status | Notes |
|---|---|---|---|
| `#include "platform/HttpServerAdvancedCompat.h"` | `#include "LumaLinkHttp.h"` and or `#include "LumaLinkPlatform.h"` as needed | todo | Split by actual type ownership; do not recreate a project forwarding header. |
| `#include <HttpServerAdvanced.h>` | `#include "LumaLinkHttp.h"` | todo | Must disappear from PicoLED-owned files. |
| `#include <httpadv/v1/platform/TransportFactory.h>` | `#include "LumaLinkPlatform.h"` | todo | Internal dependency include path must disappear. |
| `#include <httpadv/v1/staticfiles/StaticFilesBuilder.h>` | `#include "LumaLinkHttp.h"` | todo | Internal dependency include path must disappear. |
| `#include <httpadv/v1/websocket/WebSocketCallbacks.h>` | `#include "LumaLinkHttp.h"` | todo | Internal dependency include path must disappear. |
| `#include <httpadv/v1/websocket/WebSocketContext.h>` | `#include "LumaLinkHttp.h"` | todo | Internal dependency include path must disappear. |
| `#include <httpadv/v1/websocket/WebSocketUpgradeHandler.h>` | `#include "LumaLinkHttp.h"` | todo | Internal dependency include path must disappear. |
| any direct dependency-internal memory filesystem header include | `#include "LumaLinkPlatform.h"` | todo | Applies to tests and support fixtures. |

## Detailed Namespace Mappings

Use these mappings when renaming code symbols, module metadata, and generated source.

### Root Namespace Family

| From | To | Status | Notes |
|---|---|---|---|
| `PicoLED` | `LumaLink` | todo | Root namespace for all project-owned C++ code. |
| `PicoLED::Detail` | `LumaLink::Detail` or owning-domain replacement after policy lock | todo | Prefer folder-owned namespaces where possible. |
| `PicoLED::Render` | `LumaLink::Render` or final render-domain namespace | todo | Keep consistent across source and tests. |
| `PicoLED::Test` | `LumaLink::Test` | todo | Apply to support headers and test helpers. |
| `PicoLED::Fire` | `LumaLink::Fire` | todo | Also update module manifest namespace metadata. |
| `PicoLED::RenderingJson::Detail` | `LumaLink::RenderingJson::Detail` or simplified owning namespace after policy lock | todo | Example of a currently ad hoc nested helper namespace. |

### Dependency Namespace Family

| From | To | Status | Notes |
|---|---|---|---|
| `HttpServerAdvanced::*` | canonical `lumalink::http::*` types | todo | Applies to handlers, responses, websocket types, and utility spans. |
| `httpadv::v1::*` | canonical `lumalink::http::*` or `lumalink::platform::*` types | todo | Replace by actual owning dependency namespace; do not keep aliases. |
| `httpadv::v1::platform::memory::MemoryFileSystem` | `lumalink::platform::memory::MemoryFileSystem` | todo | Required in tests and support fixtures. |
| `httpadv::v1::platform::*` | canonical `lumalink::platform::*` namespace family | todo | Applies to transport, filesystem, and memory surfaces. |

### Macro And Environment Family

| From | To | Status | Notes |
|---|---|---|---|
| `PICOLED_PLATFORM_ARDUINO` | chosen canonical `LUMALINK_PLATFORM_ARDUINO` equivalent | todo | Final exact spelling depends on naming-matrix lock. |
| `PICOLED_PLATFORM_NATIVE` | chosen canonical `LUMALINK_PLATFORM_NATIVE` equivalent | todo | Final exact spelling depends on naming-matrix lock. |
| `PICOLED_ENTRY_ARDUINO` | chosen canonical `LUMALINK_ENTRY_ARDUINO` equivalent | todo | Final exact spelling depends on naming-matrix lock. |
| `PICOLED_ENTRY_NATIVE_APP` | chosen canonical `LUMALINK_ENTRY_NATIVE_APP` equivalent | todo | Final exact spelling depends on naming-matrix lock. |
| `PICOLED_ENTRY_NATIVE_TESTS` | chosen canonical `LUMALINK_ENTRY_NATIVE_TESTS` equivalent | todo | Final exact spelling depends on naming-matrix lock. |
| `PICOLED_ENABLE_HTTP_OPENAPI` | chosen canonical `LUMALINK_ENABLE_HTTP_OPENAPI` equivalent | todo | Keep coordinated with docs and build envs. |
| `PICOLED_PROJECT_NAME` | chosen canonical `LUMALINK_PROJECT_NAME` equivalent | todo | Identity string macro family. |
| `PICOLED_DEVICE_NAME` | chosen canonical `LUMALINK_DEVICE_NAME` equivalent | todo | Device slug macro family. |
| `PICOLED_BUILD_TARGET` | chosen canonical `LUMALINK_BUILD_TARGET` equivalent | todo | Tooling env var family. |
| `PICOLED_WEB_OUT_DIR` | chosen canonical `LUMALINK_WEB_OUT_DIR` equivalent | todo | Tooling env var family. |

## Representative File To Namespace Mapping

This section maps high-value files to the namespace or symbol replacement they require.

| File | Current Namespace Or Symbol Surface | Target Namespace Or Symbol Surface | Status |
|---|---|---|---|
| `src/App.h` | `namespace PicoLED`, includes `PicoLedBuild.h` | canonical `LumaLink` root namespace and build header | todo |
| `src/App.cpp` | `namespace PicoLED`, `PICOLED_RENDER_TASK_*` constants | canonical root namespace and macro family | todo |
| `src/main_arduino.cpp` | `PicoLED::*`, `PicoLedBuild.h` | canonical root namespace and build header | todo |
| `src/main_native.cpp` | `PicoLED::*`, `PicoLedBuild.h` | canonical root namespace and build header | todo |
| `src/platform/HttpServerAdvancedCompat.h` | `HttpServerAdvanced`, `httpadv::v1::*` aliases | remove file; use canonical dependency namespaces directly | todo |
| `src/kernel/ConfigurationManager.cpp` | `HttpServerAdvanced::span`, old compat include | direct canonical dependency includes and types | todo |
| `src/kernel/SceneManager.cpp` | old compat include | direct canonical dependency includes and types | todo |
| `test/support/include/HostFsFixture.h` | `PicoLED::Test`, old memory filesystem type | `LumaLink::Test`, canonical memory filesystem type | todo |
| `test/test_native/test_a5_scene_manager.cpp` | old compat include, `PicoLED::*`, `HttpServerAdvanced::span` | canonical project namespace and dependency types | todo |
| `tools/gen_module_list.py` | emits `namespace PicoLED` | emits canonical namespace | todo |
| `modules/fire/module.json` | `"namespace": "PicoLED::Fire"` | `"namespace": "LumaLink::Fire"` or final canonical module namespace | todo |
| `web/vite.config.ts` | `PICOLED_WEB_OUT_DIR`, `picoled.local` | canonical env var and host target | todo |
| `modules/web_frontend/web/index.html` | `PicoLED` title and `picoled:*` metadata | canonical title and metadata prefix | todo |


## Central Fan-Out Files

These files or manifests fan out to many call sites and should be treated as first-wave rename surfaces.

| Surface | Current | Target | Status | Notes |
|---|---|---|---|---|
| `src/PicoLedBuild.h` | `PicoLedBuild.h`, `PICOLED_*` platform or entry macros | Canonical `LumaLink` build header and macro family | todo | High fan-out across `src/`, `modules/`, and `test/`. Coordinate file rename with macro rename. |
| `src/PicoLedConfig.h` | `PicoLedConfig.h`, `PICOLED_PROJECT_*`, `PICOLED_DEVICE_*` | Canonical `LumaLink` config header and macro family | todo | Owns default project or device identity strings and boot-log surfaces. |
| `src/platform/HttpServerAdvancedCompat.h` | old dependency umbrella and alias seam | remove in favor of direct `LumaLinkHttp.h` or `LumaLinkPlatform.h` usage | todo | Critical no-shim cutover point. Do not replace it with a new compatibility seam. |
| `tools/gen_module_list.py` | emits `namespace PicoLED` into generated registry | emit canonical `LumaLink` namespace | todo | Regenerates `src/module/ModuleRegistry.h`. |
| `modules/*/module.json` and `docs/schemas/module.template.json` | module metadata namespace is `PicoLED` | canonical module namespace metadata | todo | Stops new generated code from reintroducing old names. |
| `pio/common.ini` | old package wiring and include paths | direct `lumalink::http` and `lumalink::platform` dependency wiring | doing | The `lumalink-platform` reference has started; full package cutover still pending. |

## Product Identity Surfaces

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| Product name | `PicoLED` | `LumaLink` | todo | `src/PicoLedConfig.h`, `web/index.html`, `modules/web_frontend/web/index.html`, `web/src/router/index.ts`, `web/src/shell/App.vue`, module web route titles |
| Device slug | `picoled` | chosen canonical `lumalink` slug | todo | `src/PicoLedConfig.h`, `test/test_native/test_a2_configuration_manager_roundtrip.cpp`, docs config examples |
| Local network host | `picoled.local` | chosen canonical host, likely `lumalink.local` | todo | `web/vite.config.ts`, docs examples and roadmap notes |
| Metadata prefix | `picoled:*` | chosen canonical metadata prefix | todo | `modules/web_frontend/web/index.html`, `web/src/shell/navigation.ts`, shell composable tests |
| Browser cache keys | `picoled:shell:*` | canonical `lumalink:*` cache keys | todo | `web/src/shell/composables/useGlobalLight.ts`, related tests |
| Web package name | `picoled-ui` | canonical package name | todo | `web/package.json`, `web/package-lock.json` |
| API title strings | `PicoLED HTTP API` | canonical API title | todo | `web/build-generated/http-openapi.json`, generated API consumers |

## C++ Namespace And Symbol Surfaces

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| Root namespace | `namespace PicoLED` | canonical `namespace LumaLink` | todo | `src/App.h`, `src/App.cpp`, most files under `src/`, `modules/`, and `test/` |
| Nested namespaces | `PicoLED::Detail`, `PicoLED::Render`, `PicoLED::Test`, other child namespaces | folder-aligned canonical `LumaLink::*` family | todo | `src/util/StaticSchemaString.h`, render files, test helpers |
| Generated module registry namespace | `namespace PicoLED` in generated registry | canonical generated namespace | todo | `src/module/ModuleRegistry.h`, generated by `tools/gen_module_list.py` |
| PowerShell helper namespace | `PicoLed.NativeBuildLocks` | canonical `LumaLink` PowerShell namespace | todo | `tools/ResolveNativeBuildLocks.ps1` |

## Build And Macro Surfaces

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| Platform and entry macros | `PICOLED_PLATFORM_*`, `PICOLED_ENTRY_*` | canonical `LUMALINK_*` family or chosen replacement | todo | `src/PicoLedBuild.h`, `src/App.h`, `src/main_arduino.cpp`, `src/main_native.cpp`, environment files |
| Feature macros | `PICOLED_ENABLE_*` | canonical `LUMALINK_ENABLE_*` family or chosen replacement | todo | `src/PicoLedBuild.h`, module gating, docs, build scripts |
| Build-target env vars | `PICOLED_BUILD_TARGET`, `PICOLED_WEB_OUT_DIR` | canonical `LUMALINK_*` env vars if renamed | todo | `tools/build_web_ui.py`, `tools/run_web_vite.py`, `tools/module_config.py`, `tools/gen_module_list.py`, `tools/gen_web_module_aliases.py` |
| Header file names | `PicoLedBuild.h`, `PicoLedConfig.h` | canonical `LumaLink*` header names | todo | direct includes across `src/`, `modules/`, and `test/` |

## HTTP And Platform Dependency Cutover

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| HTTP library package | `pico-httpserveradvanced`, `adv-http`, old package urls or paths | canonical `lumalink::http` package | blocked | `pio/common.ini`, docs samples, generated build metadata |
| Platform package | partial old in-tree or old package references | canonical `lumalink::platform` package | doing | `pio/common.ini`, platform seams, tests |
| HTTP umbrella include | `HttpServerAdvancedCompat.h` | direct `LumaLinkHttp.h` usage | todo | `src/kernel/ConfigurationManager.cpp`, `src/kernel/SceneManager.cpp`, `modules/render_stream/firmware/*`, tests |
| Platform umbrella include | direct old internal platform headers or old namespace references | direct `LumaLinkPlatform.h` usage | todo | `src/platform/*`, platform adapters, tests |
| Internal dependency includes | `<httpadv/...>`, old platform transport or websocket headers | no internal includes in PicoLED | todo | `src/platform/HttpServerAdvancedCompat.h`, any future direct call sites |
| HTTP namespace usage | `HttpServerAdvanced::*`, `httpadv::v1::*` | canonical `lumalink::http::*` and `lumalink::platform::*` names | todo | modules `http`, `render_stream`, kernel persistence helpers, tests |

## Platform, Filesystem, And Test Fixture Surfaces

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| In-memory test filesystem | `httpadv::v1::platform::memory::MemoryFileSystem` | `lumalink::platform::memory::MemoryFileSystem` via `LumaLinkPlatform.h` | todo | `test/support/include/HostFsFixture.h` |
| Filesystem-dependent native tests | old fixture or old namespace usage | updated fixture and tests | todo | `test/test_native/test_a1_hardware_manager_resources.cpp`, `test/test_native/test_a2_configuration_manager_defaults.cpp`, `test/test_native/test_a2_configuration_manager_roundtrip.cpp`, `test/test_native/test_a2_preset_value_store.cpp`, `test/test_native/test_a5_scene_manager.cpp` |
| Test write helpers using old transport spans | `HttpServerAdvanced::span` | canonical dependency types via umbrella headers | todo | `test/test_native/test_a5_scene_manager.cpp` |

## Web And Frontend Rename Surfaces

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| HTML titles | `PicoLED` page titles | `LumaLink` titles | todo | `web/index.html`, `modules/web_frontend/web/index.html` |
| Router titles | `PicoLED - ...` | `LumaLink - ...` | todo | `web/src/router/index.ts`, `modules/*/web/routes.ts` |
| Shell labels | `PicoLED` shell label and fallback title | `LumaLink` shell label and fallback title | todo | `web/src/shell/components/AppHeader.vue`, `web/src/shell/App.vue` |
| Dev proxy target | `picoled.local` | chosen canonical host target | todo | `web/vite.config.ts` |
| Meta tags and navigation parsing | `picoled:*` meta names | chosen canonical meta names | todo | `modules/web_frontend/web/index.html`, `web/src/shell/navigation.ts`, shell tests |

## Tooling, Generators, And Scripts

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| Module registry generator | emits `PicoLED` namespace text | emit canonical namespace | todo | `tools/gen_module_list.py` |
| Web module alias generation inputs | module metadata uses `PicoLED` namespace | canonical namespace metadata | todo | `tools/gen_web_module_aliases.py`, `modules/*/module.json`, `docs/schemas/module.template.json` |
| OpenAPI fetcher user-agent | `picoled-openapi-fetcher/1.0` | canonical user-agent string | todo | `tools/fetch_runtime_openapi.py` |
| Runtime HTTP exerciser user-agent and docs | `picoled-http-exerciser/1.0`, `PicoLED HTTP API` | canonical strings | todo | `tools/exercise_runtime_http_api.py`, generated API surfaces |
| Native build lock helper namespace | `PicoLed.NativeBuildLocks` | canonical PowerShell namespace | todo | `tools/ResolveNativeBuildLocks.ps1` |

## Documentation And Generated Artifact Surfaces

| Area | Current Surface | Target Replacement | Status | Representative Files |
|---|---|---|---|---|
| Vision and usage docs | lingering `PicoLED`, old dependency names, old hostnames | canonical docs language | doing | main vision docs updated; broader docs still remain |
| Generated OpenAPI and web artifacts | `PicoLED` API titles or package names | canonical generated titles | todo | `web/build-generated/http-openapi.json` |
| Test docs | `PicoLED Test Layout` and old names | canonical names | todo | `test/README.md` |

## First-Wave Execution Order

Use this order to minimize fan-out churn and avoid mixed naming states.

1. Lock the naming matrix and canonical replacements in the backlog and vision docs.
2. Update generators and templates so new generated files stop reintroducing `PicoLED`.
3. Cut over dependency wiring and umbrella-header import rules.
4. Replace filesystem-dependent test fixtures with `lumalink::platform::memory::MemoryFileSystem`.
5. Rename high fan-out headers, macros, and root namespace surfaces.
6. Sweep web identity, metadata, hostnames, and package names.
7. Sweep remaining docs, tests, and generated artifacts.
8. Audit for zero shims, zero aliases, zero internal dependency includes, and zero old test filesystem types.

## Progress Notes

- Backlog and vision docs now describe the hard cutover and the umbrella-header-only import policy.
- A `lumalink-platform` reference has already been added in `pio/common.ini`, but full dependency replacement and source cutover are still pending.
- [test/support/include/HostFsFixture.h](../../test/support/include/HostFsFixture.h) still uses the pre-cutover in-memory filesystem type and remains a required follow-up.

## Source References

- [../task-lists/005-lumalink-rename-and-namespacing-backlog.md](../task-lists/005-lumalink-rename-and-namespacing-backlog.md)
- [../../src/PicoLedBuild.h](../../src/PicoLedBuild.h)
- [../../src/PicoLedConfig.h](../../src/PicoLedConfig.h)
- [../../src/platform/HttpServerAdvancedCompat.h](../../src/platform/HttpServerAdvancedCompat.h)
- [../../test/support/include/HostFsFixture.h](../../test/support/include/HostFsFixture.h)
- [../../tools/gen_module_list.py](../../tools/gen_module_list.py)
- [../../web/vite.config.ts](../../web/vite.config.ts)