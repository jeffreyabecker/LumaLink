# PicoLED Message Bus Unification Backlog

Purpose: replace the duplicated command/query bus infrastructure with one unified message path built around typed message dispatch, shared registration ownership, and one runtime execution model.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: Phase C new-path runtime, typed document-backed envelopes, binding registry, endpoint registrar, and `JsonDocument` dispatcher seams are implemented under `src/msgbus/`; legacy caller migration not started.

The repo currently has two buses that are functionally equivalent in their registry and dispatch shape, but still maintain separate implementations and vocabulary:

- `CommandBus` and `QueryBus` both register handlers by `TypeKey`, reject duplicate registrations, unregister by owner, enumerate owner registrations, and dispatch through a typed handler interface.
- Both buses normalize caller-visible success results by restoring the active `correlationId` and filling default success `code` and `message` values when handlers leave them blank.
- `QueryContext` is already an alias of `CommandContext`, which means the runtime invocation context is effectively shared today.
- `QueryBus` currently depends on `CommandBus.h` for common concepts and helpers such as `HasBusTypeKey`, `IsCommandContract`, `busTypeKey()`, `ControlSource`, and `CommandContext`.
- The remaining differences are largely historical API seams rather than evidence of two fundamentally different transport paths.

The problem is not that commands and queries need better coordination. The problem is that the code still models one message system as two buses.

## Current Audit Summary

The current divergence is smaller than the code layout suggests:

- `CommandBus` stores `std::vector<CommandRegistration>` and `QueryBus` stores `std::vector<QueryRegistration>`, but the registration payloads are structurally identical: `typeKey`, `owner`, and `handler`.
- Both buses implement the same owner-lifecycle behavior with separate `findRegistration()`, `unregisterOwner()`, `registeredTypeKeysForOwner()`, and `handlerCount()` code paths.
- Both buses dispatch by static-casting a stored base handler pointer back to the typed handler interface after type-key lookup.
- Both buses rely on `TType::TypeKey` and the same contract constraints for typed dispatch, but the shared concept is named `IsCommandContract` even when used for queries.
- The query side already imports command-side infrastructure directly, which is a layering smell even though the underlying functionality is legitimately shared.
- Request and response envelopes are heavier than they need to be and currently encourage unnecessary wrapping around otherwise typed in-process messages.
- Any request or response type that stores its payload as a serialized string invites double-serialization, which wastes memory, CPU time, and temporary allocations.
- Serialization should be owned by the control-module boundary and adapters, not by the in-process message contracts or bus envelopes themselves.
- The native command and query tests both prove the same registration lifecycle rules independently, which is good coverage but also evidence of repeated infrastructure.

Recommended naming direction for shared helpers:

- Rename `HasBusTypeKey` to `HasMessageId`.
- Rename `TypeKey` to `MessageId` anywhere the identifier is part of the shared message-bus vocabulary.
- Replace command-centric contract naming with message-centric naming where the helper is genuinely shared.
- Use one shared invocation context type if command and query contexts remain structurally identical.
- Keep command/query terminology only where it adds domain clarity for specific message types or handler intent.

Recommended unification boundary:

- Shared runtime: handler registry storage, duplicate-registration checks, owner-based lifecycle operations, message-id lookup, dispatch entry points, correlation propagation, and equivalent result normalization.
- Message-specific layer: concrete message payload types, result payload types, and any domain-specific helper aliases that remain useful at call sites, without string-owned serialized payload copies.
- Serialization boundary: a dispatcher-wrapper owned by the control module accepts inbound `JsonDocument`, decodes it into a typed message, dispatches through `MessageBus`, and encodes the typed result back into an outbound `JsonDocument`.
- Legacy compatibility layer: temporary adapters or aliases only where needed to migrate existing callers incrementally.

Recommended serialization-boundary design:

- Keep `MessageBus` fully typed and unaware of JSON transport concerns.
- Introduce a control-module-owned dispatcher wrapper that accepts transport-shaped JSON and returns transport-shaped JSON.
- Register serialization and deserialization separately from message contracts, so a message type does not need to satisfy a serialization concept just to participate in in-process dispatch.
- Resolve the target message type from `MessageId`, decode the inbound JSON payload into the typed message object, dispatch it through `MessageBus`, and serialize the typed result into the response document.
- Keep JSON decoding and encoding policies at the wrapper boundary so in-process handlers and message contracts never need to own serialized payload strings.
- Allow multiple adapters such as HTTP, serial, or tests to share the same dispatcher wrapper rather than each adapter reimplementing message lookup and serialization behavior.
- Do not use trait-based JSON serialization such as `JsonContractTraits<T>` in the new `src/msgbus/` path.
- Do not add member-owned JSON codec methods such as `T::fromJsonObject(...)` or `value.toJsonObject(...)` on new `src/msgbus/` models.
- Prefer explicit free codec functions such as `parseThing(const JsonObjectConst&)` and `toJsonDocument(const Thing&)` so JSON behavior remains visible and local to the transport seam.
- Add only the codec direction the boundary actually needs. By default, request/message types should not grow `toJsonDocument(const TMessage&)`, and response/result types should not grow `parseThing(const JsonObjectConst&)` helpers unless a real caller needs that reverse direction.
- `toJsonDocument(const T&)` should return a fresh `JsonDocument` for the serialized value rather than mutating or exposing internal model state.

