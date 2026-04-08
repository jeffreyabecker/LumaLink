# LumaLink — Coding Guidelines

## Language Standard

LumaLink targets **C++23** compiled with `-std=gnu++23` (GNU extensions for Arduino compatibility). Use modern C++ idioms everywhere — this is not a C-with-classes project.

For C++20/23 library features used in APIs, use the project backport headers in `include/`:
- `include/nanorange.hpp` for ranges support (`std::ranges`-style algorithms/views)
- `include/span.hpp` for `std::span`
- `include/expected.hpp` for `std::expected`

---

## Formatting

| Rule | Convention |
|------|-----------|
| **Indentation** | 4 spaces. No tabs anywhere. |
| **Line length** | Soft limit 120 characters. Hard limit 160. |
| **Braces** | Allman style (opening brace on its own line) |
| **Includes** | Grouped: system → Arduino/platform → libraries → project, separated by blank lines |
| **Header guards** | `#pragma once` (all target compilers support it) |
| **Clang-format** | A `.clang-format` file is provided and enforced in CI |

LumaWave include policy:

- Do not expose LumaWave types from LumaLink public headers when avoidable.
- In `.cpp` files and other private implementation seams, prefer the narrowest LumaWave headers needed for the concrete types in use.

Platform abstraction placement policy:

- Put shared in-tree platform abstraction seams under `src/platform/`.
- Put concrete firmware adapters, firmware bootstrap bindings, and firmware transport bindings under `src/platform/arduino/`, and concrete host adapters and host bootstrap bindings under `src/platform/native/`.
- Keep domain owners such as managers, modules, and render code dependent on those seams rather than burying platform adapter types inside subsystem folders such as `kernel/`.
- Use `LumaLinkPlatform.h` when code needs types from `lumalink::platform`, and use `LumaLinkHttp.h` when code needs types from `lumalink::http`.
- Do not include dependency-internal headers from `lumalink::http` or `lumalink::platform` inside LumaLink.
- Do not keep compatibility layers, alias namespaces, forwarding headers, or shims for renamed HTTP or platform dependencies.
- Keep board-specific GPIO indicators such as the builtin LED behind explicit platform adapters under `src/platform/arduino/` rather than referencing board macros or direct pin APIs from shared runtime code.

LumaWave symbol usage policy:

- Use LumaWave symbols directly when the LumaWave type is the real dependency contract.
- Do not keep or add project-owned aliases for LumaWave symbols such as `lw::Color` or a future `lumalink::Color` replacement.
- Do not introduce subsystem-specific aliases that merely restate a LumaWave type under a project-owned namespace.
- Domain-owned wrappers are still acceptable when they add real behavior, ownership semantics, or validation beyond a type rename.

### Brace Style Example

```cpp
namespace lumalink
{

class MyModule : public Module
{
public:
    void setup(Kernel& kernel) override
    {
        if (kernel.config().getBool("my_module.enabled", true))
        {
            initialize();
        }
    }

private:
    void initialize();
};

} // namespace lumalink
```

---

## Naming Conventions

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

---

## Effect and Overlay Authoring Rules

- Source-stage renderers follow the existing `*Effect` and `*EffectInstance` naming pattern.
- Overlay-stage renderers must be named as overlays, not effects. Use names such as `SparkleOverlay`, `IntensityInTimeOverlay`, and `OverlayInstance`; do not introduce overlay classes, files, ids, or user-facing labels that include the term `Effect` when the thing is an overlay.
- For now, do not add shipped or default presets for effects, overlays, palettes, or related render behaviors. New work should land as canonical parameterized implementations with sensible parameter defaults, but without preset catalogs, preset seed data, or auto-created preset entries unless explicitly requested later.

## Numeric Math Rules

- Unless there is a specific requirement for floating-point math, prefer integer math in firmware and rendering code.
- Use floating-point math only when the algorithm, external API, or readability genuinely requires it; avoid introducing float-based helpers where fixed-point or integer-domain math is sufficient.

