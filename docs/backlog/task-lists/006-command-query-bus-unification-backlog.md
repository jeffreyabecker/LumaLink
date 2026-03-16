# PicoLED Message Bus Unification Backlog

Purpose: replace the duplicated command/query bus infrastructure with one unified message path built around typed message dispatch, shared registration ownership, and one runtime execution model.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: Phase B registry extraction and typed dispatch are implemented under `src/msgbus/`; legacy caller migration not started.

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

The design should be simplified around a single message path. Message categories can still exist as domain vocabulary, but they should not require separate runtime bus types or separate infrastructure stacks.

## Target Design Direction

The target architecture should be:

- Replace `CommandBus` and `QueryBus` with one public message bus runtime type.
- Build the new surface as a parallel port under `src/msgbus/` rather than rewriting the existing control bus code in place.
- Treat commands, queries, and any future categories as typed messages moving through the same registration and dispatch path.
- Keep message identity based on message ids and concrete message/result types, not on which bus type was used.
- Extract one shared registry and typed-dispatch implementation for owner registration, message-id lookup, owner cleanup, and deterministic registration listing.
- Keep only the helpers that are truly common to all messages in the shared layer.
- Make the unified message path operate on typed payloads rather than string-backed request or response envelope payload fields.
- Push serialization and deserialization responsibility to the control module boundary so the bus and message contracts stay in-process and allocation-light.
- Remove serialization-driven complexity that no longer has value, including the expectation that query-style messages need their own special error transport semantics.
- Preserve useful API ergonomics where they help call sites, but do not preserve duplicate abstractions just to mirror the old command/query split.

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

Recommended serializer registration model:

- Keep message registration and serializer registration as separate concerns.
- Register a serializer binding at the control boundary for each externally reachable `MessageId`.
- A serializer binding should know how to decode request JSON into the typed message and how to encode the typed result back into response JSON.
- In-process code may dispatch typed messages directly through `MessageBus` without any serializer registration at all.
- Only message ids exposed through transport adapters need serializer bindings.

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
- Do not reference old-system implementation code from the new `src/msgbus/` path when porting old behavior; copy it and adapt it for the new surface instead.
- Do not start porting handler implementations into the new system until the shared runtime, serialization boundary, and caller migration seams are in place.
- Do not treat legacy-system deletion as one final cleanup step; retire old pieces incrementally as each replacement seam is proven.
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
    std::vector<std::string> registeredMessageIdsForOwner(std::string_view owner) const;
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
10. Replace callers incrementally with the new `src/msgbus/` surface while retiring matching legacy seams as each replacement is proven.
11. Defer handler implementation porting until the new runtime, boundary serialization, and caller-facing seams are stable enough to support reliable replacement of the old system.
12. Simplify result and error handling where legacy query-specific constraints were only preserving removed serialization behavior.
13. Add new-path tests alongside each `src/msgbus/` seam as it is introduced, without rewriting legacy-system tests around the old buses.
14. Update docs as the implementation seams become real.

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
| CQBUS-06 | done | Implement `unregisterOwner()`, `registeredMessageIdsForOwner()`, and `handlerCount()` in the new shared registry/helper layer | CQBUS-05 | Owner-lifecycle behavior is implemented once for the unified message path |
| CQBUS-07 | done | Introduce shared typed handler dispatch over the new registry | CQBUS-04, CQBUS-05, CQBUS-06 | Message dispatch uses one implementation seam under `src/msgbus/` rather than parallel command/query dispatch stacks |