Recommended serializer registration model:

- Keep message registration and serializer registration as separate concerns.
- Register a serializer binding at the control boundary for each externally reachable `MessageId`.
- A serializer binding should know how to decode request JSON into the typed message and how to encode the typed result back into response JSON.
- In-process code may dispatch typed messages directly through `MessageBus` without any serializer registration at all.
- Only message ids exposed through transport adapters need serializer bindings.
- Serializer bindings should call explicit free codec helpers rather than relying on type traits, member codec methods, or hidden per-type JSON specialization.

## Implementation Task Authoring Guardrails

For task-authoring rules for the new `src/msgbus/` path, use `docs/usage/msgbus-implementation-task-rules.md` as the explicit reference document.

Recommended registration helper model:

- Provide one control-layer helper that registers the typed handler with `MessageBus` and the JSON binding with the boundary registry in one call.
- Service setup code should use that helper so externally reachable messages do not require two separate registration steps.
- Module-facing code that only needs transport-style dispatch should depend on a `JsonDocument` dispatcher interface rather than on typed bus internals.
- Typed dispatch remains available for in-process call sites that benefit from compile-time message/result types.

## Non-Goals

- Do not preserve separate runtime bus types merely to keep command/query naming alive.
- Do not try to retrofit the existing command/query bus surface to serve both the legacy path and the new message-bus path at the same time.
- Do not keep serialization-era error-handling complexity that is no longer required by the system.
- Do not keep request or response envelope designs that store in-process payloads as strings.
- Do not introduce or extend trait-based JSON serialization in `src/msgbus/`.
- Do not introduce member-owned JSON codec methods in new `src/msgbus/` models.
- Do not rely on hidden JSON conversion conventions when explicit free codec functions and explicit boundary bindings make the transport seam readable.
- Do not add `[[nodiscard]]` broadly just to quiet helper-level warnings; use it only when accidental discard would usually indicate a bug or lost error.
- Do not reference old-system implementation code from the new `src/msgbus/` path when porting old behavior; copy it and adapt it for the new surface instead.
- Do not start porting handler implementations into the new system until the shared runtime, serialization boundary, and caller migration seams are in place.
- Do not alter or retire existing legacy classes while the new `src/msgbus/` path is still being implemented and vetted.
- Do not treat legacy-system deletion as part of the implementation phases that build the new path; keep legacy retirement in a separate later phase after the new path is fully implemented and verified.
- Do not introduce a highly abstract template stack if one readable message bus type with focused helpers achieves the same result with less complexity.
- Do not couple this work to transport-adapter redesign, web UI work, or control-catalog restructuring.
- Do not block unification on philosophical CQRS purity when the runtime mechanics are already one message system.

## Proposed Internal Shape

The exact implementation can stay flexible, but the intended direction should look like this:

```cpp
template <typename THandlerBase>
struct OwnedMessageRegistration
{
    std::string_view messageId;
    std::string_view owner;
    THandlerBase* handler = nullptr;
};

template <typename THandlerBase>
class OwnedMessageRegistry
{
  public:
    bool registerHandler(std::string_view messageId, std::string_view owner, THandlerBase& handler);
    void unregisterOwner(std::string_view owner);
    auto registeredMessagesForOwner(std::string_view owner) const;
    std::size_t handlerCount() const;

    THandlerBase* find(std::string_view messageId);
    const THandlerBase* find(std::string_view messageId) const;
};

class MessageBus
{
  public:
    template <typename TMessage>
    auto dispatch(const TMessage& message, const MessageContext& context) -> typename TMessage::Result;
};

class JsonMessageBindingRegistry
{
  public:
    template <typename TMessage>
    void registerBinding(std::string_view messageId,
                         MessageDecoder<TMessage> decoder,
                         MessageEncoder<typename TMessage::Result> encoder);

    [[nodiscard]] const JsonMessageBinding* find(std::string_view messageId) const;
};

class MessageEndpointRegistrar
{
  public:
    MessageEndpointRegistrar(MessageBus& messageBus,
                             JsonMessageBindingRegistry& bindingRegistry);

    template <typename TMessage, typename THandler>
    void registerEndpoint(std::string_view owner,
                          THandler& handler,
                          MessageDecoder<TMessage> decoder,
                          MessageEncoder<typename TMessage::Result> encoder);
};

class IJsonDocumentDispatcher
{
  public:
    virtual ~IJsonDocumentDispatcher() = default;

    [[nodiscard]] virtual JsonDocument dispatch(const JsonDocument& requestDocument,
                                                const MessageContext& context) const = 0;
};

class JsonDocumentMessageDispatcher : public IJsonDocumentDispatcher
{
  public:
    JsonDocumentMessageDispatcher(MessageBus& messageBus,
                                  const JsonMessageBindingRegistry& bindingRegistry);

    [[nodiscard]] JsonDocument dispatch(const JsonDocument& requestDocument,
                                        const MessageContext& context) const override;
};

struct GetActivePaletteMessage
{
    static constexpr std::string_view MessageId = "palette.getActive";

    struct Result
    {
        std::string paletteId;
        std::string paletteName;
    };
};

class GetActivePaletteHandler
{
  public:
    using Message = GetActivePaletteMessage;

    [[nodiscard]] Message::Result handle(const Message& message, const MessageContext& context) const;
};

// Control-module setup sketch:
// JsonMessageBindingRegistry bindingRegistry;
// MessageEndpointRegistrar registrar(messageBus, bindingRegistry);
// registrar.registerEndpoint<GetActivePaletteMessage>(
//     "palette-service",
//     getActivePaletteHandler,
//     decodeGetActivePaletteMessage,
//     encodeGetActivePaletteResult);
//
// JsonDocumentMessageDispatcher dispatcher(messageBus, bindingRegistry);
// IJsonDocumentDispatcher& moduleDispatcher = dispatcher;

// Request shape handled by the dispatcher wrapper.
// {
//   "messageId": "palette.getActive",
//   "payload": {}
// }
//
// Response shape returned by the dispatcher wrapper.
// {
//   "messageId": "palette.getActive",
//   "ok": true,
//   "payload": {
//     "paletteId": "sunset",
//     "paletteName": "Sunset"
//   }
// }
```