## String and Character Parsing Rules

- Prefer `std::string_view` for read-only string inputs and parsing surfaces; convert to `std::string` only when ownership or mutation is actually required.
- Prefer STL and standard-library facilities over bespoke helpers for common string work: direct `==`/`!=`, `starts_with()`, `ends_with()`, `find()`, `contains()`, `substr()`, `std::ranges` algorithms, and `std::from_chars()` for numeric parsing.
- Do not add generic wrapper helpers that only rename standard behavior, such as `stringEquals()`, ad-hoc prefix/suffix checks, or one-off digit parsers. Call the standard operation directly unless a helper carries real domain semantics.
- Keep domain-specific parsing helpers only when they encode a real protocol or grammar rule, such as control payload decoding, palette stop parsing, or effect parameter normalization.
- For character classification and case folding, use `<cctype>` functions with the required `unsigned char` cast before converting back to `char`.
- Avoid allocation-heavy parsing when a `std::string_view` slice or in-place scan is sufficient.
- If tokenization is simple and local, prefer `find()` plus `substr()` on `std::string_view` at the call site over introducing a reusable `split()` utility. Promote shared helpers only when the parsing semantics are reused and domain-specific.

## Serialization and Spec Placement Rules

- Place each JSON or MessagePack spec next to the object, DTO, or owner-boundary type it serializes or deserializes.
- Do not create a generic central registry of unrelated specs. Keep owner-local codecs, custom decoders, and spec definitions with the owning domain.
- If a domain persists MessagePack, keep the JSON-tree to MessagePack handoff in that same owner seam as the spec-backed codec rather than pushing it into `ConfigurationManager` or a generic helper layer.
- When a domain needs a custom decode rule, such as scene-local discriminated parsing, keep that rule beside the owning spec and model instead of teaching the shared library a domain-specific generic behavior.

---

## Compiler Constants and Macros

- Prefer `static constexpr` constants in C++ code over direct macro usage whenever possible.
- Use macros primarily as compile-time override hooks for PlatformIO/build flags.
- For target selection and module gating, include `LumaLinkBuild.h` and prefer the canonical build-profile macros there over raw environment macros such as `ARDUINO_BUILD`, `NATIVE_BUILD`, `NATIVE_APP`, or `NATIVE_TESTS`.
- Use `LUMALINK_PLATFORM_ARDUINO` or `LUMALINK_PLATFORM_NATIVE` to select platform adapters, `LUMALINK_ENTRY_*` macros to guard entrypoints, and `LUMALINK_ENABLE_MODULE_*` macros to include or exclude built-in modules from the compiled registry.
- Treat the raw environment macros as environment-owned build inputs rather than as the preferred condition surface for new code.
- Define every overrideable compiler constant using this pattern:

```cpp
#ifndef LUMALINK_[COMPILER_CONSTANT]
#define LUMALINK_[COMPILER_CONSTANT] (default value)
#endif
static constexpr <type> [CompilerConstant] = LUMALINK_[COMPILER_CONSTANT];
```

- Code should read/use the `static constexpr` variable (`[CompilerConstant]`) rather than the raw `LUMALINK_*` macro, except where preprocessor logic is explicitly required (`#if`, `#ifdef`).
- Keep macro names `UPPER_SNAKE_CASE` with `LUMALINK_` prefix; keep constexpr names `PascalCase` or existing project style for constants.

---

## Manager Class Conventions

For classes named `*Manager`:

1. **Constructor injection of config manager** — Accept `ConfigurationManager&` in the constructor and store it as a reference member.
2. **`begin()` is required** — Provide a `begin()` method and perform cache/data initialization there, not in the constructor.
3. **Constructors stay lightweight** — Constructors should only capture dependencies and initialize trivial members.
4. **Cache lifecycle starts in `begin()`** — Any cached/derived data (indexes, in-memory copies, defaults loaded from config) is initialized or refreshed inside `begin()`.

