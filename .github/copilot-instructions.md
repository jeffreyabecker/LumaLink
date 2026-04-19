# Copilot Instructions for LumaLink

## Project Context

- Firmware targets Raspberry Pi Pico 2 W with the Arduino core (Earlephilhower).
- Language standard is locked to C++23 (`-std=gnu++23`).
- Runtime architecture is modular around kernel services and modules.
- Web UI uses Vite + vanilla JavaScript + standard HTML components (no Preact/React/TypeScript by default).

## Source of Truth

When generating or changing code, prefer consistency with these docs:

- `docs/vision-plan/00-overview.md`
- `docs/vision-plan/01-project-structure.md`
- `docs/vision-plan/02-coding-guidelines.md`
- `docs/usage/app-state-ownership.md`
- `docs/usage/web-ui-authoring-guidance.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`
- `docs/vision-plan/09-build-system.md`

When generating or changing code, documentation, or anything else, *IGNORE* the following files. they represent ideation which is not yet finalized:
 - `docs/backlog/plan/architecture/Z99-Ideas.md`

## C++ Rules

- Use C++23 features as supported by the project toolchain.
- Follow Allman braces and 4-space indentation.
- Use `#pragma once` in headers.
- For LumaWave dependencies, do not expose LumaWave types from LumaLink public headers when avoidable.
- In `.cpp` files or other private implementation seams, prefer the narrowest LumaWave headers needed for the concrete types in use.
- Prefer `std::optional`, `std::variant`, `std::array`, smart pointers, and `constexpr`.
- Prefer `std::string` over Arduino `String`; only use `String` when required by an external Arduino API or an established interface that already depends on it.
- For string and character parsing, prefer STL and standard-library facilities such as `std::string_view`, `find`, `starts_with`, `ends_with`, `substr`, `<cctype>`, and `std::from_chars()` over bespoke string utility wrappers.
- Do not add generic string helper functions that only restate standard behavior; only introduce helpers when they encode domain-specific parsing or normalization rules.
- Unless there is a specific requirement for floating-point math, prefer integer math.
- Avoid exceptions and RTTI-heavy patterns unless explicitly requested.
- Do not use global mutable state when avoidable.
- Use `Palette` spelling consistently for rendering color-ramp types and managers; never use `Pallet`.

## Manager Class Conventions

- For classes named `*Manager`, constructor should accept `ConfigurationManager&` and store it as a reference member.
- For classes named `*Manager`, provide `begin()` and initialize cached/derived data there (not in constructor).
- Keep manager constructors lightweight: dependency capture only.
- Exception: `ConfigurationManager` itself is the root provider and does not take `ConfigurationManager&`.

## Compiler Constants and Macros

- Prefer `static constexpr` constants in C++ code over direct macro usage whenever possible.
- Use macros primarily as compile-time override hooks for build flags.
- Define every overrideable compiler constant using this pattern:

```cpp
#ifndef LUMALINK_[COMPILER_CONSTANT]
#define LUMALINK_[COMPILER_CONSTANT] (default value)
#endif
static constexpr <type> [CompilerConstant] = LUMALINK_[COMPILER_CONSTANT];
```

- Code should read/use the `static constexpr` variable (`[CompilerConstant]`) rather than the raw `LUMALINK_*` macro, except where preprocessor logic is explicitly required (`#if`, `#ifdef`).
- Keep macro names `UPPER_SNAKE_CASE` with `LUMALINK_` prefix; keep constexpr names `PascalCase` or existing project style for constants.

## Build and Configuration

- Keep root CMake and `CMakePresets.json` as the primary build entrypoints.
- The embedded Pico 2 W firmware lane is currently outside root CMake. Do not reintroduce a `pico2w` root-CMake profile unless the user explicitly asks for that work.
- Keep shared build logic in `CMakeLists.txt` and `cmake/`.
- If adding environments, follow existing naming and composition patterns.
- For now, validate changes against the native app or native-host workflows only unless the user explicitly asks for Pico/device validation.
- Do not run Pico/device-smoke checks by default; treat those as opt-in until the user asks for them or the task is explicitly hardware-only.

## Module Expectations