With that shape:

- One shared bus owns the registry and exposes one typed dispatch path over the same storage.
- Handlers remain strongly typed by message contract even though runtime dispatch is unified.
- Message categories such as commands and queries become descriptive traits of specific messages, not separate transport lanes.
- Message payloads stay typed in memory; only boundary adapters serialize or deserialize them.
- The new implementation lives under `src/msgbus/` as a parallel port until caller migration is complete.
- Shared context-factory helpers, if needed, should be separate utilities rather than extra template parameters pushed through the registry itself.
- A message type carries a stable `MessageId`, its typed payload fields, and its typed result contract.
- A handler accepts the typed message plus `MessageContext` and returns the typed `Result` directly, without string-backed envelope payloads.
- `JsonDocumentMessageDispatcher` is the transport-facing seam that converts between JSON documents and typed in-process messages.
- `JsonMessageBindingRegistry` is the explicit registration point for JSON decode/encode behavior at the control boundary.
- `MessageEndpointRegistrar` is the convenience layer that lets a service register both typed handling and JSON binding in one call.
- Adapters hand JSON into the dispatcher wrapper and receive JSON out, while the shared bus and handlers remain JSON-agnostic.
- Message types do not need to implement or satisfy a serialization concept just to participate in the bus; only transport-exposed message ids need registered bindings.
- Modules that only need transport-style dispatch can depend on `IJsonDocumentDispatcher` and work exclusively with `JsonDocument`.

## Migration Strategy

The migration should stay incremental and keep the behavior readable throughout.

1. Create the new message-bus implementation as a parallel port under `src/msgbus/` without changing the existing command/query bus surface.
2. Introduce message-centric shared helpers and names inside the new port first, without changing observable legacy runtime behavior.
3. Re-implement registry ownership and lookup logic in the new path instead of making old and new code share one implementation.
4. Introduce the unified message bus and supporting types inside `src/msgbus/`.
5. Remove string-backed request/response payload storage so in-process dispatch no longer double-serializes message content.
6. Introduce explicit serializer binding registration at the control boundary so JSON transport concerns are configured separately from message contracts.
7. Introduce a unified endpoint-registration helper so services can register typed handling and JSON binding together.
8. Introduce the `JsonDocument` dispatcher wrapper so serialization is centralized at the control boundary rather than spread across buses and adapters.
9. Expose a `JsonDocument`-only dispatch interface for modules that should not depend on typed message-bus internals.
10. Add new-path tests alongside each `src/msgbus/` seam as it is introduced, without rewriting legacy-system tests around the old buses.
11. Update docs as the implementation seams become real.
12. After the new message-bus runtime, boundary serialization, registration helpers, and verification coverage are complete, plan a separate replacement phase for caller migration, handler porting, and legacy retirement.

This keeps the refactor focused on the root cause: duplicated message infrastructure and unnecessary type-level separation, while avoiding a destabilizing in-place rewrite of the current control surface.

## Backlog Phases

