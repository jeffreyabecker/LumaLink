# Native Runtime Logger Config Initialization Backlog

Purpose: define the minimum implementation work needed to initialize native-host logger sinks from `data/config/native_runtime/logger.json` during `NativeRuntimeHost` startup, while preserving a safe fallback path when config is missing or invalid.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `modules/native_runtime/firmware/NativeRuntimeHost.cpp`
- `modules/native_runtime/firmware/NativeRuntimeHost.h`
- `modules/native_runtime/firmware/LoggerSinks.h`
- `src/LoggerFactory.h`
- `data/config/native_runtime/logger.json`
- `docs/usage/app-state-ownership.md`
- `docs/vision-plan/09-build-system.md`

## Current State

- `NativeRuntimeHost::installLogSink()` is a stub and runs early in `NativeRuntimeHost::start()` before directory validation and `app_.setUp()`.
- The native runtime already owns the required logger seams:
  - `NativeRuntimeHost` owns `LoggerFactory loggerFactory_`.
  - `LoggerFactory` can register sink callbacks.
  - `LoggerSinks.h` already contains native sink types and formatter helpers.
- The checked-in config currently uses one default sink definition:

```json
{
    "default": {
        "level": "info",
        "sink": {
            "type": "console",
            "useStdErr": true,
            "formatter": "ColoredConsole"
        }
    }
}
```

## Implementation Goal

On native-host startup, `NativeRuntimeHost::installLogSink()` should:

- locate and parse `configRoot/native_runtime/logger.json`
- build the configured sink and formatter for the default logger pipeline
- register that sink with `loggerFactory_`
- fall back to a safe default console sink if the config file is missing, malformed, or unsupported
- emit enough diagnostics to make bootstrap failures understandable without depending on the configured logger already working

## Scope Guardrails

- Start with the currently checked-in single `default.sink` shape. Do not expand to multi-sink arrays unless the config format is explicitly widened in the same change.
- Treat `default` as mandatory bootstrap routing state and always register its sink first.
- Treat every root-level key other than `default` as a source-prefix route rather than a second unrelated global sink definition.
- Keep config decoding local to the native runtime boundary. Do not introduce generic trait-based persistence helpers or typed `ConfigurationManager` logging APIs.
- Use well-named free functions or boundary-local helpers for config parsing and sink creation.
- Prefer sharing concrete sink instances when multiple routes resolve to the same physical output so the runtime does not create competing locks for the same console or file target.
- Avoid making app bootstrap depend on successful logging config parse. Invalid logging config should degrade to fallback logging, not prevent startup.

## Key Routing Concepts

- `default` is always the first `LoggerFactory` sink registration and acts as the catch-all route.
- Every root-level key other than `default` is a source-prefix override. Only log events whose `source` starts with that key should flow to that route.
- Prefix routes should be registered after `default` so they are inserted at the front and take precedence over the catch-all route in `LoggerFactory`.
- Sink construction should collapse equivalent outputs where possible so multiple routes targeting the same console stream or file path share one sink implementation rather than layering competing locks.

## Task List

### 1. Define the supported config contract

- Status: `todo`
- Confirm the first supported schema is exactly:
  - `default.level` as a string log-level threshold
  - `default.sink.type` with `console` and `file`
  - `default.sink.useStdErr` for console sinks
  - `default.sink.filePath` and `default.sink.appendToFile` for file sinks
  - `default.sink.formatter` with at least `Default` and `ColoredConsole`
- Confirm that each additional root-level object key is interpreted as a source-prefix route using the same sink-definition shape as `default`.
- Decide whether unsupported keys are ignored or diagnosed; prefer diagnosis without hard failure.

### 2. Add native-runtime config decode helpers

- Status: `todo`
- Add boundary-local helpers near the native runtime logging seam to:
  - parse formatter names into formatter factories
  - parse sink definitions into concrete sink construction parameters
  - parse log levels into `LogLevel` threshold behavior
  - parse root-level prefix routes into `starts_with` filter rules
- Keep parse results explicit and validation-focused. Prefer returning `std::optional`, `std::expected`, or equivalent local result objects over throwing exceptions from startup code.

### 3. Resolve the logger config file path from the native runtime path policy

- Status: `todo`
- Build the path from `paths_.configRoot / "native_runtime" / "logger.json"`.
- Do not hardcode repo-relative development paths inside runtime code.
- Treat a missing file as a recoverable case that selects fallback console logging.

### 4. Implement file loading and JSON parsing in `installLogSink()`

