# Message Bus Parallel Port

## Purpose

This note defines the Phase A boundary for command/query bus unification.

The immediate goal is to make the `006-command-query-bus-unification-backlog.md` Phase A tasks concrete without rewriting the existing `CommandBus` and `QueryBus` surface in place.

This document complements:

- [08-control-interfaces.md](../vision-plan/08-control-interfaces.md)
- [cqrs-contract-boundaries.md](./cqrs-contract-boundaries.md)
- [app-state-ownership.md](./app-state-ownership.md)
- [006-command-query-bus-unification-backlog.md](../backlog/task-lists/006-command-query-bus-unification-backlog.md)

## Parallel-Port Strategy

The new runtime lives under `src/msgbus/` as a parallel port.

That means:

- `src/control/CommandBus.h` and `src/control/QueryBus.h` remain the active legacy surface until replacement seams are proven.
- New shared infrastructure is introduced in `src/msgbus/` without including old bus headers.
- Any compatibility bridge between the old buses and the new message path must live outside `src/msgbus/`.
- New behavior ported from the legacy buses must be copied and adapted into the new path rather than shared through old-system implementation dependencies.
- Existing legacy classes stay unchanged while the new path is still being implemented and vetted.
- Handler implementation porting is deferred until the new message runtime, registration helpers, and transport-boundary seams are stable.
- Caller migration and any legacy retirement belong to a later dedicated replacement phase, not to the implementation phases that build the new path.

Phase A is complete when the repo has one explicit place that defines:

- where the new code lives,
- what shared runtime concepts are message-generic,
- what remains legacy compatibility vocabulary,
- what the new public `MessageBus` surface looks like,
- how existing callers migrate incrementally.

## Shared Runtime Boundary

The following behaviors are universal message-bus mechanics and belong to the shared `src/msgbus/` path:

- registration by stable message id,
- duplicate-registration rejection,
- owner-based unregistration,
- deterministic owner registration listing,
- typed handler lookup,
- typed dispatch through one runtime surface,
- shared invocation context construction,
- shared correlation-id generation for convenience dispatch overloads.

The following are not universal runtime mechanics and stay out of the Phase A shared layer:

- command-only validation-stage vocabulary,
- query-only response-envelope vocabulary,
- transport JSON decode and encode behavior,
- adapter-facing request and response envelopes,
- handler registration helpers that also wire transport serialization,
- legacy top-level success code and message normalization rules.

Those later concerns can depend on `MessageBus`, but `MessageBus` should not depend on them.

## Naming Direction

Shared names in `src/msgbus/` should be message-centric rather than command-centric.

Use these names in the new path:

- `MessageId` instead of `TypeKey`
- `HasMessageId` instead of `HasBusTypeKey`
- `messageId<TMessage>()` instead of `busTypeKey<TType>()`
- `MessageContext` instead of command/query-specific invocation context naming inside the new path
- `IMessageHandler<TMessage>` instead of separate shared handler helper names that still mention commands

Keep command/query terminology only where it expresses domain intent for a concrete contract or compatibility layer.

## Folder Organization

Keep `src/msgbus/` organized by message domain rather than letting `MessageBus.h` become a second catch-all framework header.

Use these placement rules:

- Keep shared runtime primitives in `src/msgbus/` itself. `MessageBus.h` should stay focused on generic bus mechanics such as registration, dispatch, owner lifecycle, registration inspection, and shared message-context helpers.
- Prefer adding new message contracts, results, handlers, and small provider helpers in domain folders under `src/msgbus/` rather than expanding `MessageBus.h`.
- Keep JSON codec helpers out of message-contract types in `src/msgbus/`; prefer explicit free functions located near the owning boundary or domain helper, and only add the request or response direction that the boundary actually needs.
- System messages belong under `src/msgbus/system/`.
- Control messages belong under `src/msgbus/control/`.
- Rendering messages belong under `src/msgbus/rendering/`.
- Palette query messages belong under `src/msgbus/palettes/`.
- Effect query messages belong under `src/msgbus/effects/`.
- Serial-control messages stay with the serial-control module under its own `messages/` folder rather than moving into `src/msgbus/`.

Granularity rule:

- Prefer small, focused headers such as one message contract plus its result and handler helper, or one small provider/helper, instead of accumulating unrelated message-domain types in `MessageBus.h`.
- Only keep code in `MessageBus.h` when it is genuinely shared bus infrastructure used across domains.
- If a new type can be understood without needing the full bus implementation, it should usually live outside `MessageBus.h`.

Known-good in-tree pattern:

- `src/msgbus/system/SystemControlMessages.h` is the reference example for domain-local message contracts, result DTOs, stable `MessageId` values, and explicit boundary-owned codec helpers.
- `src/msgbus/system/SystemControlMessageRegistration.h` is the reference example for direct owner registration, concrete per-endpoint free functions, inline payload validation where needed, and explicit response serialization without introducing wrapper handler classes.
- `test/test_a2_system_message_phase_f/test_main.cpp` is the reference example for proving a domain registration helper through both typed and `JsonDocument` dispatch paths.