## Phase A - Define The Message Boundary

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CQBUS-01 | done | Define the parallel-port strategy for implementing the new bus under `src/msgbus/` without rewriting the legacy surface in place | none | The repo has one agreed implementation strategy covering folder placement, migration boundaries, and coexistence with the legacy control buses |
| CQBUS-02 | done | Audit and document which behaviors are truly universal message-bus mechanics versus legacy command/query vocabulary | CQBUS-01 | The repo has one agreed boundary note identifying what belongs to the shared message path and what is only compatibility surface area |
| CQBUS-03 | done | Define message-centric naming for shared registry, dispatch, and contract helpers | CQBUS-02 | Shared infrastructure in `src/msgbus/` no longer depends on command-centric names, and shared identifiers are renamed from `TypeKey`/`HasBusTypeKey` to `MessageId`/`HasMessageId` |
| CQBUS-04 | done | Define the public `MessageBus` API and migration shape for existing command/query callers | CQBUS-02, CQBUS-03 | The repo has one agreed shared bus surface with explicit typed dispatch and a clear compatibility story |

## Phase B - Extract Shared Registry Infrastructure

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CQBUS-05 | done | Create the `src/msgbus/` structure and port shared owner/message-id registration storage and lookup helpers into the new message-bus core | CQBUS-01, CQBUS-02 | The new message-bus registry exists under `src/msgbus/` and does not rely on old bus headers for its implementation |
| CQBUS-06 | done | Implement `unregisterOwner()`, `registeredMessagesForOwner()`, and `handlerCount()` in the new shared registry/helper layer | CQBUS-05 | Owner-lifecycle behavior is implemented once for the unified message path |
| CQBUS-07 | done | Introduce shared typed handler dispatch over the new registry | CQBUS-04, CQBUS-05, CQBUS-06 | Message dispatch uses one implementation seam under `src/msgbus/` rather than parallel command/query dispatch stacks |

## Phase C - Build Out The New Message Runtime

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CQBUS-08 | done | Introduce one shared invocation context type and helper construction path inside `src/msgbus/` based on the currently identical legacy contexts | CQBUS-03, CQBUS-07 | Context creation and propagation live behind one new-path implementation seam without altering the legacy classes |
| CQBUS-09 | done | Re-implement analogous post-handler normalization helpers for correlation-id and default success code/message inside `src/msgbus/` | CQBUS-07, CQBUS-08 | The new message path has its own normalization helpers for conceptually similar behavior without modifying the legacy buses |
| CQBUS-10 | done | Remove string-backed request/response payload storage from new in-process message contracts and envelopes | CQBUS-04, CQBUS-07 | The unified new path no longer stores payload content as strings and no longer double-serializes in-process message data |
| CQBUS-11 | done | Introduce a control-module-owned JSON binding registry in `src/msgbus/` that maps `MessageId` values to decode/encode functions | CQBUS-04, CQBUS-08, CQBUS-10 | Serialization registration is explicit, transport-owned, and separate from message contract requirements |
| CQBUS-12 | done | Introduce a service-facing endpoint registrar in `src/msgbus/` that can register typed handlers and JSON bindings together in new-path setup code | CQBUS-07, CQBUS-10, CQBUS-11 | The new path has one helper for typed handler registration plus JSON binding registration without altering existing service setup |
| CQBUS-13 | done | Introduce a control-module-owned `JsonDocument` dispatcher wrapper over `MessageBus` in `src/msgbus/` | CQBUS-08, CQBUS-10, CQBUS-11, CQBUS-12 | Transport adapters can dispatch by passing `JsonDocument` into one shared wrapper that performs message lookup, decode, dispatch, and encode |
| CQBUS-14 | done | Expose a `JsonDocument`-only dispatcher interface for new-path and future module-facing dispatch where typed bus knowledge is unnecessary | CQBUS-13 | The new path exposes `JsonDocument` dispatch without requiring existing modules or legacy classes to change |
| CQBUS-15 | done | Port any reused legacy behavior into `src/msgbus/` by copying and adapting code rather than referencing old-system implementations | CQBUS-05, CQBUS-08, CQBUS-09, CQBUS-10, CQBUS-11, CQBUS-12, CQBUS-13, CQBUS-14 | The new path does not depend on old command/query bus implementation code for runtime behavior |