- Status: `todo`
- Read the file through the existing native/runtime filesystem boundary when practical; otherwise use the smallest native-local file read path already consistent with this module.
- Parse JSON with the existing ArduinoJson dependency already used by the native runtime.
- On parse failure:
  - install fallback console logging immediately
  - record a diagnostic message that includes the path and parse failure reason when available

### 5. Build formatter selection from config

- Status: `todo`
- Map formatter names to the helpers already present in `LoggerSinks.h`:
  - `Default` -> `makeDefaultFormatter()`
  - `ColoredConsole` -> `makeColoredConsoleFormatter()`
- Define one clear fallback rule for unknown formatter names. Recommended behavior:
  - use `Default`
  - emit a startup diagnostic that the requested formatter name is unsupported

### 6. Build sink selection from config

- Status: `todo`
- For `console`, construct `ConsoleLoggerSink` with the selected formatter and `useStdErr` option.
- For `file`, construct `FileLoggerSink` with the selected formatter, file path, and append mode.
- Decide whether file paths are relative to `paths_.logsRoot`, `paths_.dataRoot`, or the process working directory.
  - Recommended behavior: if `filePath` is relative, resolve it under `paths_.logsRoot`.
- If two config routes resolve to the same physical sink target and formatter, reuse one sink instance/callback instead of constructing duplicates.
- Unknown sink types should degrade to fallback console logging plus a diagnostic.

### 7. Apply level filtering at registration time

- Status: `todo`
- Convert `default.level` into a `LoggerFactory::addSink(..., filter)` predicate.
- Ensure the filter checks `event.level >= configuredMinLevel`.
- For non-`default` root keys, combine the level filter with a source-prefix filter that checks `std::string_view(event.source).starts_with(prefix)`.
- Keep sink registration order intentional now that `LoggerFactory` inserts new sinks at the front:
  - register `default` first
  - register prefix routes afterward so they take precedence over the catch-all route

### 8. Add a safe fallback sink path

- Status: `todo`
- If config load, parse, formatter selection, or sink construction fails, register a default console sink with `makeDefaultFormatter()` or a direct `ConsoleLoggerSink` equivalent.
- Fallback setup must be small, deterministic, and free of additional config dependencies.
- Ensure there is never a startup path where `loggerFactory_` is left without a usable sink.

### 9. Surface bootstrap diagnostics clearly

- Status: `todo`
- Decide where logging-config diagnostics should go before the configured logger is active.
- Recommended first step:
  - write direct bootstrap messages to `std::cerr`
  - also append them to the native runtime diagnostics collection when appropriate
- Keep these diagnostics concise and path-specific.

### 10. Add focused native tests

- Status: `todo`
- Add targeted tests for:
  - missing `logger.json` falls back to console logging
  - malformed JSON falls back and records a diagnostic
  - `console` sink config installs expected formatter behavior
  - `file` sink config resolves file output and append mode correctly
  - unknown formatter and sink names fall back safely
  - `default.level` suppresses lower-severity events
  - non-`default` root keys only match log sources with the configured prefix
  - `default` is registered first and prefix routes override it because later registrations are inserted at the front
  - equivalent routes reuse the same underlying sink target instead of creating competing lock owners
- Prefer focused native-runtime tests over broad app-startup integration unless the assertion genuinely depends on full bootstrap.

### 11. Update checked-in config and docs together

- Status: `todo`
- Keep `data/config/native_runtime/logger.json` aligned with the first supported runtime contract.
- If formatter names or path-resolution rules become part of the intended contract, document them in a short native-runtime logging note or the nearest existing usage doc.

## Suggested Delivery Order

1. Define the minimal supported config contract and fallback rules.
2. Add local parse helpers for formatter, sink, and level selection.
3. Implement `installLogSink()` file load and fallback behavior.
4. Add focused native tests.
5. Update checked-in config and documentation to match the implemented contract.

## Exit Criteria

This backlog is complete when:

- native-host startup reads `config/native_runtime/logger.json` from the resolved data root
- the configured sink and formatter are installed through `LoggerFactory`
- `default` is always the baseline catch-all sink and additional root keys act as source-prefix routes
- unsupported or invalid config degrades to deterministic fallback console logging
- the selected minimum level is enforced via sink registration filtering
- equivalent routes reuse concrete sink instances where appropriate to avoid redundant locking around the same output target
- focused native tests cover success and fallback paths
- checked-in config and documentation match the implemented contract