- Treat `src/modules/` entries as independently managed module directories.
- Prefer adding new module code under `src/modules/<module-name>/` with clear boundaries.
- Keep module registration changes centralized via `src/module/ModuleRegistry.h` (or generated equivalent).

## Web UI Expectations

- Keep frontend framework-free unless explicitly requested.
- Use Vite for bundling and output to `data/www/`.
- Prefer semantic HTML and native browser APIs.
- Prefer web components for reusable frontend behavior when that is a natural fit, but keep them in the light DOM by default and avoid Shadow DOM unless a specific requirement justifies it.
- Prefer HTML `<template>` tags and template cloning/binding patterns over imperative DOM node construction for structured or repeated UI content.
- Follow `docs/usage/web-ui-authoring-guidance.md` for frontend component structure, responsive labeling, action button patterns, and action-group layout rules.
- Keep payload size small and embedded-friendly.
- Until the user explicitly asks for UI implementation, do not build or modify actual web UI pages, components, styles, or generated `data/www/` assets. For UI-related requests, limit work to contracts, backend/control surfaces, metadata, and documentation that prepare for a later UI pass.
- If a request touches both runtime contracts and UI, complete the non-UI contract/design work first and stop before frontend implementation unless the user clearly asks to proceed with the UI itself.

## Editing Behavior

- Make minimal, targeted changes.
- Do not refactor unrelated files.
- Preserve naming conventions from `docs/vision-plan/02-coding-guidelines.md`.
- Do not introduce trait-based serialization or persistence helpers such as `JsonContractTraits<T>`, `DocumentTraits`, or typed `ConfigurationManager` helper APIs. Prefer well-named free codec functions placed next to the owning domain or boundary.
- Treat any historical trait-backed or typed `ConfigurationManager` persistence helpers as deprecated. Do not use them for new work and do not reintroduce them.
- When adding a new backlog file under `docs/backlog/task-lists/`, prefix it with the lowest available numeric identifier in that directory rather than jumping to a high placeholder number.
- For effect and overlay authoring, keep overlays named as overlays rather than effects; avoid names such as `*OverlayEffect` when the type is an overlay.
- Do not add shipped/default presets for effects, overlays, palettes, or related render behaviors unless the user explicitly asks for preset work.
- Do not rely on `rg` or `rg --files` in terminal guidance or automation. This team primarily develops on Windows systems where `rg` is not guaranteed to be installed; prefer VS Code search tools or standard PowerShell commands such as `Get-ChildItem` and `Select-String` instead.
- When making design decisions that affect state shape, state ownership, task boundaries, storage location, cross-core access, or persistence flow, consult `docs/usage/app-state-ownership.md` and keep it up to date with the implemented design.
- Update relevant docs when behavior or structure changes.
- If a requirement is ambiguous, choose the simplest implementation consistent with existing docs.

## Msgbus Hard Rules

- For msgbus implementation-task authoring guidance, explicitly reference `docs/usage/msgbus-implementation-task-rules.md`.
- Treat the `src/msgbus/` seam as opt-in and minimal. Do not add abstractions there unless a concrete repeated need already exists in the same change.
- Do not use `JsonContractTraits<T>`, `DocumentTraits`, or other trait-based codec patterns for `src/msgbus/` message contracts, msgbus results, or other firmware-owned DTOs in that seam.
- Do not use member-owned JSON codec methods such as static `fromJsonObject(...)`, `writeJsonObject(...)`, or `toJsonObject()` for new `src/msgbus/` DTOs.
- For `src/msgbus/`, prefer explicit, well-named free codec functions placed next to the owning message or boundary type.
- Add only the codec direction that is actually required by a live caller in the same change. Do not add reverse-direction parsing or serialization "for completeness".
- Prefer concrete free functions for msgbus endpoint implementations. Do not introduce generic helper templates or wrapper classes when the implementation can be written directly and clearly as one function per endpoint.
- Avoid dedicated `*MessageHandlers` classes in `src/msgbus/` when they only forward to an existing owner or service. Register handlers directly and capture the required references in the `std::function` fields.
- When authoring or reviewing new `src/msgbus/` work, treat `src/msgbus/system/SystemControlMessages.h` and `src/msgbus/system/SystemControlMessageRegistration.h` as known-good examples that are within bounds for codec placement, validation helpers, and direct handler registration.
