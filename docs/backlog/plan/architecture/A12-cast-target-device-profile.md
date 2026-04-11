# A12 — Cast-Target Device Profile

## Purpose

Define the architectural changes needed to support a **cast-target** device role — a very-low-resource PicoLED build that receives rendered pixel frames from another device and drives local outputs, but does not perform effect computation, palette management, or scene authoring locally. The device exposes only enough API and UI surface to allow network configuration and output topology setup.

## Motivation

The full PicoLED firmware carries a substantial render pipeline (effects, palettes, scenes, overlays), a rich HTTP API surface, and a full web UI. For a device whose sole job is to receive pixel data from a cast source and push it to a local LED bus, most of that machinery is dead weight:

- Effect and palette registries consume flash and RAM for definitions never invoked.
- Scene management, preset storage, and palette curation endpoints add HTTP handler surface and persistence I/O that serve no purpose.
- The web frontend bundle is the single largest flash consumer, yet a receiver needs only a minimal network-config page.
- Module count and lifecycle overhead scale with feature breadth that a receiver will never exercise.

A cast-target profile keeps the rendering pipeline structurally intact — same `RenderPipeline`, same `RenderSegmentState`, same `RenderCommand` queue — but strips it to a floor where the only active render mode is `External` and the only consumer of frame data is an inbound DDP (or equivalent) receiver.

---

## Device Role Definition

| Aspect | Full Device | Cast Target |
|--------|-------------|-------------|
| Local effect rendering | Full effect chain per segment | No — single hard-coded passthrough stage |
| Palette catalog | Full catalog + stopped palette CRUD | Minimal — one built-in fallback palette, no CRUD |
| Scene management | Full scene library + assignment | No — assignments fixed to `system:external` |
| Preset value store | Full key/value presets | No |
| Web UI | Full SPA with effects, palettes, scenes | Minimal — network config + output topology only |
| HTTP API surface | ~31 operations across 7 areas | Reduced — system, network config, output topology |
| Inbound frame path | `SetSegmentDisplay` available but unused | Primary data path (DDP receiver → render queue) |
| Outbound frame broadcast | `render_stream` WebSocket telemetry | Optional — may be omitted to save resources |

---

## Architectural Approach

### Guiding Principle: Module Selection, Not Conditional Code

The existing module system already provides build-time inclusion via `modules.json` and `LUMALINK_ENABLE_MODULE_*` flags. The cast-target profile is primarily a **different module selection** paired with one or two **new modules** purpose-built for receiver duty, not a set of `#ifdef` blocks scattered through the kernel.

Where the current architecture assumes certain capabilities are always present (e.g., `EffectManager` always populated, palette catalog always available), the cast-target profile must ensure those kernel services still exist and satisfy their contracts but operate at a degenerate minimum.

### Three Layers of Change

1. **Module-level selection** — exclude feature modules, include receiver modules.
2. **Kernel service floor contracts** — define what it means for `EffectManager`, `PaletteCatalogStore`, and `RenderingManager` to operate with no feature modules populating them.
3. **New receiver-specific modules** — DDP frame receiver, minimal network-config UI.

### Explicit Modularization Direction

To make the cast-target profile viable, **most effect-specific behavior needs to live in the effects module layer rather than in core rendering infrastructure**.

That means the core system should retain only:

- the effect registry seam (`EffectManager`, `EffectRegistration`, factory interfaces)
- the render-stage container and invocation seam used by `RenderSegmentState`
- the minimum fallback behavior needed for an empty registry to remain safe

while effect-domain concerns should progressively move into effect-providing modules:

- concrete effect implementations
- effect parameter descriptors and normalization rules
- effect family/group metadata used by discovery or UI
- any effect-specific HTTP/catalog shaping currently performed outside the owning module

This is broader than the cast-target profile itself. The cast-target profile simply exposes why that separation matters: a receiver build should be able to omit the effects modules entirely without dragging along effect-domain behavior in the kernel.

The same logic applies to **scene application** and to the current **HTTP control surface**:

- scene storage, scene editing, and scene application should not remain entangled if the platform needs builds that can keep one concern while omitting the others
- preset storage and preset application should not remain implicit baseline behavior if some device profiles do not support presets at all
- the current `http` module is likely too broad if it always drags in routes and control handlers for rendering features that some device profiles will never expose

