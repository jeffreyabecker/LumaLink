# A6 — Web UI Runtime and UX Contract

## Objective

Define a phone-first, metadata-driven UI runtime that stays synchronized with authoritative backend state, supports peer-level control alongside Serial/DDP clients, and hosts module-contributed custom UI safely.

## Scope

- UI bootstrapping from capabilities and read models.
- Effect/module form generation from descriptors.
- Dependency visibility and ownership clarity in UI state.
- Reconciliation of external mutations (Serial/DDP/module-origin changes).
- Module UI extension host for settings, effect editors, and control overrides.

## Required Capabilities

1. Capability bootstrap from control endpoints (`/api/modules`, `/api/effects`, `/api/state`).
2. Typed effect parameter renderer with descriptor-driven controls.
3. Explicit scope ownership labels (global vs segment vs effect-instance).
4. Mobile-first interaction defaults (single-column, large touch targets, quick flows).
5. Real-time or near-real-time reconciliation of out-of-band state changes.
6. Module-level settings screens can be contributed and mounted without hardcoding in core UI.
7. Modules may contribute custom effect configuration UIs for specific effects.
8. Modules may override default controls (for example color selector) through explicit override policy.
9. Every custom UI contribution has deterministic fallback to default renderer.
10. UI state reconciliation exposes both `stateVersion` and `renderAppliedStateVersion` when available.

## Runtime Contracts

```javascript
export async function bootstrapControlRuntime(api) {
    const [modules, effects, state, catalog, uiExtensions] = await Promise.all([
        api.get('/api/modules'),
        api.get('/api/effects'),
        api.get('/api/state'),
        api.get('/api/control/catalog'),
        api.get('/api/ui/extensions')
    ]);

    return {
        schemaVersion: Math.max(modules.schemaVersion ?? 1, effects.schemaVersion ?? 1, state.schemaVersion ?? 1),
        catalogGeneration: catalog.generation ?? 0,
        modules,
        effects,
        state,
        catalog,
        uiExtensions
    };
}

export function applyMutationEvent(store, evt) {
    // evt = { source, command, scope, payload, stateVersion, renderAppliedStateVersion, correlationId }
    if (evt.stateVersion <= store.stateVersion) {
        return store;
    }
    return store.reconcile(evt);
}
```

## Module UI Extension Model

```typescript
type UiExtensionKind = 'module-settings' | 'effect-editor' | 'control-override';
type UiOverrideMode = 'augment' | 'replace';

interface UiExtensionDescriptor {
    id: string;
    module: string;
    kind: UiExtensionKind;
    mount: string;                // route/slot, e.g. "settings/module/audio" or "control/color-selector"
    targetId?: string;            // effect id or control id being customized
    mode?: UiOverrideMode;        // required for control-override/effect-editor
    priority: number;             // deterministic conflict resolution
    schemaRef?: string;           // config/value schema for the extension
    fallback: 'default-renderer' | 'hide-on-failure';
    enabled: boolean;
}
```

Rules:

- Only enabled descriptors are mountable.
- Resolution order is deterministic: higher `priority`, then stable tie-break by `module` + `id`.
- At most one active `replace` override per mount/target.
- If extension load/render fails, runtime falls back according to `fallback` policy and emits diagnostics.

## Custom UI Use Cases

Module-level settings:

- Modules expose settings schemas + optional `module-settings` extension descriptors.
- UI mounts module settings under a stable module route/section.
- Save/reset flows still execute through A5/A2 command contracts.

Custom UI for effect configuration:

- Effect descriptors may be paired with module-provided `effect-editor` extensions.
- `augment` mode adds advanced controls while keeping default parameter renderer visible.
- `replace` mode can fully replace default effect editor UI for target effect id.

Overriding default UI controls (example: color selector):

- Modules contribute `control-override` descriptors targeting known control ids.
- `augment` mode wraps or extends default control behavior.
- `replace` mode fully replaces default control widget while preserving same command payload contract.
- Override components must emit values compatible with canonical command schema.

## UI State and Module State Management

- UI treats backend as authoritative state source.
- Custom module UI never writes local-only authoritative state.
- All writes go through command endpoints and reconcile via mutation events/read-model refresh.
- Module UI should scope local transient state to view concerns only (draft fields, open panels, ephemeral validation).
- On `catalogGeneration` change, runtime re-resolves extension mounts and revalidates active custom editors.
- When a previously available extension mount is absent from the active catalog, default UI is restored automatically.

## UI Dependency Model

- Every control must expose `scope`: `global`, `segment:<id>`, `effect:<instance>`.
- Controls impacted by other settings must show dependency hints:
    - "Disabled because this effect's palette blend behavior is fixed"
  - "Disabled while DDP override active"
- Advanced settings are progressively disclosed behind an explicit affordance.

Custom extension visibility rules:

- UI must display extension provenance (`provided by <module>`) for replaced controls/editors.
- When multiple candidate extensions exist, UI uses winning extension and exposes conflict diagnostics in developer/advanced view.

## Integration Contracts

- A6→A5: consumes REST adapter and optional mutation stream endpoint.
- A6→A4: renders effect registration data plus palette participation guidance such as sampling notes and parameter descriptors.
- A6→A8: surfaces conflict and diagnostic information in user-readable form.
- A6→A7: module lifecycle and capability metadata drive extension availability.
- A6→A2: uses command/query schemas as the source of truth for both default and custom UI payloads.

## Backlog Breakdown

- A6.1 Capability bootstrap client and schema guards.
- A6.2 Effect parameter renderer v2 (typed, conditional, grouped).
- A6.3 Mobile common-flow screen (power/brightness/segment/effect/palette).
- A6.4 External mutation reconciliation and stale-write prevention.
- A6.5 Dependency/ownership labeling in all editable controls.
- A6.6 Module UI extension registry and mount resolver.
- A6.7 Effect editor customization host (`augment`/`replace` modes).
- A6.8 Control override host (default widget replacement with fallback).

## Ticket Seeds (Ready for Tracking)

### A6-T1 Module Settings Extension Host

- Story: Mount module-provided settings UIs from extension descriptors and schemas.
- Depends on: A5-T1, A7 module capability metadata.
- Deliverables:
    - extension descriptor parser,
    - route/slot mount registry,
    - fallback to schema-driven default settings form.
- DoD:
    - module settings UI appears/disappears with module lifecycle without hardcoded UI routes.

### A6-T2 Effect Editor Customization

- Story: Support module-contributed custom effect editors with `augment` and `replace` modes.
- Depends on: A6-T1, A4 effect metadata contracts.
- Deliverables:
    - effect editor extension API,
    - deterministic conflict resolution,
    - fallback to default parameter renderer.
- DoD:
    - custom effect UI can replace default renderer for selected effect ids safely.

### A6-T3 Control Override Framework

- Story: Allow modules to override specific default controls (for example color selector) while preserving command schema compatibility.
- Depends on: A6-T1.
- Deliverables:
    - control override mount points,
    - payload compatibility validator,
    - runtime fallback and diagnostics.
- DoD:
    - failing override reverts to default control without blocking user interaction.

## Acceptance Criteria

- First meaningful interaction on phone in ≤3 taps from initial load.
- UI prevents silent overwrite when state changes externally.
- Effect parameter controls always match descriptor contract.
- Dependency relationships are visible, never implicit-only.
- Module-provided settings and custom effect UIs can be added/removed at runtime with deterministic fallback.
- Default controls can be overridden (for example color selector) without breaking command schema compatibility.