Exception: `ConfigurationManager` itself is the root provider and therefore does not take a `ConfigurationManager&` constructor parameter.

---

## Modern C++ Usage

### Prefer This → Over This

| Modern | Legacy | Why |
|--------|--------|-----|
| `std::string_view` | `const char*` | Non-owning, bounds-aware, no allocation |
| `std::optional<T>` | Sentinel values (`-1`, `nullptr`) | Self-documenting nullability |
| `std::variant<A,B>` | `union` + type tag | Type-safe discriminated unions |
| `enum class` | Plain `enum` / `#define` | Scoped, strongly typed |
| `constexpr` | `#define` for constants | Type-safe, debuggable |
| `auto` (where clear) | Explicit types for iterators | Reduces noise |
| Range-based `for` | Index-based loops | Intent is clear |
| `std::array<T,N>` | C arrays `T[N]` | Bounds-checked, `.size()`, no decay |
| `[[nodiscard]]` | Comments saying "check return" | Compiler-enforced |
| Smart pointers | Raw `new`/`delete` | Ownership is explicit |
| `std::from_chars()` | `atoi` / `strtol` / hand-rolled digit loops | Non-allocating, explicit error handling |

### C++23 Features to Use

#### Standard Library Backport Headers

When using these types in project code, include the backport headers instead of C++20/23 standard headers:

```cpp
#include "nanorange.hpp"  // ranges support on C++23
#include "span.hpp"       // std::span on C++23
#include "expected.hpp"   // std::expected on C++23
```

Prefer these headers over `<ranges>`, `<span>`, and `<expected>` in firmware code to keep toolchain behavior consistent.

```cpp
// if constexpr for compile-time branching
template <typename T>
void registerIfModule(ModuleManager& mm)
{
    if constexpr (std::is_base_of_v<Module, T>)
    {
        mm.add<T>();
    }
}

// Structured bindings
for (const auto& [id, value] : effectParams)
{
    applyParam(id, value);
}

// constexpr for compile-time computation
constexpr std::array<uint8_t, 256> buildGammaTable(float gamma)
{
    std::array<uint8_t, 256> table{};
    for (int i = 0; i < 256; ++i)
        table[i] = static_cast<uint8_t>(std::pow(i / 255.0f, gamma) * 255.0f + 0.5f);
    return table;
}
static constexpr auto gammaLUT = buildGammaTable(2.8f);

// std::optional for fallible lookups
std::optional<ModuleRef> ModuleManager::find(std::string_view name) const;
```

---

## Ownership & Memory

### Rules

1. **No raw `new`/`delete`** — Use `std::unique_ptr` for owned heap objects, `std::shared_ptr` only when genuine shared ownership exists.
2. **Prefer stack allocation** — Use `std::array`, local variables, and `StaticJsonDocument` over heap allocation where possible.
3. **No global mutable state** — All state lives in kernel services or modules, passed by reference.
4. **RAII for all resources** — Mutexes (`std::lock_guard` / FreeRTOS wrapper), pins (allocate in constructor, release in destructor), file handles.

### FreeRTOS RAII Wrappers

```cpp
// util/FreeRTOS.h
class MutexGuard
{
public:
    explicit MutexGuard(SemaphoreHandle_t mutex, TickType_t timeout = portMAX_DELAY)
        : mutex_(mutex), acquired_(xSemaphoreTake(mutex, timeout) == pdTRUE)
    {}

    ~MutexGuard()
    {
        if (acquired_) xSemaphoreGive(mutex_);
    }

    [[nodiscard]] bool acquired() const { return acquired_; }

    MutexGuard(const MutexGuard&) = delete;
    MutexGuard& operator=(const MutexGuard&) = delete;

private:
    SemaphoreHandle_t mutex_;
    bool acquired_;
};
```

---

## Error Handling

- **No exceptions** — Disabled via `-fno-exceptions` (standard for embedded Arduino).
- Use `std::optional<T>` for "might not have a value."
- Use `enum class Error` + result types for operations that can fail meaningfully.
- Use `assert()` / `configASSERT()` for invariant violations in debug builds.
- Log errors via the structured logging utility; never silently swallow failures.