The cast-target profile therefore points toward a stricter decomposition where scene application becomes its own module boundary, preset behavior is explicitly module-owned, and HTTP capability is assembled from smaller API surface modules rather than one large all-purpose HTTP module.

---

## Proposed Module Inventory

### Modules Included in Cast-Target Build

| Module | Role | Notes |
|--------|------|-------|
| `network` | WiFi/network connectivity | Required — device must join network to receive frames |
| `http` | HTTP server | Required — hosts config API and minimal UI |
| `outputs` | Output type registration | Required — device still drives LED buses |
| `web_frontend_lite` *(new)* | Minimal web UI | Network config + output topology pages only; built from Vite env-gated pages |
| `ddp_receiver` *(new)* | DDP frame ingestion | Core data path — receives UDP frames, enqueues `SetSegmentDisplay` commands |
| `mdns` *(new or extracted from network stack)* | Receiver discovery | Required so cast sources can discover cast targets on the LAN |

### Modules Excluded from Cast-Target Build

| Module | Reason |
|--------|--------|
| `effects_core` | No local effect rendering |
| `fire` | No local effect rendering |
| `palette_management` | No palette CRUD or curation |
| `scene_management` | No scene library or assignment |
| `web_frontend` | Full SPA too large; replaced by `web_frontend_lite` |
| `render_stream` | Optional — can omit to save resources |

### Likely Additional Module Splits

The cast-target profile suggests two further modularization steps beyond the initial receiver modules:

| Current Boundary | Likely Future Split | Why |
|------------------|---------------------|-----|
| `scene_management` | `scene_library` and `scene_application` | A device may need to apply scenes without hosting scene authoring, curation, or storage |
| `presets` or preset-owned control surface | `preset_storage` and `preset_application` | A device may need to omit preset persistence and preset-triggered state changes entirely |
| `http` | smaller HTTP surface modules layered over a shared server host | Device roles need different route sets without carrying unrelated control surfaces |

---

## Kernel Service Floor Contracts

The cast-target build still instantiates all five kernel services. Their contracts in the degenerate case:

### EffectManager — Empty Registry

No modules call `registerEffect()`. The registry is empty.

**Impact:** `RenderingManager` must tolerate `effectManager_->find(effectId)` returning `nullptr` for any effect ID. This is already the failure mode for an unknown effect — the change is that *every* effect ID is unknown.

**Required invariant:** When a segment is in `External` render mode, the rendering pipeline must not attempt to resolve or instantiate an effect stage. The current `RenderSegmentState::renderDueFrame()` already gates on `renderMode`; this path must remain safe when `effectStages` is empty.

**Fallback effect:** `App::setUp()` (or a cast-target bootstrap module) should register a single **passthrough no-op effect** under a well-known ID (e.g., `system.passthrough`). This is the only effect the cast-target build ships. It exists solely so that any code path that defensively requires an `EffectRegistration*` to be non-null can resolve one, even though it will never be invoked in the normal `External` render flow.

**Modularization implication:** If the cast-target profile still pulls in significant effect-domain code after excluding `effects_core` and peer effect modules, that is a sign the core/effects boundary is still too broad. The intended end state is that omitting effect modules removes nearly all concrete effect behavior from the build.

### PaletteCatalogStore — Minimal Catalog

No modules register palettes. The catalog is empty except for one built-in entry.

**Fallback palette:** `PaletteCatalogStore::begin()` (or the passthrough bootstrap module) should register a single **identity gradient** (linear black-to-white) under a well-known ID (e.g., `system.identity`). This serves the same defensive-resolution purpose as the passthrough effect — code that requires a valid palette handle will get one, but it is never sampled during `External` frame rendering.

**Required invariant:** `createPalette(source)` with an unresolvable source must still return a valid `RuntimePaletteHandle` (the existing fallback gradient). No change needed if the fallback path already returns a default palette.

### RenderingManager — External-Only State

All segments are assigned `SegmentRenderMode::External`. There is no scene library, no palette selection API, and no effect-stage mutation API exposed over HTTP.

**Configuration persistence:** Output topology (`outputs.json`, `segments.json`) is persisted normally. Render state persistence (`render-state.json`) stores each segment as `External` mode with no effect stages and the fallback palette. This is the only state that changes at runtime through the normal command path.

**Staging/batching:** `stageSegment()` / `applyStagedSegments()` remains available for output topology setup but is not exercised by cast-target runtime flow.