## Phase D - Add Tests Along The Way

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CQBUS-19 | done | Add lifecycle tests alongside the new registry/helper seam to prove duplicate-registration rejection, owner cleanup, and message-id listing remain correct | CQBUS-06 | The new shared lifecycle suite fails if registration behavior diverges unintentionally inside the unified runtime |
| CQBUS-20 | done | Add new-path dispatch tests as the runtime surface is introduced to prove messages with different categories execute correctly through the same path | CQBUS-10, CQBUS-11, CQBUS-12, CQBUS-13, CQBUS-14, CQBUS-15 | Tests prove that commands, queries, and future message types use one transport path without losing typed behavior |
| CQBUS-21 | done | Add regression coverage alongside the new payload model proving in-process dispatch does not require string-backed payload storage or double-serialization | CQBUS-10, CQBUS-11, CQBUS-12, CQBUS-13, CQBUS-14, CQBUS-15 | Tests fail if request or response payloads are serialized into intermediate strings during normal in-process dispatch |
| CQBUS-22 | done | Add wrapper-level tests when the dispatcher wrapper is introduced for `JsonDocument` request decode, typed dispatch, and `JsonDocument` response encode | CQBUS-11, CQBUS-12, CQBUS-13, CQBUS-14, CQBUS-15, CQBUS-18 | Tests prove the dispatcher wrapper accepts `JsonDocument`, routes by `MessageId`, and returns the expected JSON response envelope |
| CQBUS-23 | done | Add binding-registry tests when explicit serializer registration is introduced | CQBUS-11, CQBUS-12, CQBUS-13 | Tests prove serialization is registered at the boundary and not inferred from message concepts |
| CQBUS-24 | done | Add registrar tests when the service registration helper is introduced to prove one-call handler and JSON binding registration still dispatches correctly | CQBUS-12, CQBUS-13 | Tests prove the convenience registrar wires typed handling and boundary serialization together consistently |
| CQBUS-25 | done | Add module-facing dispatcher tests when the `JsonDocument`-only interface is introduced | CQBUS-13, CQBUS-14 | Tests prove new-path module-facing code can dispatch through the JSON interface alone |
| CQBUS-26 | todo | Add regression coverage proving the new `src/msgbus/` path does not reference old command/query bus implementation code | CQBUS-15 | Tests or compile-time checks fail if the new message-bus runtime depends on old-system implementation files |
| CQBUS-27 | todo | Add replacement-readiness tests proving the new path is fully implemented and vetted before any caller migration or legacy retirement is allowed to begin | CQBUS-20, CQBUS-21, CQBUS-22, CQBUS-23, CQBUS-24, CQBUS-25, CQBUS-26 | Tests prove the new runtime and transport seams are sufficiently complete to gate a later replacement phase |
| CQBUS-28 | todo | Add regression coverage for the intended include and layering boundary so new message infrastructure no longer depends on command-owned headers or symbols | CQBUS-03, CQBUS-10, CQBUS-15 | The compile-time seam reflects a small shared message infrastructure layer |

## Phase E - Documentation And Ownership Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CQBUS-29 | done | Update `08-control-interfaces.md` to describe the `src/msgbus/` parallel-port strategy, explicit serializer registration, endpoint registration helpers, deferred replacement, boundary-owned `JsonDocument` serialization, and the requirement that legacy classes remain unchanged until a later replacement phase | CQBUS-10, CQBUS-11, CQBUS-12, CQBUS-13, CQBUS-14, CQBUS-15 | The control-interfaces doc explains the unified message path, binding registry, endpoint registrar, `JsonDocument` dispatcher wrapper, parallel-port coexistence, and the deferred replacement policy |
| CQBUS-30 | done | Update `app-state-ownership.md` to reflect the ownership and lifecycle of shared message-bus registry/helper state in `src/msgbus/` | CQBUS-06, CQBUS-08, CQBUS-11, CQBUS-12, CQBUS-14 | The state-ownership doc makes it clear how the unified message infrastructure, registration helpers, and boundary serialization registry are owned and initialized while the legacy classes remain in place |
| CQBUS-31 | done | Update `cqrs-contract-boundaries.md` so command/query terminology is documented as message categorization rather than separate runtime transport | CQBUS-03, CQBUS-29 | The CQRS boundary doc no longer implies that queries or commands require distinct bus implementations |

## Phase F - Existing Contract Port Checklist

This phase is the concrete burn-down list for legacy command/query contracts that still need to move onto the unified `src/msgbus/` path once the replacement phase begins. The checklist is grouped by current ownership so migrations can stay isolated and provable.

Proposed HTTP-like message-id convention for replacement-phase ports:

- Use lowercase verb-plus-path ids such as `get /system/state` and `delete /rendering/output`.
- Treat the method token as message intent: `get` for reads, `post` for action-style or collection-append writes, `put` for replace-or-upsert of a specific resource or subresource, and `delete` for removal.
- Prefer noun-based resource paths over command/query vocabulary in the id itself.
- Do not use path parameters or path templates in message ids; any identifying key, selector, or stage index must stay in the typed JSON payload/query contract.
- Use distinct path nouns when collection-style and single-resource operations would otherwise collide, for example `/palettes` for catalog reads versus `/palette` for keyed reads.
- Prefer resource collections for catalogs: `/effects`, `/palettes`, `/modules`.
- Use action-style `post` routes only when the operation is not naturally a resource replacement, such as rebooting the device.
- Treat the current system-command port as the known-good implementation pattern for this naming rule: [src/msgbus/system/SystemControlMessages.h](c:/ode/pled/src/msgbus/system/SystemControlMessages.h) defines the path-free message ids and DTO boundary, while [src/msgbus/system/SystemControlMessageRegistration.h](c:/ode/pled/src/msgbus/system/SystemControlMessageRegistration.h) shows the matching registration and payload/result wiring.

System commands:
- [x] `RebootCommand`: `command.system.reboot` -> `post /system/reboot` from [src/control/contracts/system/commands/RebootCommand.h](c:/ode/pled/src/control/contracts/system/commands/RebootCommand.h)
- [x] `TurnOffLightsCommand`: `command.system.lights.off` -> `post /system/global-light-state` from [src/control/contracts/system/commands/TurnOffLightsCommand.h](c:/ode/pled/src/control/contracts/system/commands/TurnOffLightsCommand.h)

