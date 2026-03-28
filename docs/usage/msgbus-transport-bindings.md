# Msgbus Transport Bindings

## Purpose

This note defines the stable vocabulary for the msgbus transport-exposure metadata carried in `ControlCatalogSnapshot`.

The goals are:

- keep transport metadata out of message DTOs,
- let adapters generate transport surfaces from one catalog,
- avoid ad-hoc string drift for transport ids, binding kinds, parameter sources, and success semantics.

Message-id rule:

- `MessageId` values are transport-neutral operation identifiers.
- Do not encode HTTP verbs, REST paths, websocket channel names, or other transport syntax into `MessageId`.
- Adapters must project transport surfaces from `transportBindings`, not by parsing the message id string.

This note complements:

- [cqrs-contract-boundaries.md](./cqrs-contract-boundaries.md)
- [app-state-ownership.md](./app-state-ownership.md)
- [../vision-plan/07-web-and-http.md](../vision-plan/07-web-and-http.md)
- [../vision-plan/08-control-interfaces.md](../vision-plan/08-control-interfaces.md)

## Descriptor Model

Each msgbus registration may expose one `transportBindings` list.

Each `TransportBindingDescriptor` describes one adapter projection:

- `transportId`: which transport surface owns the binding.
- `bindingKind`: how that transport should interpret the operation.
- `addressTemplate`: transport-local route, topic, channel, or address shape.
- `successSemantic`: transport-local success policy.
- `parameters`: how transport-carried inputs should be mapped into the msgbus payload object.

Ownership rule:

- Transport bindings are owned by the seam that exposes that transport surface.
- Core msgbus message definitions and built-in catalog messages should stay transport-agnostic unless the same seam is itself the transport owner.
- A transport module may attach bindings for built-in/core messages during startup by augmenting the shared message-bus registration catalog.
- Domain modules remain responsible for the transport bindings on the non-core msgbus operations they register.

## Stable Vocabulary

### `transportId`

Use short, stable ids scoped to the adapter surface.

- `http`: REST routes hosted by the `http` module.
- `websocket.rpc`: request-reply websocket surface hosted by the `http` module.
- `websocket.push`: websocket subscription or stream surface.
- `serial.control`: framed serial control surface.
- `ddp.control`: JSON control operations hosted through the DDP control module.

Future transport ids should follow the same pattern: lowercase, dot-separated when a transport family has multiple surfaces.

### `bindingKind`

`bindingKind` is transport-scoped, not globally semantic.

Current values:

- `rest.GET`
- `rest.POST`
- `rest.PUT`
- `rest.DELETE`
- `request-reply`

Examples of future values:

- `stream.subscribe`
- `stream.publish`
- `frame.command`
- `topic.request`

### `sourceKind`

`sourceKind` tells the adapter where a bound input comes from before it is copied into the msgbus payload object.

Current baseline values:

- `query`: URI query string input.
- `path`: parameterized route segment input.
- `payload`: JSON body field already present in the request payload object.

Reserved future values:

- `header`
- `envelope-field`
- `topic`
- `frame-field`
- `channel`

### `successSemantic`

`successSemantic` tells the adapter what success status shape to emit when msgbus dispatch succeeds.

Current baseline values:

- `http.200`
- `http.202`
- `envelope.ok`

Rule:

- use `http.*` only for HTTP response policy,
- use transport-neutral envelope forms only for envelope-hosted surfaces such as websocket RPC or serial control.

## HTTP Mount Rule

`http` bindings describe the transport-local control path, not the static-file mount root.

That means:

- a binding `addressTemplate` of `/system/reboot` is mounted by the `http` module at `/api/system/reboot`,
- static files remain mounted at `/`,
- generated control routes remain consistently namespaced under `/api`.

The `http` adapter is responsible for applying that mount prefix. Registrations should not include `/api` directly in their binding metadata.

## Binding Parameter Mapping

Each `TransportBindingParameter` maps one transport-carried value into the msgbus payload object.

- `sourceKind`: where the adapter should read the value from.
- `sourceName`: the transport-local field name such as query key or path variable.
- `payloadField`: the JSON field name to materialize in the msgbus payload object.
- `required`: whether omission should fail request binding.

Example:

```json
{
  "transportId": "http",
  "bindingKind": "rest.GET",
  "addressTemplate": "/rendering/output",
  "successSemantic": "http.200",
  "parameters": [
    {
      "sourceKind": "query",
      "sourceName": "outputKey",
      "payloadField": "outputKey",
      "required": true
    }
  ]
}
```

The adapter should build this msgbus payload object before dispatch:

```json
{
  "outputKey": "desk-strip"
}
```

## Current First-Pass Rules

The current generated REST adapter intentionally supports a narrow subset:

- `http` bindings only,
- `rest.GET`, `rest.POST`, `rest.PUT`, and `rest.DELETE`,
- query-bound parameters for GET routes,
- JSON-body dispatch for POST, PUT, and DELETE routes.

Anything richer such as path parameters, mixed query-plus-body binding, websocket push subscriptions, or DDP-specific framing remains future work.