### HardwareManager — Unchanged

Output bus claims and WiFi resource tracking work identically.

### ConfigurationManager — Unchanged

Persistence gateway with fewer documents to manage (no palette library, no scene library, no preset store).

---

## New Module: `ddp_receiver`

### Responsibility

Listen for DDP UDP frames on port 4048, parse frame data, and enqueue `SetSegmentDisplay` render commands for the appropriate segments.

The receive loop runs on **Core 0** alongside the other network-facing control work. In the cast-target profile, HTTP traffic is intentionally minimal and `render_stream` is absent, so Core 0 remains the correct place for UDP ingress and packet parsing.

### Design Sketch

```
DDP transport bound through `lumalink::platform::IPeer` (Core 0, network task)
    ↓
Parse header: sourceId, offset, length, data type, push flag, timecode
    ↓
Map sourceId/offset to segment key (via receiver mapping config)
    ↓
Convert pixel data (RGB/RGBW/etc.) to lw::Color vector
    ↓
RenderingManager::setSegmentDisplay(segmentKey, colors)
    ↓
(Existing path: enqueue SetSegmentDisplayRenderCommand)
    ↓
RenderPipeline drains at frame boundary, writes pixels to segment
    ↓
Output bus show()
```

### Module Dependencies

- `network` (WiFi must be connected before binding UDP socket)
- `outputs` (output topology must be configured for segment mapping)
- `mdns` (cast-target discovery is a prerequisite for the profile)

### Transport Binding

The receiver should not bind directly to a raw platform UDP socket in module-owned code. The DDP transport should be implemented against the existing `lumalink::platform::IPeer` seam so that network I/O remains behind the platform abstraction already used by the broader transport architecture.

This keeps the module focused on:

- DDP packet parsing
- source/offset to segment mapping
- frame arbitration policy
- conversion to `RenderingManager::setSegmentDisplay()` calls

while the platform layer owns:

- packet receive mechanics
- socket lifecycle
- buffer handoff details
- platform-specific UDP behavior

### Configuration

Receiver mapping persisted in `/config/ddp-receiver.json`:

```json
{
    "enabled": true,
    "port": 4048,
    "mappings": [
        {
            "sourceId": 1,
            "offsetRange": [0, 299],
            "segmentKey": "main"
        }
    ]
}
```

### HTTP API Surface

| Method | Path | Description |
|--------|------|-------------|
| GET | `/api/ddp-receiver/config` | Current receiver mapping |
| PUT | `/api/ddp-receiver/config` | Update receiver mapping |
| GET | `/api/ddp-receiver/status` | Frame reception stats (frames/s, last source, errors) |

### Arbitration Policy

If multiple DDP sources send frames for the same mapped segment, the receiver uses **last-writer-wins** semantics.

This is intentionally a `ddp_receiver` module concern rather than a core rendering-architecture concern. The rendering pipeline accepts fully materialized pixel updates; it does not need source-priority semantics beyond whatever frame batch is last enqueued.

---

## New Module: `web_frontend_lite`

### Responsibility

Serve a minimal web UI sufficient for:

1. **Network configuration** — WiFi SSID/password, IP settings.
2. **Output topology** — Define output buses (strip type, pin, length).
3. **Segment topology** — Define segments mapped to outputs.
4. **DDP receiver config** — Source-to-segment mapping.
5. **System status** — Device info, uptime, frame reception health.

### Implementation

- Separate Vite build entry point producing a minimal bundle to `data/www/`.
- No effects page, no palette editor, no scene manager, no preset UI.
- Shared Vite infrastructure with `web_frontend`, using environment variables and module interactions to gate which pages and assets are emitted for the cast-target profile.
- Size target: small enough that the web UI is not the dominant flash consumer.

### Build Integration

The `web_frontend_lite` module should be implemented with shared Vite infrastructure and environment-driven page selection. The build should derive its page set and emitted assets from environment variables provided by the active firmware target and module selection, rather than duplicating frontend source trees.

---

## Build Profile

### PlatformIO Environment

A new environment in `pio/env_pico2w_cast_target.ini` (or similar):

```ini
[env:pico2w_cast_target]
extends = env:pico2w
build_flags =
    ${env:pico2w.build_flags}
    -DLUMALINK_DEVICE_ROLE_CAST_TARGET=1
```

### Module Selection