System and catalog queries:
- Current state: the control catalog query already has a unified-path implementation via [src/msgbus/control/ControlCatalogMessages.h](c:/ode/pled/src/msgbus/control/ControlCatalogMessages.h) and the built-in catalog handling in [src/msgbus/MessageBus.h](c:/ode/pled/src/msgbus/MessageBus.h); the remaining system and catalog queries below are still pending ports, except for `GetSystemStateQuery`, `GetPaletteQuery`, and `GetModuleCatalogQuery`, which are specifically skipped rather than carried forward as supported unified-path surfaces.
- [ ] `GetSystemStateQuery`: `query.system.state` -> skipped unsupported surface from [src/control/contracts/system/queries/GetSystemStateQuery.h](c:/ode/pled/src/control/contracts/system/queries/GetSystemStateQuery.h); do not port this query to `src/msgbus/`
- [x] `GetControlCatalogQuery`: `query.control.catalog` -> `get /control/catalog` from [src/control/contracts/catalog/queries/GetControlCatalogQuery.h](c:/ode/pled/src/control/contracts/catalog/queries/GetControlCatalogQuery.h)
- [x] `GetEffectCatalogQuery`: `query.effect.catalog` -> `get /effects` from [src/control/contracts/effects/queries/GetEffectCatalogQuery.h](c:/ode/pled/src/control/contracts/effects/queries/GetEffectCatalogQuery.h)
- [x] `GetPaletteCatalogQuery`: `query.palette.catalog` -> `get /palettes` from [src/control/contracts/palette/queries/GetPaletteCatalogQuery.h](c:/ode/pled/src/control/contracts/palette/queries/GetPaletteCatalogQuery.h)
- [ ] `GetPaletteQuery`: `query.palette.get` -> skipped unsupported surface from [src/control/contracts/palette/queries/GetPaletteQuery.h](c:/ode/pled/src/control/contracts/palette/queries/GetPaletteQuery.h); do not port this query to `src/msgbus/`
- [ ] `GetModuleCatalogQuery`: `query.module.catalog` -> retiring unsupported surface from [src/module/ModuleCatalogContracts.h](c:/ode/pled/src/module/ModuleCatalogContracts.h); do not port this query to `src/msgbus/`

Rendering commands:
- [x] `AddOutputCommand`: `command.rendering.output.add` -> `post /rendering/outputs` from [src/control/contracts/rendering/commands/AddOutputCommand.h](c:/ode/pled/src/control/contracts/rendering/commands/AddOutputCommand.h)
- [x] `RemoveOutputCommand`: `command.rendering.output.remove` -> `delete /rendering/output` from [src/control/contracts/rendering/commands/RemoveOutputCommand.h](c:/ode/pled/src/control/contracts/rendering/commands/RemoveOutputCommand.h)
- [x] `AddSegmentDefinitionCommand`: `command.rendering.segment.add` -> `post /rendering/segments` from [src/control/contracts/rendering/commands/AddSegmentDefinitionCommand.h](c:/ode/pled/src/control/contracts/rendering/commands/AddSegmentDefinitionCommand.h)
- [x] `RemoveSegmentDefinitionCommand`: `command.rendering.segment.remove` -> `delete /rendering/segment-definition` from [src/control/contracts/rendering/commands/RemoveSegmentDefinitionCommand.h](c:/ode/pled/src/control/contracts/rendering/commands/RemoveSegmentDefinitionCommand.h)
- [x] `UpsertSegmentStateCommand`: `command.rendering.segment.state.upsert` -> `put /rendering/segment-state` from [src/control/contracts/rendering/commands/UpsertSegmentStateCommand.h](c:/ode/pled/src/control/contracts/rendering/commands/UpsertSegmentStateCommand.h)
- [x] `RemoveSegmentStateCommand`: `command.rendering.segment.state.remove` -> `delete /rendering/segment-state` from [src/control/contracts/rendering/commands/RemoveSegmentStateCommand.h](c:/ode/pled/src/control/contracts/rendering/commands/RemoveSegmentStateCommand.h)
- [x] `SetSegmentRenderModeCommand`: `command.rendering.segment.render-mode.set` -> `put /rendering/segment-state/render-mode` from [src/control/contracts/rendering/commands/SetSegmentRenderModeCommand.h](c:/ode/pled/src/control/contracts/rendering/commands/SetSegmentRenderModeCommand.h)
- [x] `SetSegmentPaletteCommand`: `command.rendering.segment.palette.set` -> `put /rendering/segment-state/palette` from [src/control/contracts/rendering/commands/SetSegmentPaletteCommand.h](c:/ode/pled/src/control/contracts/rendering/commands/SetSegmentPaletteCommand.h)
- [x] `SetSegmentEffectStageCommand`: `command.rendering.segment.effect-stage.set` -> `put /rendering/segment-state/effect-stage` from [src/control/contracts/rendering/commands/SetSegmentEffectStageCommand.h](c:/ode/pled/src/control/contracts/rendering/commands/SetSegmentEffectStageCommand.h)
- [x] `RemoveSegmentEffectStageCommand`: `command.rendering.segment.effect-stage.remove` -> `delete /rendering/segment-state/effect-stage` from [src/control/contracts/rendering/commands/RemoveSegmentEffectStageCommand.h](c:/ode/pled/src/control/contracts/rendering/commands/RemoveSegmentEffectStageCommand.h)
- [x] `SetSegmentEffectStagesCommand`: `command.rendering.segment.effect-stages.set` -> `put /rendering/segment-state/effect-stages` from [src/control/contracts/rendering/commands/SetSegmentEffectStagesCommand.h](c:/ode/pled/src/control/contracts/rendering/commands/SetSegmentEffectStagesCommand.h)
- [x] `SetSegmentDisplayCommand`: `command.rendering.segment.display.set` -> `put /rendering/segment-state/display` from [src/control/contracts/rendering/commands/SetSegmentDisplayCommand.h](c:/ode/pled/src/control/contracts/rendering/commands/SetSegmentDisplayCommand.h)

