# Render Stream WebSocket Module Backlog

Purpose: break down the work needed to add a `render_stream` module that subscribes to the post-render callback on `RenderPipeline` and pushes rendered frame data to frontend clients over a WebSocket transport.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `src/render/RenderPipeline.h`
- `src/render/RenderPipeline.cpp`
- `src/render/RenderPipelineState.h`
- `src/render/RenderSegmentState.h`
- `src/module/Module.h`
- `src/module/ServiceRegistry.h`
- `modules/http/firmware/Module.cpp`
- `modules/http/firmware/RenderingController.h`
- `modules/effects_core/module.json`
- `modules/render_stream/firmware/RenderStreamModule.h`
- `modules/render_stream/firmware/RenderStreamModule.cpp`
- `modules/frontend_core/module.json`
- `modules/frontend_core/Module.cmake`
- `modules/effects_core/Module.cmake`
- `modules.json`
- `docs/schemas/module.schema.json`
- `vendor/ddp-protocol.md`

## Problem Statement

The render pipeline currently produces frames through `RenderPipeline::loop()`, which calls `renderDueFrame()` to compute per-segment pixel output and then `showOutputs()` to push to physical pixel buses. A `postRenderCallbacks_` vector already exists that notifies registered listeners after each frame is rendered. However, there is no module that uses this callback to stream rendered frame data to the browser frontend over a persistent connection.

Without a render-stream transport:

- the frontend has no way to observe rendered frame output in real time (each segment's pixel colors, tick index, render timing)
- any future live preview, diagnostics panel, or remote monitoring UI would need to poll HTTP endpoints at high frequency instead of receiving push updates
- the post-render callback mechanism exists but has no consumer, making it dead code from the user-facing perspective

The `render_stream` module fills this gap by registering as a post-render callback owner and pushing a compact frame payload to every connected WebSocket client after each render tick. The module should depend on the `http` module (which already provides `lumalink::http::websocket` infrastructure including `WebSocketUpgradeHandler`, `WebSocketCallbacks`, and frame codec support) and should plug into the existing module lifecycle at `configure()` or `start()` time.

## Recommended End State

1. A new `modules/render_stream/` directory with `module.json`, `Module.cmake`, and `firmware/` source files.
2. The module depends on `http` and targets `native_app` and `native_tests`.
3. At `start()` time, the module registers a post-render callback on `RenderPipeline` (discovered through `ServiceRegistry` with tag `service_tags::RenderPipeline`).
4. At `start()` time, the module registers a WebSocket endpoint path (e.g., `/ws/render-stream`) on the HTTP server's `WebServerConfig`.
5. On each post-render callback invocation, the module serializes a compact frame document (tick index, per-segment pixel summaries) and broadcasts it to all connected WebSocket clients.
6. The per-frame payload is compact: segment keys, pixel counts, and a thin pixel representation (e.g., packed hex or raw binary) rather than full JSON objects per pixel.
7. Native tests validate the callback registration, frame broadcast plumbing, and serialization correctness against known segment states.
8. The module includes a frontend web component that connects to the WebSocket endpoint, parses frame payloads, and renders a live pixel preview for each configured segment.

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| RST-DEC-1 | done | Should the WebSocket frame payload use JSON (for debuggability) or a binary encoding (for throughput)? | Resolved: JSON envelope with a packed hex string per segment for pixel output (e.g., `"RRGGBBCCWW"` per pixel, matching `RenderPipeline::formatSegmentPixels` style) |
| RST-DEC-2 | done | Should the module stream every frame unconditionally or support a per-client subscription model (e.g., subscribe/unsubscribe to specific segments)? | Resolved: broadcast all segments to all connected clients unconditionally; add per-client filtering later if needed |
| RST-DEC-3 | done | Should the module throttle or drop frames when no WebSocket clients are connected? | Resolved: short-circuit serialization and broadcast when the client set is empty; no payload construction or allocation in the idle case |
| RST-DEC-4 | done | Should the module own the WebSocket session lifetime directly or delegate to a separate stream session manager? | Resolved: direct ownership in `RenderStreamModule`; extract a session manager later if complexity grows |
| RST-DEC-5 | done | What is the minimum per-frame payload shape? | Resolved: JSON object with `tick` (uint32), `segments` (array of `{ key: string, pixelCount: uint32, pixels: string }` where `pixels` is a packed hex string of 5-channel 16-bit values per pixel) |

## Phase 1 - Module Skeleton And Registration

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RST-01 | done | Create `modules/render_stream/module.json` with name `render_stream`, display name "Render Stream", dependency on `http`, and firmware class metadata | none | `module.json` validates against `docs/schemas/module.schema.json` and declares `http` as its sole dependency |
| RST-02 | done | Create `modules/render_stream/Module.cmake` declaring the module with `DEPENDS http`, `TARGETS native_app native_tests`, and `SOURCE_ROOTS` pointing to `firmware/` | none | CMake configuration succeeds and the module compiles as part of the native app and native test targets |
| RST-03 | done | Add `render_stream` entry to `modules.json` with `enabled: true` | RST-01 | `modules.json` includes the new module and it is picked up by module enumeration tools |
| RST-04 | done | Create `modules/render_stream/firmware/RenderStreamModule.h` with the `Module` subclass, constructor, and lifecycle overrides (`initialize`, `configure`, `start`, `shutdown`) | RST-02 | Header compiles and the class skeleton is ready for implementation |
| RST-05 | done | Create `modules/render_stream/firmware/RenderStreamModule.cpp` with stub lifecycle implementations that log module state transitions | RST-04 | Module links into the native app (no-op at runtime, but proves the build and registration pipeline works end to end) |

## Phase 2 - Post-Render Callback Integration

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RST-10 | done | In `RenderStreamModule::start()`, discover `RenderPipeline` via `ServiceRegistry` using `service_tags::RenderPipeline` and store a reference or pointer | RST-05 | Module holds a usable reference to `RenderPipeline` after `start()` completes |
| RST-11 | done | Register a post-render callback on `RenderPipeline` with owner key `"render_stream"` during `start()` | RST-10 | Callback is registered exactly once and `registerPostRenderCallback` returns `true` |
| RST-12 | done | Implement the callback body to call an internal `captureFrame(const RenderPipeline&)` method that stores the latest tick index atomically as a frame-available signal | RST-11 | Callback is invoked after each render frame, stores the tick index with release semantics, and returns immediately without blocking |
| RST-13 | done | In `shutdown()`, ensure the callback is no longer invoked (document whether `RenderPipeline` supports unregistration or whether the module must guard with a shutdown flag) | RST-11 | Shutdown is safe even if a frame fires concurrently; no use-after-free |

## Phase 3 - WebSocket Transport

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RST-20 | done | In `start()`, register a WebSocket upgrade path (e.g., `/ws/render-stream`) on the HTTP server's `WebServerConfig` using the existing `lumalink::http::websocket::WebSocketUpgradeHandler` pattern | RST-05 | A WebSocket client can connect to `/ws/render-stream` and the upgrade handshake succeeds |
| RST-21 | done | Implement WebSocket session tracking: maintain a collection of active WebSocket session handles, add on connect, remove on disconnect | RST-20 | Connected clients are tracked and disconnected clients are cleaned up without leaking |
| RST-22 | done | Implement a task body (registered via `Tasks`) that observes new `CapturedFrame` DTOs, serializes the frame data, and sends to every connected WebSocket client | RST-12, RST-21, RST-29 | After each new captured tick, all connected clients receive a frame payload; task body never blocks the render loop |
| RST-23 | done | Short-circuit `broadcastFrame()` when no clients are connected (skip serialization entirely) | RST-22, RST-DEC-3 | Zero-allocation no-op when the client set is empty |

## Phase 4 - Frame Data Model And Serialization

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RST-29 | done | Define captured frame DTOs: `CapturedFrame` (tick index + segment count) and `CapturedSegment` (key, pixelCount, pixels vector) that hold a snapshot of render state independent of the pipeline | RST-DEC-5 | DTOs are defined in `modules/render_stream/firmware/`, are copyable/movable, and decouple the capture path from the serialization and transport paths |
| RST-30 | done | Define the per-frame WebSocket message schema: tick index, segment count, and per-segment { key, pixelCount, pixels[] } with a compact pixel representation | RST-DEC-1, RST-DEC-5 | Schema is documented in a code comment or module-level doc and is compact enough for embedded use |
| RST-31 | done | Implement the frame serializer using `json::serialize<CapturedFrameSpec>` with a `CapturedSegmentCodec` that converts pixel vectors to packed hex strings | RST-29, RST-30 | Serializer uses the LumaLinkJson spec/codec pattern; `serializeFrame()` is a 3-line function: build JsonDocument, serialize via spec, serializeJson to string |
| RST-32 | done | Downscale pixels to 8-bit per channel during serialization — browsers only support 8-bit color; use `(component + 128) / 257` conversion | RST-30, RST-DEC-1 | Each pixel encodes as 10 hex chars (`%02X` × 5 channels); payload is half the size of 16-bit encoding |

## Phase 5 - Native Tests

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RST-40 | todo | Create `modules/render_stream/tests/native/` directory and wire it into the module's `Module.cmake` with `TEST_SOURCE_ROOTS` | RST-02 | Native test target compiles and links the render_stream test files |
| RST-41 | todo | Add a test that verifies the module registers its post-render callback during `start()` | RST-11 | Test confirms callback registration succeeds with the expected owner key |
| RST-42 | todo | Add a test that verifies frame serialization produces the expected payload for a known RenderPipeline state | RST-31 | Serialized output matches the schema and pixel values match the source segment state |
| RST-43 | todo | Add a test that verifies `broadcastFrame()` is a no-op when no WebSocket clients are connected | RST-23 | Test confirms zero-allocation or minimal-cost short-circuit path |
| RST-44 | todo | Add a test that verifies WebSocket session connect and disconnect lifecycle | RST-21 | Sessions are added on connect, removed on disconnect, and broadcast targets only active sessions |

## Phase 6 - Documentation And Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RST-50 | todo | Document the WebSocket endpoint path and frame payload schema in a module-level comment or a short doc in `docs/` | RST-30 | A frontend developer can implement a consumer from the documented contract alone |
| RST-51 | todo | Update any relevant cross-references in existing docs that describe the post-render callback mechanism to mention the `render_stream` consumer | RST-50 | Post-render callback docs no longer imply the mechanism is unused |

## Phase 7 - Frontend Consumer

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RST-60 | todo | Create `modules/render_stream/web/` directory with entry point and wire `WEB_DIRECTORY` into `Module.cmake` so Vite bundles it | RST-02 | Web source is compiled by Vite and served in the frontend build |
| RST-61 | todo | Implement a `RenderStreamClient` that connects to `ws://host/ws/render-stream`, parses incoming JSON frames, and exposes parsed data via a callback or event | RST-20, RST-30 | Client successfully connects to the WebSocket endpoint, receives frame messages, and parses them into typed objects matching `{ tick, segments: [{ key, pixelCount, pixels }] }` |
| RST-62 | todo | Implement a `<render-stream-preview>` web component that renders received segment pixel data as a live color strip using an HTML canvas or CSS gradient | RST-61 | Component displays a horizontal color strip for each segment, updating in real time as frames arrive; handles empty segments and disconnection gracefully |
| RST-63 | todo | Implement automatic reconnection with exponential backoff when the WebSocket connection drops | RST-61 | Client reconnects without user intervention after connection loss, with a capped backoff delay |
| RST-64 | todo | Add a render-stream preview panel to the frontend UI that hosts the `<render-stream-preview>` component and provides basic controls (connect/disconnect, segment selector if multiple segments) | RST-62 | Panel is accessible from the existing frontend navigation and shows live rendered output for configured segments |

## Sequencing Notes

- Phase 1 (skeleton) through Phase 4 are complete.
- Phase 5 (native tests) validates the backend — frame DTOs, serialization, session tracking, callback registration.
- Phase 6 (documentation) captures the WebSocket contract for frontend consumers.
- Phase 7 (frontend) depends on the WebSocket endpoint (Phase 3) and the payload schema (Phase 4) being stable.
- Phase 5, 6, and 7 can be worked in parallel once the backend transport and schema are stable.