## Phase C - Collapse Legacy Bus Surfaces

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CQBUS-08 | todo | Introduce one shared invocation context type and helper construction path inside `src/msgbus/` if the current contexts are still structurally identical | CQBUS-03, CQBUS-07 | Context creation and propagation live behind one implementation seam |
| CQBUS-09 | todo | Re-implement shared post-handler normalization helpers for correlation-id and default success code/message in the new message path | CQBUS-07, CQBUS-08 | Duplicate result-normalization logic is removed without changing outward behavior where it still matters |
| CQBUS-10 | todo | Remove string-backed request/response payload storage from new in-process message contracts and envelopes | CQBUS-04, CQBUS-07 | The unified message path no longer stores payload content as strings and no longer double-serializes in-process message data |
| CQBUS-11 | todo | Introduce a control-module-owned JSON binding registry in `src/msgbus/` that maps `MessageId` values to decode/encode functions | CQBUS-04, CQBUS-08, CQBUS-10 | Serialization registration is explicit, transport-owned, and separate from message contract requirements |
| CQBUS-12 | todo | Introduce a service-facing endpoint registrar in `src/msgbus/` and update service setup to register handlers and JSON bindings in one call | CQBUS-07, CQBUS-10, CQBUS-11 | Service setup no longer duplicates typed handler registration and JSON binding registration across separate calls |
| CQBUS-13 | todo | Introduce a control-module-owned `JsonDocument` dispatcher wrapper over `MessageBus` in `src/msgbus/` | CQBUS-08, CQBUS-10, CQBUS-11, CQBUS-12 | Transport adapters can dispatch by passing `JsonDocument` into one shared wrapper that performs message lookup, decode, dispatch, and encode |
| CQBUS-14 | todo | Expose a `JsonDocument`-only dispatcher interface and update module-facing dispatch to use it where typed bus knowledge is unnecessary | CQBUS-13 | Modules can dispatch messages using `JsonDocument` without depending on typed bus registration details |
| CQBUS-15 | todo | Port any reused legacy behavior into `src/msgbus/` by copying and adapting code rather than referencing old-system implementations | CQBUS-05, CQBUS-08, CQBUS-09, CQBUS-10, CQBUS-11, CQBUS-12, CQBUS-13, CQBUS-14 | The new path does not depend on old command/query bus implementation code for runtime behavior |
| CQBUS-16 | todo | Replace callers incrementally with the new `src/msgbus/` surface and retire matching legacy seams as replacements are proven | CQBUS-12, CQBUS-13, CQBUS-14, CQBUS-15 | New consumers use the `src/msgbus/` surface and replaced legacy seams are removed incrementally rather than deferred wholesale |
| CQBUS-17 | todo | Defer handler implementation porting until the new bus surface and replacement seams are stable, then port handlers as a replacement-stage activity | CQBUS-12, CQBUS-13, CQBUS-14, CQBUS-15, CQBUS-16 | Handler logic is not ported prematurely, and replacement-stage handler porting starts only after the new path is ready to take over reliably |
| CQBUS-18 | todo | Remove legacy query-specific error-handling or serialization-era constraints that no longer carry value in the new path | CQBUS-04, CQBUS-10, CQBUS-11, CQBUS-12, CQBUS-13, CQBUS-14, CQBUS-15, CQBUS-16, CQBUS-17 | The unified message path no longer preserves obsolete complexity solely to honor historical query behavior |

