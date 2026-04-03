# PicoLED IoT Connectivity And Provisioning Backlog

Purpose: define a coherent module plan for device connectivity on Pico W class targets, including Wi-Fi station mode, fallback captive-portal provisioning, browser-based Wi-Fi configuration, and adjacent network services such as mDNS and NTP.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/vision-plan/03-module-system.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`
- `docs/usage/app-state-ownership.md`
- `docs/usage/web-ux-backend-contracts.md`
- `docs/backlog/task-lists/998-network-http-web-backlog.md`

## Problem Statement

PicoLED needs a first-pass connectivity story for firmware targets that use Arduino networking on Raspberry Pi Pico W class hardware.

That story must cover:

- joining an existing Wi-Fi network in station mode,
- exposing a browser-driven configuration flow for Wi-Fi credentials and related network settings,
- recovering from missing or invalid credentials by entering a provisioning mode,
- presenting a captive-portal experience that can reliably get the user to the provisioning UI,
- enabling adjacent discovery and time services once connectivity is established.

The architecture should fit the current repo rules:

- modules own lifecycle and module-local state,
- `http` hosts the HTTP transport surface,
- `web_frontend` owns static browser assets,
- persistent configuration remains owned through `ConfigurationManager`,
- route handlers stay thin and do not become the source of truth for connectivity state.

## Recommended Module Boundaries

### `network`

Keep `network` as the low-level platform transport and socket-factory provider. It should not become the owner of Wi-Fi credentials, connection policy, captive-portal flow, or browser-facing provisioning semantics.

### `wifi`

Add a dedicated `wifi` module that owns:

- persisted Wi-Fi configuration,
- station and access-point mode policy,
- connection-state tracking and retries,
- provisioning-mode state machine,
- captive-portal enablement policy,
- `/api/wifi/...` config and status endpoints.

This module should be the authoritative owner for mutable Wi-Fi intent and runtime status.

### `http`

Keep `http` as the HTTP route host and server-task owner.

Do not split it into separate build-selected `service-provider` and `api` modules just to support captive portal. The current architecture already prefers one transport-host module that publishes server services, while feature modules register their own route families against that host.

What should change instead is internal structure, not module shape:

- keep transport ownership in `http`,
- keep route registration explicit and readable,
- allow feature modules such as `wifi` to register provisioning and captive-portal routes through the published HTTP config service,
- add narrowly scoped middleware or filters in `http` only if captive-portal interception requires transport-level behavior.

### `web_frontend`

Keep `web_frontend` as the owner of static browser assets for the normal configuration UI and any dedicated provisioning page shell.

The captive portal should preferably land the browser on a small provisioning page served from the same static asset model rather than introducing a second, special server-side page system.

### `mdns`

Add `mdns` as a peer module that depends on successful network attachment from `wifi`.

It should own:

- service advertisement policy,
- device host naming rules,
- publication of the device web endpoint and any other discoverable services,
- `/api/mdns/...` status and config if user-facing control is required.

### `ntp`

Add `ntp` as a peer module that depends on the device having working IP connectivity.

It should own:

- time-server configuration,
- sync schedule and backoff,
- current synchronization status,
- optional publication of time-health diagnostics.

It should not be responsible for deciding whether Wi-Fi is connected; it consumes connectivity, it does not own it.

## Captive Portal Stance

Captive portal behavior does not require splitting the current `http` module into separate modules.

The cleaner fit is:

- `wifi` decides when provisioning mode is active,
- `wifi` requests AP mode and captive-portal behavior from platform Wi-Fi services,
- `http` continues to host the listener and route table,
- `wifi` registers the provisioning API routes and any portal redirect endpoints it needs,
- `web_frontend` serves the provisioning page assets,
- optional DNS interception or special redirect handling is introduced as a focused support seam, not as a reason to move all API ownership out of `http`.

Split the `http` module only if the implementation reveals a real repeated need for a reusable HTTP-host kernel service independent of the module lifecycle. The current repo direction does not justify that split yet.

## Service Interaction Model

Suggested startup and steady-state ordering:

1. `network` publishes platform transport factories.
2. `wifi` loads persisted Wi-Fi config and decides startup mode.
3. `wifi` attempts station attach when credentials are valid.
4. `wifi` falls back to AP plus captive-portal provisioning mode when attach fails, times out, or credentials are absent.
5. `http` starts and hosts both normal and provisioning route surfaces.
6. `web_frontend` serves browser assets appropriate to the active mode.
7. `mdns` starts only when the device has a stable hostname and IP identity worth advertising.
8. `ntp` starts only after connectivity is sufficiently established.

Suggested control responsibilities:

- `wifi` exposes config and status reads or writes such as SSID, security mode, DHCP or static-IP intent, current mode, last connection failure, RSSI, hostname, and provisioning state.
- `mdns` exposes discovery status, effective host label, and advertised service set.
- `ntp` exposes enabled state, source servers, last sync result, and current sync health.

## Ownership Rules For Future Implementation

- `wifi` should be the only writer for mutable Wi-Fi connection and provisioning state.
- Persisted Wi-Fi settings should flow through `ConfigurationManager` with module-owned codec functions.
- HTTP handlers should not directly mutate transport or Wi-Fi runtime internals outside the `wifi` owner seam.
- Background reconnect loops, AP watchdogs, captive-portal checks, mDNS announce refresh, and NTP sync loops should be module-owned tasks registered through `Tasks`.
- `mdns` and `ntp` should observe `wifi` state through explicit services or module-owned query seams rather than duplicating connectivity state.
- Any implementation that changes runtime ownership or persistence flow must update `docs/usage/app-state-ownership.md`.

## Scope

This backlog owns:

- Wi-Fi module bootstrap and configuration persistence,
- station-mode connection lifecycle,
- provisioning-mode fallback policy,
- captive-portal support planning and implementation,
- Wi-Fi browser configuration API contracts,
- provisioning-page backend prerequisites,
- mDNS and NTP module planning tied to Wi-Fi availability,
- ownership and task-model documentation updates required by the implementation.

This backlog does not own:

- full browser UX or visual design implementation,
- MQTT, OTA, or other higher-level IoT integrations,
- unrelated refactors of the rebuilt `http` rendering route stack,
- a generic kernel-wide service-discovery framework.

## Phase A - Connectivity Architecture Lock

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| IOT-01 | todo | Lock the PicoLED connectivity module split | none | The repo docs and backlog explicitly treat `network`, `wifi`, `http`, `web_frontend`, `mdns`, and `ntp` as separate responsibilities with no catch-all `iot` owner for mutable runtime state |
| IOT-02 | todo | Document captive-portal ownership boundaries | IOT-01 | The docs state that captive portal is primarily `wifi` policy plus `http` hosting, not a reason to split `http` into service-provider and API modules |
| IOT-03 | todo | Define first-pass Wi-Fi configuration contract | IOT-01 | A contract note or backlog-owned draft identifies the persisted Wi-Fi settings and runtime status fields needed for provisioning and diagnostics |
| IOT-04 | todo | Update state-ownership documentation for connectivity domains | IOT-02, IOT-03 | `docs/usage/app-state-ownership.md` records authoritative owners for Wi-Fi config, Wi-Fi runtime status, captive-portal state, mDNS state, and NTP state |

## Phase B - Wi-Fi Module Bootstrap

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| IOT-05 | todo | Add `wifi` module metadata and registration | IOT-01 | A build-selectable `wifi` module exists with declared dependencies, rank, and firmware bootstrap entry |
| IOT-06 | todo | Implement persisted Wi-Fi settings loading and save flow | IOT-03 | `wifi` can read and write its configuration through `ConfigurationManager` using module-owned codec functions |
| IOT-07 | todo | Implement station-mode connection manager | IOT-05, IOT-06 | `wifi` can attempt connection with retry or timeout policy and publishes stable runtime status fields for success and failure |
| IOT-08 | todo | Add Wi-Fi health, status, and config HTTP endpoints | IOT-05, IOT-06 | `wifi` registers explicit `/api/wifi/...` routes through the hosted HTTP config seam without making `http` the owner of Wi-Fi policy |

## Phase C - Captive Portal And Provisioning

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| IOT-09 | todo | Define provisioning-mode activation rules | IOT-07 | The repo documents when firmware enters AP plus captive-portal mode, when it retries station mode, and how the user exits provisioning successfully |
| IOT-10 | todo | Add AP-mode runtime ownership seam to `wifi` | IOT-09 | `wifi` can enable and disable provisioning AP mode without leaking platform Wi-Fi control into unrelated modules |
| IOT-11 | todo | Implement captive-portal redirect and discovery support | IOT-09, IOT-10 | Firmware can direct a newly connected client toward the provisioning surface using focused DNS or redirect support appropriate for the platform |
| IOT-12 | todo | Add provisioning API endpoints and write flow | IOT-08, IOT-10, IOT-11 | `wifi` exposes explicit provisioning endpoints that accept credential updates, validate them, persist them, and trigger the station reconnect flow |
| IOT-13 | todo | Expose provisioning-page static asset route through existing frontend hosting model | IOT-12 | The provisioning browser page is served by the normal static-asset path and does not require a separate server-side page framework |
| IOT-14 | todo | Add captive-portal and provisioning integration tests | IOT-11, IOT-12, IOT-13 | Native or controller-level tests cover provisioning-mode state transitions, redirect behavior, credential submission, and successful exit back to station mode |

## Phase D - Discovery And Time Services

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| IOT-15 | todo | Add `mdns` module bootstrap and dependency on Wi-Fi readiness | IOT-07 | `mdns` starts only when connectivity prerequisites are met and publishes health or status metadata |
| IOT-16 | todo | Publish device web endpoint and host identity via mDNS | IOT-15 | The device advertises a stable host name and HTTP service record suitable for browser discovery on the local network |
| IOT-17 | todo | Add `ntp` module bootstrap and dependency on Wi-Fi readiness | IOT-07 | `ntp` starts only after connectivity is usable and exposes current sync health |
| IOT-18 | todo | Implement NTP sync configuration, runtime status, and diagnostics surface | IOT-17 | `ntp` owns its settings, performs sync according to policy, and exposes status needed by diagnostics or future UI |

## Phase E - Hardening And Follow-on Integration

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| IOT-19 | todo | Define degraded-mode behavior when connectivity flaps | IOT-07, IOT-09, IOT-15, IOT-17 | The repo documents how Wi-Fi loss affects provisioning, mDNS, NTP, and HTTP availability, including retry versus fallback rules |
| IOT-20 | todo | Add module status projections for shared diagnostics and shell hydration | IOT-08, IOT-16, IOT-18 | Existing runtime or module status reads can report Wi-Fi, provisioning, mDNS, and NTP health without introducing browser-owned truth |
| IOT-21 | todo | Reconcile connectivity work with the broader network backlog | IOT-14, IOT-18 | Cross-links and dependencies are updated in `998-network-http-web-backlog.md` so the repo has one coherent network-facing plan |

## Notes

- If platform limitations make true captive-portal DNS interception infeasible on the first pass, land a reduced provisioning mode that still provides AP plus a known local setup URL and keep the full captive-portal experience as a follow-on task.
- If the provisioning surface needs a very small dedicated page, keep it inside `web_frontend` as a focused static shell rather than coupling provisioning UX directly into `http` handlers.
- `mqtt`, OTA, cloud telemetry, or device-claiming workflows should be scheduled separately after the Wi-Fi ownership and provisioning story is stable.