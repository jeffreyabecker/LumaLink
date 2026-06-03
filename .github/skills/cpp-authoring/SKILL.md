---
name: cpp-authoring
description: "Use when: writing C++ code, creating a header file, implementing a class, adding a method, writing firmware code, creating a C++ source file, defining a type, or authoring any .h/.cpp/.cxx file in the LumaLink project."
---

# C++ Authoring

## Purpose

This skill bundles C++ coding rules specific to the LumaLink project that go beyond the
cross-cutting rules already covered by `.github/copilot-instructions.md`. The base instructions
cover Allman braces, 4-space indent, `#pragma once`, manager conventions, compiler constants,
and the high-level preference for modern C++ idioms — this skill adds the detailed naming,
placement, include, and parsing rules that apply specifically during code generation.

## Source of Truth

Primary: `docs/vision-plan/02-coding-guidelines.md`
Complement: `.github/copilot-instructions.md` (cross-cutting rules, not duplicated here)

## Naming Conventions

Every new symbol must follow these conventions. No exceptions.

| Entity | Style | Example |
|--------|-------|---------|
| **Namespaces** | `lowercase` | `lumalink`, `lumalink::render` |
| **Classes / Structs** | `PascalCase` | `OutputManager`, `EffectParameter` |
| **Methods** | `camelCase` | `setPixelColor()`, `getConfig()` |
| **Local variables** | `camelCase` | `segmentCount`, `frameDelay` |
| **Member variables** | `camelCase_` with trailing underscore | `brightness_`, `stripView_` |
| **Constants / Enums** | `PascalCase` enum type, `PascalCase` values | `enum class PinOwner { StripOutput, Button }` |
| **Macros** | `UPPER_SNAKE_CASE` | `LUMALINK_ENABLE_MODULE_HTTP` |
| **Template parameters** | `PascalCase` | `template <typename THandler>` |
| **File names** | `PascalCase.h` / `PascalCase.cpp` | `OutputManager.h`, `WiFiModule.cpp` |

## Include Grouping

Includes must be grouped with a blank line between each group, in this order:

1. Standard library / system headers (`<string>`, `<vector>`, `<cctype>`)
2. Arduino / platform headers (`<Arduino.h>`, `<LittleFS.h>`)
3. Library headers (LumaWave, ArduinoJson, etc.)
4. Project headers (`"LumaLinkConfig.h"`, `"App.h"`)

Within each group, sort alphabetically.

Example:

```cpp
#include <cctype>
#include <string_view>

#include <Arduino.h>

#include <ArduinoJson.h>
#include <LumaWave.h>

#include "ConfigurationManager.h"
#include "LumaLinkConfig.h"
```

## LumaWave Include Policy

- **Public headers:** Do not expose LumaWave types from LumaLink public headers when avoidable.
  Use forward declarations or project-owned wrapper types at the public boundary.
- **Private implementation:** In `.cpp` files, prefer the narrowest LumaWave header needed
  for the concrete types in use. Do not pull in broad LumaWave umbrella headers.
- **Symbol usage:** Use LumaWave symbols directly when LumaWave is the real dependency
  contract. Do not create project-owned aliases like `lw::Color` that merely restate a
  LumaWave type. Domain-owned wrappers are acceptable only when they add real behavior,
  ownership semantics, or validation beyond a type rename.

## Platform Abstraction Placement

- Shared platform abstraction seams go under `src/platform/`.
- Concrete firmware adapters and bindings go under `src/platform/arduino/`.
- Concrete host adapters and bindings go under `src/platform/native/`.
- Domain owners (managers, modules, render code) depend on the shared seams, not on
  concrete adapter types buried in subsystem folders.
- Use `LumaLinkPlatform.h` for `lumalink::platform` types; use `LumaLinkHttp.h` for
  `lumalink::http` types.
- Do not include dependency-internal headers from `lumalink::http` or `lumalink::platform`.
- Do not keep compatibility layers, alias namespaces, or shims for renamed dependencies.
- Keep board-specific GPIO indicators (e.g., builtin LED) behind explicit platform adapters
  under `src/platform/arduino/` rather than referencing board macros or direct pin APIs
  from shared runtime code.

## Build-Profile Macros