The build should support an environment variable that points module generation at a non-default module manifest for the active profile. `modules.json` remains the default, while the cast-target build can supply an alternate manifest such as `modules.cast-target.json`.

Example shape:

```ini
[env:pico2w_cast_target]
extends = env:pico2w
build_flags =
    ${env:pico2w.build_flags}
    -DLUMALINK_DEVICE_ROLE_CAST_TARGET=1
    -DLUMALINK_MODULES_MANIFEST=modules.cast-target.json
```

The module-list generation and any dependent build scripts should resolve the manifest path from the environment first and fall back to `modules.json` when unspecified.

Example cast-target manifest:

```json
{
    "modules": [
        { "name": "network",           "enabled": true },
        { "name": "http",              "enabled": true },
        { "name": "outputs",           "enabled": true },
        { "name": "mdns",              "enabled": true },
        { "name": "ddp_receiver",      "enabled": true },
        { "name": "web_frontend_lite", "enabled": true, "targets": ["pico2w_cast_target"] }
    ]
}
```

This gives the cast-target profile hard separation from the default device role without overloading the primary manifest with role-specific exclusions.

### Compile-Time Role Constant

```cpp
#ifndef LUMALINK_DEVICE_ROLE_CAST_TARGET
#define LUMALINK_DEVICE_ROLE_CAST_TARGET 0
#endif
static constexpr bool DeviceRoleCastTarget = LUMALINK_DEVICE_ROLE_CAST_TARGET;
```

This constant enables the small number of places where conditional behavior must live in shared kernel code (e.g., the passthrough-effect bootstrap).

---

## Kernel and Shared Code Changes

### Changes Required in Kernel

| Area | Change | Scope |
|------|--------|-------|
| Effects/core boundary | Move effect-domain behavior out of shared core paths and into effect modules wherever the behavior is not strictly required for registry/factory/render-stage seams | Moderate, incremental |
| Scene/core boundary | Move scene application behavior behind its own module boundary so builds can omit scene authoring/storage without carrying scene-apply semantics in unrelated modules | Moderate, incremental |
| Preset/core boundary | Move preset storage and preset-application behavior behind explicit preset modules so builds can omit presets cleanly | Moderate, incremental |
| HTTP/module boundary | Break the current broad `http` module into a thinner HTTP host plus feature-owned route modules so profile builds can select only the needed API surfaces | Moderate to large |
| `App::setUp()` | Register passthrough effect and identity palette when no feature modules populate them | Small — guarded by empty-registry check or `DeviceRoleCastTarget` |
| `RenderingManager` | Tolerate empty effect registry gracefully | Likely already safe — verify and add defensive checks if not |
| `RenderPipeline` | Ensure `External` render mode never attempts effect instantiation or palette sampling | Likely already safe — verify |
| Build scripts / module generation | Resolve module manifest from environment and generate module registry from the selected manifest | Small — target profile plumbing |
| Platform transport seam | Provide DDP receiver transport implementation against `lumalink::platform::IPeer` for embedded only | Moderate |
| mDNS integration | Advertise cast-target presence so senders can discover receivers | Moderate |

### Changes NOT Required in Kernel

| Area | Why |
|------|-----|
| `RenderCommand` types | `SetSegmentDisplay` already exists |
| `RenderSegmentState` | `renderMode == External` path already implemented |
| `ConfigurationManager` | Persistence gateway is domain-agnostic |
| `OutputFactory` | Output buses are indifferent to frame source |
| `EffectRegistration` / `PaletteCatalogEntry` | Types remain — just unpopulated |

### Effect-Boundary Refactor Targets

The cast-target profile should explicitly drive a cleanup pass around the effect boundary. As a rule, if behavior exists only to support local effect authoring, effect discovery, effect parameter shaping, or effect-family presentation, it belongs in an effects module rather than in shared kernel code.

Candidate work items:

- Move effect metadata assembly as close as possible to effect-module registration.
- Keep effect parameter defaults, ranges, and UI/display hints owned by the registering module.
- Avoid core-owned special cases for named built-in effects beyond the single cast-target fallback passthrough.
- Keep HTTP effect discovery endpoints module-backed rather than hard-coded in shared runtime code.
- Treat empty-effect-registry operation as a first-class supported state for the kernel.

### Scene and HTTP Boundary Refactor Targets

The same decomposition pressure exists around scenes, presets, and HTTP.

Candidate scene-boundary work items:

- Separate scene storage/curation from scene application so they are not one inseparable feature set.
- Ensure segment-assignment and scene-apply behavior can be omitted entirely in receiver-only builds.
- Keep any scene-specific DTO shaping and validation with the owning scene module rather than in unrelated control infrastructure.

Candidate preset-boundary work items:

- Keep preset persistence in an explicit preset-storage module rather than as ambient baseline capability.
- Separate preset application from preset storage if preset-triggered state application remains useful for some profiles but not others.
- Ensure cast-target builds can omit preset APIs and preset-owned state mutation entirely.

Candidate HTTP-boundary work items:

- Reduce `http` to an HTTP server host, shared middleware, and route-registration seams.
- Move feature routes into owning modules such as network config, outputs, scenes, palettes, and DDP receiver.
- Move preset routes into preset-owned modules rather than keeping them as part of a broad always-on control surface.
- Allow build profiles to include only the route modules they need without carrying dormant handlers for omitted features.
- Treat API-surface selection as a module-composition concern rather than a runtime route-hiding concern.

---

## Conceptually Duplicative Modules

The cast-target profile introduces intentional duplication at the module boundary:

| Full Build Module | Cast-Target Counterpart | What Differs |
|-------------------|------------------------|--------------|
| `web_frontend` | `web_frontend_lite` | Reduced page set, smaller bundle |
| (none — effects driven locally) | `ddp_receiver` | Inbound frame reception is a new capability |

`web_frontend` and `web_frontend_lite` are the primary case of conceptual duplication. They both serve a web UI from `data/www/`, both depend on `http`, and both provide network-config and output-topology pages. The options:

1. **Fully separate modules** with independent `web/` source trees. Maximum isolation, but shared pages (network config, output setup) are duplicated.
2. **Single `web_frontend` module with build-time page gating.** A Vite build flag or entry-point selector controls which pages ship. Shared pages are authored once. Module stays singular, but the build output varies by target.
3. **Shared component library + two thin shell modules.** Common web components live in a shared package; `web_frontend` and `web_frontend_lite` are thin shells that import the subset they need.

**Recommendation:** Option 2 (build-time page gating within shared Vite infrastructure) for initial implementation. This matches the cast-target goal without forcing duplicated frontend trees.

---

## HTTP API Surface — Cast-Target Profile

This reduced API surface is easiest to achieve if the current `http` module is decomposed into a small host layer plus feature-owned route contributors. Otherwise the cast-target profile risks depending on a monolithic HTTP module that must internally special-case omitted features.

### Retained Endpoints

| Area | Endpoints | Notes |
|------|-----------|-------|
| System | `GET /api/system/status`, `POST /api/system/restart` | Device health and reboot |
| Outputs | `GET/POST/PUT/DELETE /api/rendering/outputs/*` | Full output topology management |
| Segments | `GET/POST/PUT/DELETE /api/rendering/segments/*` | Full segment topology management |
| Network | `GET/PUT /api/network/config`, `GET /api/network/status` | WiFi configuration |
| DDP Receiver | `GET/PUT /api/ddp-receiver/config`, `GET /api/ddp-receiver/status` | Receiver mapping and health |
| Module Discovery | `GET /api/modules` | Reports cast-target module set |

### Omitted Endpoints

| Area | Endpoints | Reason |
|------|-----------|--------|
| Effects | `GET /api/effects` | No effect catalog |
| Palettes | `GET /api/palettes`, `PUT/DELETE /api/palettes/{paletteId}` | No palette catalog or CRUD |
| Scenes | `GET/PUT/DELETE /api/scenes/*`, `POST /api/scenes/apply` | No scene management |
| Presets | `GET/PUT/DELETE /api/presets/value` | No preset store |
| Render Stream | `GET /api/ws/render-state` | Optional — omit if resources scarce |

These endpoints are omitted by module exclusion — the modules that register them are not included in the build. No HTTP-level route filtering is needed.

---

## Rendering Pipeline Behavior

### Steady-State Frame Flow

```
DDP UDP frame arrives (Core 0)
  → ddp_receiver parses, maps to segment
  → RenderingManager::setSegmentDisplay(segmentKey, pixels)
  → SetSegmentDisplayRenderCommand enqueued
  
RenderPipeline tick boundary (Core 1)
  → Drain command queue
  → Apply SetSegmentDisplay: write pixels directly to RenderSegmentState.pixels
  → Mark output dirty
  → Output bus show()
```