```cpp
enum class ConfigError
{
    FileNotFound,
    ParseFailed,
    WriteFailed,
};

using ConfigResult = std::expected<JsonDocument, ConfigError>; // via include/expected.hpp polyfill
```

## Typed Config Models

- If a configuration slice has a dedicated shape, represent it with a dedicated class or struct instead of manipulating `JsonObject` fields inline at the call site.
- Typed config classes should use explicit owner-side free codec functions with concrete names placed close to the owning domain type or store.
- `ConfigurationManager` should only move opaque document bytes through `readDocument()`, `writeDocument()`, and `removeDocument()`.
- Any typed, templated, or trait-backed persistence helpers on `ConfigurationManager` are deprecated and out of bounds. Do not add or reintroduce APIs such as `readConfig<T>(...)`, `writeConfig<T>(...)`, `readJson<T>(...)`, `writeJson<T>(...)`, or any `JsonContractTraits<T>` or `DocumentTraits`-driven persistence wrapper around the manager.
- Owner-side codecs may still use ArduinoJson for JSON or MessagePack, but codec choice belongs to the owning domain rather than `ConfigurationManager`.
- Use direct `JsonObject` field access only inside owner-side free codec functions or for intentionally dynamic, schema-less payloads.
- Do not use trait-based JSON or MessagePack serialization patterns such as `JsonContractTraits<T>`, `DocumentTraits`, or similar specialization-driven codec systems for firmware-owned models, configuration DTOs, message contracts, read models, or msgbus message results.
- Do not use member-owned JSON codec methods such as static `T::fromJsonObject(...)`, `writeJsonObject(...)`, or instance `toJsonObject()` for new firmware-owned models or msgbus message types.
- Prefer explicit free codec functions with domain-owned names and placement, such as `parseControlCatalogSnapshot(...)`, `serializeControlCatalogSnapshot(...)`, `readWifiConfigDocument(...)`, `writeWifiConfigDocument(...)`, and `parseSegmentStateMessage(...)` next to the owning type or boundary.
- Add only the codec direction the owning boundary actually needs. By default, request DTOs should not grow outbound serializer helpers, and response DTOs should not grow inbound parser helpers, unless a real caller in the same change needs that reverse direction.
- Do not add reverse-direction codecs "for completeness", future-proofing, symmetry, or test convenience when no live caller needs them.
- Serializer free functions should return a fresh `JsonDocument` directly when a document result is needed; do not route new codecs through `JsonObject` return values backed by mutable cached state inside the model.
- JSON transport serialization belongs to explicit boundary-owned free codec functions, not to trait specializations or member codec methods.

## Removed Runtime Rule

- Do not add new code under `src/msgbus/`; the old runtime and registration stack were removed in Phase E.
- Put surviving transport-neutral helpers under their owning domains such as `src/render/` or `src/util/` instead of recreating a generic cross-domain control runtime folder.
- If a future replacement backlog introduces a new shared control runtime, it should arrive as explicit new architecture rather than by restoring deleted msgbus-era files.

## `[[nodiscard]]` Usage

- Use `[[nodiscard]]` when ignoring a value would usually indicate a bug, lost error, or violated contract.
- Do not add `[[nodiscard]]` broadly just to silence warnings or force every helper call site to consume a return value.
- Small codec helpers, convenience accessors, and other obvious value-producing functions do not need `[[nodiscard]]` by default unless discarding their result is semantically dangerous.

---

## Documentation

- Every public class and method gets a Doxygen-style doc comment (`///` or `/** */`).
- Use `@brief`, `@param`, `@return`, `@note` tags.
- Complex algorithms get inline comments explaining *why*, not *what*.

