# A6 — Web UI Runtime and UX Contract

## Objective

Define a phone-first, metadata-driven UI runtime that stays synchronized with authoritative backend state and supports peer-level control alongside Serial/DDP clients.

## Scope

- UI bootstrapping from capabilities and read models.
- Effect/module form generation from descriptors.
- Dependency visibility and ownership clarity in UI state.
- Reconciliation of external mutations (Serial/DDP/module-origin changes).

## Required Capabilities

1. Capability bootstrap from control endpoints (`/api/modules`, `/api/effects`, `/api/state`).
2. Typed effect parameter renderer with descriptor-driven controls.
3. Explicit scope ownership labels (global vs segment vs effect-instance).
4. Mobile-first interaction defaults (single-column, large touch targets, quick flows).
5. Real-time or near-real-time reconciliation of out-of-band state changes.

## Runtime Contracts

```javascript
export async function bootstrapControlRuntime(api) {
    const [modules, effects, state] = await Promise.all([
        api.get('/api/modules'),
        api.get('/api/effects'),
        api.get('/api/state')
    ]);

    return {
        schemaVersion: Math.max(modules.schemaVersion ?? 1, effects.schemaVersion ?? 1, state.schemaVersion ?? 1),
        modules,
        effects,
        state
    };
}

export function applyMutationEvent(store, evt) {
    // evt = { source, command, scope, payload, stateVersion, correlationId }
    if (evt.stateVersion <= store.stateVersion) {
        return store;
    }
    return store.reconcile(evt);
}
```

## UI Dependency Model

- Every control must expose `scope`: `global`, `segment:<id>`, `effect:<instance>`.
- Controls impacted by other settings must show dependency hints:
  - "Hidden because paletteMode=ignored"
  - "Disabled while DDP override active"
- Advanced settings are progressively disclosed behind an explicit affordance.

## Integration Contracts

- A6→A5: consumes REST adapter and optional mutation stream endpoint.
- A6→A4: renders effect and palette metadata (`paletteMode`, `blendPolicy`, parameter descriptors).
- A6→A8: surfaces conflict and diagnostic information in user-readable form.

## Backlog Breakdown

- A6.1 Capability bootstrap client and schema guards.
- A6.2 Effect parameter renderer v2 (typed, conditional, grouped).
- A6.3 Mobile common-flow screen (power/brightness/segment/effect/palette).
- A6.4 External mutation reconciliation and stale-write prevention.
- A6.5 Dependency/ownership labeling in all editable controls.

## Acceptance Criteria

- First meaningful interaction on phone in ≤3 taps from initial load.
- UI prevents silent overwrite when state changes externally.
- Effect parameter controls always match descriptor contract.
- Dependency relationships are visible, never implicit-only.