### What the Pipeline Does NOT Do (Cast-Target)

- Does not resolve or instantiate effect stages per segment.
- Does not sample palettes.
- Does not evaluate segment eligibility via `computeScheduleHint()` — external frames are consumed on arrival, not scheduled.
- Does not execute post-render overlay passes.

### Frame Timing Consideration

In the full build, the render loop ticks at a fixed rate and effects produce frames on their own schedule. In cast-target mode, the frame cadence is dictated by the cast source's DDP transmission rate. The render pipeline still ticks, but `External`-mode segments are only updated when a `SetSegmentDisplay` command appears in the queue.

If no frames arrive, the output holds the last received frame indefinitely. The system does not generate idle frames, fade out, or fall back to a local effect. This matches DDP receiver expectations.

---

## Resource Budget Impact

### Flash Savings (Estimated)

| Component Removed | Approximate Savings |
|-------------------|-------------------|
| `effects_core` + `fire` module code | Moderate — effect implementations, parameter descriptors |
| `palette_management` module code | Small |
| `scene_management` module code | Small |
| `web_frontend` → `web_frontend_lite` | Large — full SPA bundle is the dominant flash consumer |
| Stopped palette library (data) | Small |

### RAM Savings (Estimated)

| Component Reduced | Approximate Savings |
|-------------------|-------------------|
| Effect registry entries | Small |
| Palette catalog entries | Small |
| Scene store | Small |
| Preset value store | Small |
| HTTP handler registrations | Small — fewer routes registered |
| Web UI static file cache | None — files served from flash, not cached in RAM |

The dominant resource savings come from **flash** (smaller firmware image + smaller web UI), not RAM. RAM savings are modest because the kernel services themselves are lightweight; it is the module code and data they would populate that consumes resources.

---

## Resolved Decisions

1. **Module manifest selection:** The build supplies an environment variable to select a non-default module manifest, allowing the cast-target profile to use its own manifest instead of overloading the default `modules.json`.

2. **Frontend build gating:** Vite should derive the cast-target page set from environment variables and active module interactions rather than maintaining a fully separate frontend stack.

3. **UDP receive placement:** The DDP receive loop runs on Core 0. In this profile, HTTP is minimal and `render_stream` is omitted, so Core 0 remains the correct ingress point.

4. **Frame arbitration:** Last-writer-wins. This is a `ddp_receiver` policy, not a cross-cutting rendering-kernel concern.

5. **Frame-loss behavior:** In external mode, the device holds the last received frame indefinitely. No timeout fade or local fallback behavior is introduced.

6. **Discovery:** mDNS advertisement is a prerequisite for the cast-target profile.

7. **Platform scope:** The cast-target profile is not a `native_app` target. The DDP receiver should instead be implemented on embedded targets using the `lumalink::platform::IPeer` seam.

## Remaining Technical Detail

1. **Manifest plumbing details:** Whether the environment variable is passed as a build flag, process environment variable, or both needs to be standardized across `tools/gen_module_list.py` and any related build helpers.

2. **mDNS service contract:** The service type, TXT payload, and discovery metadata for cast targets still need to be specified.

3. **DDP mapping granularity:** The receiver config shape shown here assumes offset-range to segment mapping; packet fan-out and partial-segment update rules still need a concrete transport contract.

---

## Relationship to Existing Plans

- **ASSIGN-15 (`system:external` scene):** Direct prerequisite. The cast-target profile depends on `system:external` being a first-class scene assignment so that segments are correctly reported as externally driven.
- **A5 (Control adapters — DDP):** The `ddp_receiver` module is the first concrete realization of DDP as a control adapter, though in receive-only mode rather than the full bidirectional DDP control surface planned in A5.
- **A4 (Rendering domain):** The passthrough effect and identity palette are degenerate forms of concepts already modeled. No new abstractions needed.
- **A7 (Module ecosystem and extension model):** This cast-target profile depends on a stricter interpretation of module ownership, especially around moving concrete effect behavior and effect-facing metadata out of core code and into effect modules.
- **A2 (Configuration and CQRS control core):** Scene application and HTTP route ownership should be revisited so that transport hosting stays separate from feature-specific control surfaces.
- **Render runtime rewrite boundary:** Cast-target operation exercises only the `External` render-mode code path. The rewrite boundary constraints (stable seams, command-only mutation) apply identically.