```cpp
/// Blends two RGBW colors using 8-bit interpolation.
/// @param c1 First color (returned when blend == 0)
/// @param c2 Second color (returned when blend == 255)
/// @param blend Interpolation factor [0..255]
/// @return The blended color
[[nodiscard]] constexpr Color colorBlend(Color c1, Color c2, uint8_t blend);
```

---

## File Organization Rules

1. **One class per file** — `OutputManager.h` declares `OutputManager`, `OutputManager.cpp` implements it.
2. **Headers are self-contained** — Every `.h` includes everything it needs. Never rely on transitive includes.
3. **Forward-declare when possible** — In headers, prefer forward declarations over `#include` to reduce compile times.
4. **Namespace everything** — Rename-target project code lives under `namespace lumalink`. Use `lumalink::render`, `lumalink::arduino`, `lumalink::native`, `lumalink::test`, and module-owned namespaces such as `lumalink::fire` for owned domains; keep `Detail` only under a real owning namespace.
5. **No implementation in headers** — Unless `constexpr`, `inline`, or template. Keep headers lightweight.
6. **Project headers live in `src/`** — Place firmware-owned `.h/.hpp` files alongside their `.cpp` in `src/**`.
7. **`include/` is for imported/backport headers** — Use `include/` for external/imported headers or C++23 backport headers (`expected.hpp`, `span.hpp`, `nanorange.hpp`).
8. **Use dependency umbrella headers only** — Import `lumalink::http` through `LumaLinkHttp.h` and `lumalink::platform` through `LumaLinkPlatform.h`; do not include dependency-internal headers.
9. **Do not add rename shims** — Do not introduce compatibility layers, aliases, forwarding headers, or bridge macros for renamed dependencies.
10. **Prefer path-stable includes** — Use explicit project-relative includes for firmware headers (example: `#include "module/ModuleRegistry.h"`).
11. **Contain LumaWave dependencies** — Keep LumaWave types out of LumaLink public headers when practical, and prefer narrow LumaWave includes inside `.cpp` files.
12. **Keep helpers in owning domains** — Put render/config/transport-neutral helpers under the domain that owns them instead of rebuilding a generic control-runtime folder.
13. **Do not reintroduce deleted runtime seams** — New shared control infrastructure must be justified by explicit replacement architecture work, not by reviving removed Phase E files.

### Canonical Rename Namespace Strategy

- Use `LumaLink` as the single root namespace for project-owned code after the rename cutover.
- Use `lumalink::render` for render-owned helpers and types rather than creating parallel effect-only namespace families.
- Use `lumalink::arduino` for Arduino-only adapters and bootstrap code under `src/platform/arduino/`.
- Use `lumalink::native` for host-native adapters and bootstrap code under `src/platform/native/`.
- Use `lumalink::test` for shared test fixtures and support code.
- Use `lumalink::<ModuleDomain>` for module-owned firmware namespaces, matching `modules/*/module.json` namespace metadata.
- Keep `Detail` only as a nested implementation namespace under an owning domain; do not create root-level or ad hoc helper taxonomies.
- Do not mirror `lumalink::http` or `lumalink::platform` namespace trees inside project-owned wrappers just for naming symmetry.

---

## Thread Safety

| Guideline | Detail |
|-----------|--------|
| **Document thread safety** | Every public method documents which task context it's safe to call from |
| **Minimize shared state** | Prefer message passing (queues) over shared mutexes |
| **Use `MutexGuard`** | Never raw `xSemaphoreTake`/`Give` — always RAII |
| **Mark non-thread-safe** | Use `// NOT THREAD SAFE — call only from render task` comments |
| **Const correctness** | `const` methods are implicitly safe for concurrent reads |

---

## Commit Messages

Follow [Conventional Commits](https://www.conventionalcommits.org/):

```
feat(modules): add MQTT module with auto-discovery
fix(rendering): correct gamma table for values near zero
refactor(kernel): extract PinManager from OutputManager
docs(effects): add guide for creating custom effects
test(config): add roundtrip serialization tests
chore(build): point local LED output dependency to NpbNext
```