## Phase D - Add Tests Along The Way

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CQBUS-19 | done | Add lifecycle tests alongside the new registry/helper seam to prove duplicate-registration rejection, owner cleanup, and message-id listing remain correct | CQBUS-06 | The new shared lifecycle suite fails if registration behavior diverges unintentionally inside the unified runtime |
| CQBUS-20 | todo | Add new-path dispatch tests as the runtime surface is introduced to prove messages with different categories execute correctly through the same path | CQBUS-10, CQBUS-11, CQBUS-12, CQBUS-13, CQBUS-14, CQBUS-15, CQBUS-16, CQBUS-17, CQBUS-18 | Tests prove that commands, queries, and future message types use one transport path without losing typed behavior |
| CQBUS-21 | todo | Add regression coverage alongside the new payload model proving in-process dispatch does not require string-backed payload storage or double-serialization | CQBUS-10, CQBUS-11, CQBUS-12, CQBUS-13, CQBUS-14, CQBUS-15, CQBUS-16, CQBUS-18 | Tests fail if request or response payloads are serialized into intermediate strings during normal in-process dispatch |
| CQBUS-22 | todo | Add wrapper-level tests when the dispatcher wrapper is introduced for `JsonDocument` request decode, typed dispatch, and `JsonDocument` response encode | CQBUS-11, CQBUS-12, CQBUS-13, CQBUS-14, CQBUS-15, CQBUS-18 | Tests prove the dispatcher wrapper accepts `JsonDocument`, routes by `MessageId`, and returns the expected JSON response envelope |
| CQBUS-23 | todo | Add binding-registry tests when explicit serializer registration is introduced | CQBUS-11, CQBUS-12, CQBUS-13 | Tests prove serialization is registered at the boundary and not inferred from message concepts |
| CQBUS-24 | todo | Add registrar tests when the service registration helper is introduced to prove one-call handler and JSON binding registration still dispatches correctly | CQBUS-12, CQBUS-13, CQBUS-16 | Tests prove the convenience registrar wires typed handling and boundary serialization together consistently |
| CQBUS-25 | todo | Add module-facing dispatcher tests when the `JsonDocument`-only interface is introduced | CQBUS-13, CQBUS-14, CQBUS-16 | Tests prove modules can dispatch through the JSON interface alone |
| CQBUS-26 | todo | Add regression coverage proving the new `src/msgbus/` path does not reference old command/query bus implementation code | CQBUS-15, CQBUS-16, CQBUS-17 | Tests or compile-time checks fail if the new message-bus runtime depends on old-system implementation files |
| CQBUS-27 | todo | Add replacement-stage tests proving ported handlers behave correctly once introduced on the new surface | CQBUS-17, CQBUS-18, CQBUS-20, CQBUS-22 | Tests prove handler implementation porting did not begin too early and that ported handlers behave correctly once the new path is ready |
| CQBUS-28 | todo | Add regression coverage for the intended include and layering boundary so new message infrastructure no longer depends on command-owned headers or symbols | CQBUS-03, CQBUS-10, CQBUS-15 | The compile-time seam reflects a small shared message infrastructure layer |

## Phase E - Documentation And Ownership Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CQBUS-29 | todo | Update `08-control-interfaces.md` to describe the `src/msgbus/` parallel-port strategy, explicit serializer registration, endpoint registration helpers, deferred handler porting, boundary-owned `JsonDocument` serialization, and incremental legacy retirement | CQBUS-10, CQBUS-11, CQBUS-12, CQBUS-13, CQBUS-14, CQBUS-15, CQBUS-16, CQBUS-17, CQBUS-18 | The control-interfaces doc explains the unified message path, binding registry, endpoint registrar, `JsonDocument` dispatcher wrapper, parallel-port coexistence, and any remaining compatibility aliases |
| CQBUS-30 | todo | Update `app-state-ownership.md` to reflect the ownership and lifecycle of shared message-bus registry/helper state in `src/msgbus/` | CQBUS-06, CQBUS-08, CQBUS-11, CQBUS-12, CQBUS-14, CQBUS-16, CQBUS-17 | The state-ownership doc makes it clear how the unified message infrastructure, registration helpers, boundary serialization registry, and deferred handler migration are owned and initialized |
| CQBUS-31 | todo | Update `cqrs-contract-boundaries.md` so command/query terminology is documented as message categorization rather than separate runtime transport | CQBUS-03, CQBUS-29 | The CQRS boundary doc no longer implies that queries or commands require distinct bus implementations |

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
- Handler implementation porting is deferred until the new runtime and migration seams are ready to support reliable replacement of the old system.
- Legacy seams are retired incrementally as replacements are proven rather than being deleted in one final sweep.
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
- Handler implementations are ported only after the new path is otherwise ready to replace the legacy system reliably.
- Legacy seams are removed incrementally as their replacements are proven rather than all at once at the very end.
- New-path tests are added incrementally during implementation without rewriting the legacy test suites around the old system.
- Legacy command/query naming, if still present, is either compatibility-only or fully removed.
- Ownership and control-boundary docs describe the implemented unified message-bus design accurately.