For target selection and module gating, include `LumaLinkBuild.h` and use the canonical
build-profile macros:

| Macro | Use For |
|-------|---------|
| `LUMALINK_PLATFORM_ARDUINO` | Selecting Arduino/firmware platform adapters |
| `LUMALINK_PLATFORM_NATIVE` | Selecting native/host platform adapters |
| `LUMALINK_ENTRY_*` | Guarding entrypoints (e.g., `LUMALINK_ENTRY_NATIVE_APP`) |
| `LUMALINK_ENABLE_MODULE_*` | Including/excluding built-in modules from compiled registry |

Prefer these over raw environment macros (`ARDUINO_BUILD`, `NATIVE_BUILD`, `NATIVE_APP`,
`NATIVE_TESTS`). Treat the raw environment macros as build inputs, not as the preferred
condition surface for new code.

## Modern C++ Backport Headers

When using C++20/23 standard library features, include the project backport headers instead
of the standard headers to keep toolchain behavior consistent across all target platforms:

```cpp
#include "nanorange.hpp"  // for std::ranges-style algorithms and views
#include "span.hpp"       // for std::span
#include "expected.hpp"   // for std::expected
```

Do not use `<ranges>`, `<span>`, or `<expected>` directly in firmware code.

## String and Character Parsing

- Prefer `std::string_view` for read-only string inputs. Convert to `std::string` only
  when ownership or mutation is required.
- Use STL facilities directly: `==`/`!=`, `starts_with()`, `ends_with()`, `find()`,
  `contains()`, `substr()`, `std::from_chars()`.
- Do not create generic wrapper helpers that only rename standard behavior (`stringEquals()`,
  ad-hoc prefix/suffix checks, one-off digit parsers). Call the standard operation directly.
- Domain-specific parsing helpers are acceptable only when they encode a real protocol or
  grammar rule (control payload decoding, palette stop parsing, effect parameter normalization).
- For character classification, use `<cctype>` with `unsigned char` cast.
- Avoid allocation-heavy parsing when a `std::string_view` slice or in-place scan suffices.
- For simple local tokenization, prefer `find()` + `substr()` on `std::string_view` at the
  call site. Promote to a shared utility only when the parsing semantics are reused and
  domain-specific.

## Serialization and Spec Placement

- Place each JSON or MessagePack spec next to the object, DTO, or owner-boundary type it
  serializes or deserializes. Do not create a centralized registry of unrelated specs.
- Keep owner-local codecs, custom decoders, and spec definitions with the owning domain.
- If a domain persists MessagePack, keep the JSON-to-MessagePack handoff in the same owner
  seam as the spec-backed codec — do not push it into `ConfigurationManager` or a generic layer.
- When a domain needs a custom decode rule (e.g., scene-local discriminated parsing), keep
  that rule beside the owning spec and model.

## Numeric Math

- Prefer integer math unless the algorithm, external API, or readability genuinely requires
  floating-point.
- Avoid introducing float-based helpers where fixed-point or integer-domain math is sufficient.

## Effect and Overlay Naming

- Source-stage renderers use the `*Effect` / `*EffectInstance` naming pattern.
- Overlay-stage renderers must be named as overlays: `SparkleOverlay`, `IntensityInTimeOverlay`,
  `OverlayInstance`. Never include `Effect` in an overlay class name, file name, id, or
  user-facing label.
- Use `Palette` spelling consistently. Never use `Pallet`.

## Prohibitions

- Do not introduce trait-based serialization helpers (`JsonContractTraits<T>`, `DocumentTraits`,
  typed `ConfigurationManager` helper APIs). Use well-named free codec functions placed next
  to the owning domain.
- Do not use member-owned JSON codec methods (`static fromJsonObject(...)`,
  `writeJsonObject(...)`, `toJsonObject()`) for new code. Prefer free functions.
- Do not add codec directions "for completeness" — only implement the direction required by
  a live caller.
- Do not add `src/msgbus/` code. That runtime was removed in the control-plane reset.
- Do not introduce generic helper templates or wrapper classes when the implementation can
  be written directly as one function.
- Do not use exceptions or RTTI-heavy patterns.
- Do not use global mutable state.
- Do not add shipped/default presets for effects, overlays, or palettes unless explicitly
  requested.