Rendering queries:
- [x] `GetOutputQuery`: `query.rendering.output` -> `get /rendering/output` from [src/control/contracts/rendering/queries/GetOutputQuery.h](c:/ode/pled/src/control/contracts/rendering/queries/GetOutputQuery.h)
- [x] `GetSegmentDefinitionQuery`: `query.rendering.segment.definition` -> `get /rendering/segment-definition` from [src/control/contracts/rendering/queries/GetSegmentDefinitionQuery.h](c:/ode/pled/src/control/contracts/rendering/queries/GetSegmentDefinitionQuery.h)
- [x] `GetSegmentStateQuery`: `query.rendering.segment.state` -> `get /rendering/segment-state` from [src/control/contracts/rendering/queries/GetSegmentStateQuery.h](c:/ode/pled/src/control/contracts/rendering/queries/GetSegmentStateQuery.h)



Serial control queries:
- Current state: `GetSerialControlStatusQuery` and `GetSerialControlDiscoveryQuery` are being retired rather than carried forward as supported unified-path surfaces.
- [ ] `GetSerialControlStatusQuery`: `query.serial.control.status` -> retiring unsupported surface from [src/modules/serial_control/queries/GetSerialControlStatusQuery.h](c:/ode/pled/src/modules/serial_control/queries/GetSerialControlStatusQuery.h); do not port this query to `src/msgbus/`
- [ ] `GetSerialControlDiscoveryQuery`: `query.serial.control.discovery` -> retiring unsupported surface from [src/modules/serial_control/queries/GetSerialControlDiscoveryQuery.h](c:/ode/pled/src/modules/serial_control/queries/GetSerialControlDiscoveryQuery.h); do not port this query to `src/msgbus/`

Definition of done for this phase:
- Every currently registered legacy command/query contract has an explicit migration checklist entry.
- Every checklist entry carries a proposed HTTP-like replacement id so migration work does not need to re-litigate naming during handler porting.
- The checklist can be burned down incrementally without having to rediscover the current contract surface.
- Future caller-migration work can reference this list instead of rebuilding the inventory from code search.

## Phase G - Caller Migration And Legacy Retirement

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CQBUS-16 | todo | Replace callers incrementally with the fully implemented and vetted `src/msgbus/` surface while keeping each migration isolated and provable | CQBUS-12, CQBUS-13, CQBUS-14, CQBUS-15, CQBUS-27, CQBUS-29, CQBUS-30, CQBUS-31 | New consumers use the `src/msgbus/` surface only after the new path is fully implemented and vetted, and each caller migration is proven before moving on |
| CQBUS-17 | todo | Port handler implementations only after the new path is fully implemented and vetted, and treat that work as part of the later replacement phase rather than the runtime-build phases | CQBUS-16 | Handler logic is ported only after the new path is ready to take over reliably |
| CQBUS-18 | todo | Remove legacy query-specific error-handling or serialization-era constraints only after the new path and migrated callers prove they are no longer needed | CQBUS-16, CQBUS-17 | Obsolete legacy complexity is removed only after replacement-stage proof rather than during new-path construction |

### Point-By-Point Legacy CQRS Removal Plan

