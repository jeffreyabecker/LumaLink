# Msgbus Implementation Task Rules

Purpose: provide a single reference for writing implementation tasks that touch the new `src/msgbus/` seam.

## Source Documents

These rules are distilled from:

- `docs/backlog/task-lists/006-command-query-bus-unification-backlog.md`
- `docs/vision-plan/02-coding-guidelines.md`
- `.github/copilot-instructions.md`

When these rules conflict with a more specific source-of-truth document for the affected area, follow the narrower project document and update this file if needed.

## Task Authoring Rules

- Treat `src/msgbus/` as a parallel-port seam. Tasks should add or migrate behavior under the new path without refactoring legacy command/query infrastructure in place.
- Treat the legacy `src/control/` tree as out of bounds for new msgbus work. Tasks may copy small, relevant pieces of legacy logic into the new seam when needed, but should keep that copied code self-contained under `src/msgbus/` and should not add new includes, references, dependencies, or cross-seam reach-back into `src/control/`.
- Keep the seam minimal. Do not ask for helper layers, wrappers, traits, registrar classes, or template abstractions unless the same change demonstrates a concrete repeated need.
- This seam follows the project-wide serialization rule: trait-based codecs and typed `ConfigurationManager` persistence helpers are deprecated. Require explicit, well-named free codec functions next to the owning message or boundary type.
- Do not ask for static `fromJsonObject(...)`, `writeJsonObject(...)`, `toJsonObject()`, `serialize(...)`, `deserialize(...)`, `JsonContractTraits<T>`, `DocumentTraits`, or `ConfigurationManager`-owned typed persistence wrappers in new `src/msgbus/` code.
- Ask only for codec directions that have a live caller in the same change. Do not request reverse parse or serialize helpers for completeness.
- Keep message models transport-light. Message structs should carry `MessageId`, typed payload fields, and `using Result = ...`; JSON policy belongs in boundary helpers, not member methods.
- Prefer direct `HandlerRegistration<TMessage>` registration with focused lambdas or free functions. Do not ask for dedicated `*MessageHandlers` forwarding classes when registration can capture the real owner directly.
- Treat registration owners as fixed implementation details. Prefer a file-local or detail-namespace owner constant such as `EffectCatalogOwner`, and register with that constant directly instead of exposing an owner parameter on `register...Messages(...)` for tests or callers to override.
- Keep `register...Messages(...)` helpers closed over their owner label. Author tasks so the registration function selects its owner internally through a file-local or `Detail` namespace constant, instead of threading owner selection through the public API.
- Apply deep namespacing to all msgbus code. New message contracts, result DTOs, registration helpers, codecs, and local implementation details should live under `PicoLED::MsgBus` at the root, and under `PicoLED::MsgBus::<FolderName>` for subfolders using the folder name in PascalCase, for example `PicoLED::MsgBus::Rendering` or `PicoLED::MsgBus::Rendering::Detail`.
- Keep handlers and helpers concrete. Prefer one readable function per endpoint over generic utility stacks.
- Name msgbus helper functions by concrete responsibility and concrete type. Prefer names such as `validateSystemGlobalLightState(...)`, `serializeEffectCatalogSnapshot(...)`, and `parsePaletteCatalogEntry(...)` over generic names such as `validate(...)`, `serialize(...)`, `deserialize(...)`, `toJsonDocument(...)`, or `fromJsonObject(...)`.
- Use standard-library string parsing and ownership rules from the coding guidelines: prefer `std::string_view` for read-only parsing, `std::string` for owned state, and standard operations such as `find()`, `starts_with()`, `substr()`, and `std::from_chars()` instead of bespoke helpers.
- Default to integer-domain math. Do not introduce floating-point helpers unless the algorithm or API actually requires them.
- Use `[[nodiscard]]` intentionally. Do not ask for blanket annotation of parse, serialize, or helper functions unless discarded results would normally indicate a bug.
- Keep changes targeted. Tasks should not bundle UI work, adapter redesign, preset work, or unrelated cleanup into msgbus implementation phases.

## Known-Good Reference

Use these files as the in-bounds implementation reference for new `src/msgbus/` work:

- `src/msgbus/system/SystemControlMessages.h`
- `src/msgbus/system/SystemControlMessageRegistration.h`

They are the known-good examples for:

- free codec placement
- local validation helpers
- direct `HandlerRegistration<TMessage>` usage
- hard-coded owner identifiers as an internal registration detail
- avoiding wrapper-only handler classes
- specific helper naming such as `validateXXX`, `serializeXXX`, and `parseXXX`

## Out-of-Bounds Patterns To Reject In Tasks

Do not author tasks that ask for any of the following in `src/msgbus/`:

- `JsonContractTraits<T>`
- `DocumentTraits`
- static `fromJsonObject(...)` methods on msgbus DTOs or message contracts
- member-owned `writeJsonObject(...)` or `toJsonObject()` methods on msgbus DTOs
- typed or trait-backed `ConfigurationManager` persistence helpers used as msgbus codec infrastructure
- generic `serialize(...)` or `deserialize(...)` methods or free functions without a concrete type-specific suffix
- public or overrideable owner parameters on `register...Messages(...)` helpers when the owner is only an internal registration label
- reverse codec directions with no live caller in the same change
- generic wrapper classes added only to forward to an existing owner or service
- new msgbus message, DTO, registration, codec, or helper types declared outside the `PicoLED::MsgBus` namespace tree or outside the matching `PicoLED::MsgBus::<FolderName>` namespace for their owning subfolder
- new includes, helper calls, type references, or other dependencies from `src/msgbus/` back into the legacy `src/control/` tree, even when legacy control code is used as a copy source
- large refactors that mix msgbus unification with unrelated runtime, adapter, or UI changes

## Related General Rules

These msgbus-specific rules sit on top of the general project rules in:

- `docs/vision-plan/02-coding-guidelines.md`
- `.github/copilot-instructions.md`

Pay particular attention to:

- Allman braces and 4-space indentation
- `std::string` over Arduino `String` unless an external API requires `String`
- standard-library parsing over bespoke string helpers
- integer math by default
- minimal, targeted edits