## Initial Public API Shape

Phase A defines the new public runtime shape as:

```cpp
template <typename TMessage>
concept HasMessageId = requires {
    { TMessage::MessageId } -> std::convertible_to<std::string_view>;
};

template <typename TMessage>
concept HasMessageResult = requires {
    typename TMessage::Result;
};

template <typename TMessage>
concept IsMessageContract = HasMessageId<TMessage> && HasMessageResult<TMessage>;

struct MessageContext
{
    MessageSource source = MessageSource::Module;
    uint32_t correlationId = 0;
    uint32_t timestampMs = 0;
    std::string actor;
};

struct MessageDispatchError
{
    std::string code;
    std::string message;
    uint32_t correlationId = 0;
};

template <typename TResult>
using MessageDispatchResult = std::expected<TResult, MessageDispatchError>;

template <typename TMessage>
class IMessageHandler
{
  public:
    virtual MessageDispatchResult<typename TMessage::Result> handle(
        const TMessage& message,
        const MessageContext& context) = 0;
};

class MessageBus
{
  public:
    template <typename TMessage>
    bool registerHandler(std::string_view owner, IMessageHandler<TMessage>& handler);

    template <typename TMessage>
    bool hasHandler() const;

    template <typename TMessage>
    MessageDispatchResult<typename TMessage::Result> dispatch(
        const TMessage& message,
        const MessageContext& context) const;

    template <typename TMessage>
    MessageDispatchResult<typename TMessage::Result> dispatch(
        const TMessage& message,
        MessageSource source,
        std::string actor) const;

    void unregisterOwner(std::string_view owner);
    auto registeredMessagesForOwner(std::string_view owner) const;
    std::size_t handlerCount() const;
};
```

Important Phase A choices:

- `MessageBus` is fully typed and does not require JSON concepts on messages.
- A message contract must expose a stable `MessageId` and a nested `Result` type.
- Transport serialization is deferred to later `JsonDocument` boundary work.
- Unsupported-message failures are expressed as typed dispatch errors rather than query-only or command-only envelopes.

The additive transport-boundary work now lives alongside that typed runtime under `src/msgbus/`:

- `JsonMessageRequestEnvelope` and `JsonMessageResponseEnvelope` keep payloads as `JsonDocument` content rather than `payloadJson` strings.
- `JsonMessageBindingRegistry` holds explicit decode and encode bindings keyed by `MessageId`.
- `MessageEndpointRegistrar` wires typed handler registration and JSON binding registration together in one new-path helper.
- `JsonDocumentMessageDispatcher` and `IJsonDocumentDispatcher` provide `JsonDocument` request and response dispatch without changing the legacy control dispatcher.

## Caller Migration Shape

Migration from the legacy control path should remain incremental.

Near-term rules:

- Existing production callers continue to use `CommandBus`, `QueryBus`, `ControlDispatcher`, and existing control registration seams.
- New work that specifically targets the unification effort should build against `src/msgbus/` directly.
- Do not retcon old contracts in place just to use the new names.
- Do not port command/query handlers into the new path during Phase A.
- Do not add transport serialization requirements to `MessageBus` just to satisfy current adapter code.

Expected next steps after Phase A:

1. Extract owner/message-id registry mechanics under `src/msgbus/`.
2. Add lifecycle tests around duplicate-registration rejection and owner cleanup.
3. Introduce shared typed dispatch through the new registry.
4. Add explicit JSON binding and dispatcher seams only after the typed runtime boundary is stable.

## Guard Rails

Phase A should preserve these assertions:

- `src/msgbus/` does not include `control/CommandBus.h` or `control/QueryBus.h`.
- `src/msgbus/MessageBus.h` stays limited to shared message-bus runtime mechanics rather than growing into the home for domain-specific message contracts.
- Legacy callers remain functional and unmodified unless a migration seam is explicitly introduced.
- Existing legacy classes remain unmodified until the new path is fully implemented and vetted.
- Message contracts in the new path stay transport-agnostic.
- Shared message infrastructure uses message-centric naming throughout.
- Message-domain files are organized under `system`, `control`, `rendering`, `palettes`, and `effects` folders, while serial-control message files stay module-local.
- `[[nodiscard]]` is used selectively for values whose accidental discard would usually indicate a bug; it is not added broadly to quiet helper-level warnings.
- The repo has one documented compatibility story instead of ad hoc bridging.

## Phase A Outcome

After Phase A:

- the repo has a documented `src/msgbus/` parallel-port strategy,
- the new message-centric names exist in code,
- there is one initial `MessageBus` surface that can be compiled and tested independently,
- legacy buses remain in place until later phases replace them deliberately.