1. Close the Phase F inventory so every legacy command/query contract is explicitly marked as one of: already ported to `src/msgbus/`, intentionally skipped, or still pending migration.
2. Gate removal on CQBUS-27 so the new runtime, serializer bindings, endpoint registration, `JsonDocument` dispatcher, and new-path tests are all proven complete before any deletion starts.
3. Migrate every surviving legacy caller off `CommandBus` and `QueryBus` and onto the supported `src/msgbus/` surfaces, using typed `MessageBus` dispatch where compile-time message types are appropriate and `IJsonDocumentDispatcher` where module-facing code should remain transport-shaped.
4. Replace legacy registration paths in service setup code so no supported flow still registers handlers through `ICommandHandler`, `IQueryHandler`, `CommandBus`, or `QueryBus`.
5. Port the remaining supported legacy handlers that still inherit from `ICommandHandler` or `IQueryHandler` to concrete `src/msgbus/` registrations, and keep each migration isolated enough that the old and new paths can be compared before deleting the old one.
6. Remove legacy-only surfaces that are now explicitly skipped rather than supported, including the old contracts for `GetSystemStateQuery`, `GetPaletteQuery`, `GetModuleCatalogQuery`, `GetSerialControlStatusQuery`, and `GetSerialControlDiscoveryQuery`, once no live caller still depends on them.
7. Switch the control-boundary entry points and adapters to the unified dispatcher and catalog surfaces so the old CQRS transport seams are no longer used for request decode, dispatch, response encode, or catalog exposure.
8. Remove legacy helper and compatibility seams that only exist to support the old command/query split, including command/query-specific normalization, registration listing, type-key naming, and other duplicated registry mechanics once the msgbus replacements are the only live implementation.
9. Delete the old runtime types in `src/control/CommandBus.h` and `src/control/QueryBus.h` only after the repo has no remaining supported registrations, dispatch calls, or includes that depend on them.
10. Remove any remaining legacy control-boundary helpers that exist only to front the old buses, such as old CQRS-specific dispatcher/catalog plumbing, once the supported msgbus boundary has fully replaced them.
11. Delete or rewrite old CQRS-focused tests so the repo only verifies the surviving msgbus behavior; keep coverage for supported flows, but stop preserving tests whose only purpose was to keep the retired buses alive.
12. Finish with a repo-wide cleanup pass that removes leftover command/query-only includes, docs, terminology, and migration shims, then rerun the verification gates before treating legacy CQRS retirement as complete.

## Verification Gates

- Existing legacy-system tests remain green while new `src/msgbus/` tests are added alongside each implementation seam.
- There is no duplicated owner/message-id registration storage implementation left in separate bus headers once the refactor is complete.
- Message infrastructure no longer depends directly on command-owned helper names or command-only headers beyond temporary compatibility layers.
- Existing message categories still execute correctly through one runtime path.
- Request and response payloads are no longer stored as serialized strings during in-process dispatch.
- Serialization happens at the control-module boundary or adapter layer rather than inside the shared message path.
- JSON serialization is registered explicitly at the control boundary rather than inferred from message concepts or embedded in message contracts.
- Services can register typed handling and JSON serialization together through one helper call.
- A shared dispatcher wrapper accepts inbound `JsonDocument` and returns outbound `JsonDocument` without leaking JSON transport concerns into typed handlers.
- Modules can depend on a `JsonDocument`-only dispatcher interface without knowing about typed message registration internals.
- The new implementation lives in `src/msgbus/` and can be adopted incrementally without rewriting the existing legacy buses in place.
- Ported runtime behavior in `src/msgbus/` does not reference old-system implementation code as a shared dependency.
- Existing legacy classes remain unchanged while the new `src/msgbus/` path is being implemented and vetted.
- Handler implementation porting is deferred until the new runtime and migration seams are ready to support a later replacement phase.
- Legacy seams are retired only in the dedicated later replacement phase after the new path has been fully implemented and vetted.
- New message-bus tests are introduced incrementally alongside each new seam rather than through one late batch rewrite.
- Removed query-specific error/serialization complexity is either proven unused or covered by updated tests.
- The shared implementation remains small enough that module and adapter authors can understand message registration and dispatch without navigating parallel frameworks.

## Exit Criteria

This backlog is complete when:

- One shared public `MessageBus` runtime replaces separate `CommandBus` and `QueryBus` implementations.
- Shared registry and dispatch infrastructure is implemented once rather than duplicated across parallel bus types.
- Shared helpers are limited to the mechanics that are actually common to all messages.
- In-process message envelopes no longer own serialized string payloads.
- JSON decode/encode behavior is registered explicitly at the control boundary and is not a required concept on every message type.
- Services have a single helper path for registering handlers and transport serialization together.
- The control module exposes a shared dispatcher wrapper that accepts and returns `JsonDocument` at the transport boundary.
- Modules can dispatch through a `JsonDocument`-only interface without direct dependency on typed bus wiring.
- The new runtime is implemented under `src/msgbus/` as a parallel port before any legacy surface is retired.
- Any behavior ported from the old system is copied and adapted into `src/msgbus/` rather than reused through shared old-system implementation code.
- Handler implementations are ported only after the new path is otherwise fully implemented and vetted.
- Legacy seams are removed only in the later replacement phase after their replacements are proven.
- New-path tests are added incrementally during implementation without rewriting the legacy test suites around the old system.
- Legacy command/query naming, if still present, is either compatibility-only or fully removed.
- Ownership and control-boundary docs describe the implemented unified message-bus design accurately.
