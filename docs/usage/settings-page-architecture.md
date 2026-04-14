# Settings Page Architecture

## Purpose

This document defines the standard frontend architecture for LumaLink settings pages that follow the primary/detail record-editing pattern.
It applies to outputs, segments, palettes, scenes, and any future settings page that lets the user browse a collection and edit individual records.

This document complements:

- [web-ui-authoring-guidance.md](./web-ui-authoring-guidance.md) — component model, labels, action layout, primary/detail UX rules
- [app-state-ownership.md](./app-state-ownership.md) — state shape and ownership boundaries
- [web-ui-module-integration-architecture.md](./web-ui-module-integration-architecture.md) — module registration and shell integration
- [07-web-and-http.md](../vision-plan/07-web-and-http.md) — HTTP and web transport layer

## Core Principle

Settings pages should be **obviously correct at a glance**.
Every layer of abstraction, every split file, and every intermediate data shape must earn its place by reducing real complexity.
If a concept can be expressed as a plain function call, a direct property assignment, or an inline block of code, prefer that over introducing a named abstraction.

## Anti-Patterns To Avoid

These patterns have proven harmful in prior LumaLink settings-page work and must not be reintroduced:

- **Generic workflow state machines.** Do not express page behavior through a reusable state-machine primitive with dense callback configuration objects.
  Page lifecycle should be readable as straight-line code, not as a set of hook functions wired into a generic engine.
- **Deep snapshot pipelines.** Do not build layered data transformations (Raw API → Snapshot → ViewModel → Component props) where each layer materializes a new intermediate object.
  Prefer loading API data into store state directly and computing derived values inline during render.
- **Trivial helpers.** Do not extract one-line or two-line operations into named helper functions unless they encode genuine domain logic that would otherwise be duplicated.
  Wrappers that only rename a standard operation, forward a single call, or restate what the call site already says clearly add indirection without reducing complexity.
  Examples of trivial helpers to avoid: a `commands.ts` that wraps `api.save(payload)`, a barrel `model.ts` that re-exports adjacent modules, a `qs()` shorthand for `querySelector()`.
- **Runtime type-shape validators.** Do not add runtime checks that verify the shape of objects already guaranteed by the system's own API contracts or by the code path that produced them.
  Guard at system boundaries (API responses, user input) where data is genuinely untrusted.
  Do not scatter defensive `typeof x === 'object'`, `Array.isArray()`, or nullish-coalescing checks on values that are already known to be the correct type from their origin.
  Runtime shape validation on trusted internal state is noise that obscures the real logic.
- **Action dispatch ceremony.** Do not route simple UI events through a formal action-dispatch system with action keys, reducers, and status tracking when a direct function call achieves the same result.
- **Speculative shared abstractions.** Do not extract a cross-page primitive until a second real consumer proves the contract is stable.
  Keep domain-specific logic local to its page until reuse is demonstrated, not anticipated.

## File Structure

A settings page should use the smallest number of files that keeps concerns clear.

### Standard layout

```
modules/web_frontend/web/settings/<domain>/
  index.ts          entry point (imports page module for bundling)
  index.html        page shell with primary/detail regions and template tags
  page.css          domain-specific styles
  page.ts           all page logic: load, state, mutations, derived values, render, event wiring
```

### Optional additional files

Add these only when the page genuinely benefits:

| File | When to add |
|---|---|
| `schema-fields.ts` | When the page uses JSON Schema to drive form fields and the projection logic exceeds ~30 lines |
| `components.ts` | When a custom element has enough internal rendering and event logic to justify separation from `page.ts` |
| `<domain>.css` | When component-specific styles are large enough to warrant a separate file from `page.css` |

Do not add files for: barrel re-exports, thin API call wrappers, snapshot assembly, draft lifecycle utilities, or view-model construction.
Those concerns belong inline in `page.ts` or as plain functions within the file that uses them.

## Reactive Store Primitive

All settings pages share one minimal reactive store from `web/src/store.ts`.

```ts
type Listener<T> = (state: T) => void;

function createStore<T>(initial: T) {
  let state = initial;
  const listeners = new Set<Listener<T>>();
  return {
    get:       ()               => state,
    set:       (next: T)        => { state = next; for (const fn of listeners) fn(state); },
    update:    (fn: (s: T) => T) => { state = fn(state); for (const fn of listeners) fn(state); },
    subscribe: (fn: Listener<T>) => { listeners.add(fn); return () => listeners.delete(fn); },
  };
}
```

This is the only shared state primitive.
It has no action types, no status enum, no event classes, no generic type parameters beyond the state shape.
Pages call `store.update()` to change state and `store.subscribe()` to trigger re-renders.

## Page State Shape

Each page defines one flat state interface.
Flat means: no nested wrapper objects for internal bookkeeping, no `snapshot.viewModel.entries` chains.

```ts
interface PageState {
  // --- data from API ---
  items:        Item[];
  // ... domain-specific cached API data (capabilities, hardware, etc.)

  // --- UI state ---
  status:       'loading' | 'ready' | 'error';
  error:        string | null;
  selectedKey:  string | null;
  draft:        Record<string, any> | null;
  draftMode:    'create' | 'edit' | null;
}
```

Rules:

- API data lands directly in the store after loading.
  Do not wrap it in an intermediate snapshot or normalize it into a separate object tree.
- UI state fields (`selectedKey`, `draft`, `draftMode`, `status`, `error`) sit at the same level as data fields.
- Derived values (availability classification, visible fields, selected capability) are computed by plain functions at render time, not materialized into stored state.

## Data Loading

Each page has one `load()` async function that fetches all required API data in parallel and writes the result into the store.

```ts
async function load(api) {
  store.update(s => ({ ...s, status: 'loading' }));
  try {
    const [items, capabilities, hardware] = await Promise.all([
      api.getItems(),
      api.getCapabilities(),
      api.getHardware(),
    ]);
    store.update(s => ({ ...s, status: 'ready', items, capabilities, hardware }));
  } catch (e) {
    store.update(s => ({ ...s, status: 'error', error: e instanceof Error ? e.message : String(e) }));
  }
}
```

During the delete-first frontend rewrite, pages should not depend on a shared `FrontendDataApi` or `StorageCache` abstraction.
If a page needs browser caching before a second real consumer exists, keep it explicit and page-local until a replacement primitive is justified by repeated use.

## Mutations

Mutations are plain async functions, not dispatched actions.

```ts
async function saveItem(api) {
  const { draft, draftMode } = store.get();
  if (!draft) return;
  await api.saveItem(buildPayload(draft));
  await load(api);   // reload is the default invalidation strategy
  store.update(s => ({ ...s, draft: null, draftMode: null }));
}
```

- After a mutation, reload the full dataset.
  This is simple, correct, and sufficient for an embedded settings UI.
- Do not build a pub/sub invalidation channel for intra-page state unless a concrete cross-page invalidation need is already proven.

## Derived Values

Values that can be computed from store state should be plain functions, not stored state.

```ts
function getSelectedCapability(state) { ... }
function getAvailability(capability, hardware) { ... }
function getVisibleFields(capability) { ... }
```

Call these during render.
Do not materialize their results into a separate "view model" object in the store.

## Rendering

One `store.subscribe()` callback pushes state to components:

```ts
store.subscribe(state => {
  listEl.setState({ items: state.items, selectedKey: state.selectedKey });
  editorEl.setState({
    draft: state.draft,
    mode: state.draftMode,
    capability: getSelectedCapability(state),
    fields: getVisibleFields(getSelectedCapability(state)),
    availability: getAvailability(getSelectedCapability(state), state.hardware),
  });
  // direct DOM writes for hero counters, banners, error states
});
```

Components are **dumb render targets**:

- They receive pre-computed props via `setState()`.
- They emit semantic events (`item-select`, `draft-patch`, `save`, `delete`, `reset`).
- They perform zero state derivation internally.

## Event Wiring

Event handlers live in `page.ts` and are short, direct `store.update()` or mutation calls:

```ts
listEl.addEventListener('item-select', e => {
  const key = e.detail.key;
  const item = store.get().items.find(i => i.key === key);
  store.update(s => ({ ...s, selectedKey: key, draft: { ...item }, draftMode: 'edit' }));
});

createBtn.addEventListener('click', () => {
  store.update(s => ({ ...s, selectedKey: null, draft: {}, draftMode: 'create' }));
});

editorEl.addEventListener('save', () => saveItem(api));
editorEl.addEventListener('delete', () => deleteItem(api));
```

Do not introduce an event-to-action mapping layer.
The event handler is the mapping.

## Component Guidelines

Follow [web-ui-authoring-guidance.md](./web-ui-authoring-guidance.md) for component model, light DOM, and action layout rules.

Additional rules for settings-page components:

- **Template-driven rendering.** Prefer `<template>` tags with clone-and-bind over imperative `createElement()` trees for structured or repeated content.
- **No internal state derivation.** Components must not call capability-analysis functions, schema-projection functions, or availability classifiers.
  The page computes those values and passes them in via `setState()`.
- **Schema-field rendering.** When a page is schema-driven, `createFieldInput()` should live in a `schema-fields.ts` utility (or inline in the component if small), not in a generic cross-page renderer.
  Extract to a shared location only when a second page is ready to consume it.

## What This Architecture Does Not Include

These concerns are explicitly out of scope for the settings-page architecture.
Do not add them unless a concrete requirement demands it:

- Generic workflow or state-machine primitives
- Action dispatch systems with action keys and reducers
- Snapshot composition or snapshot-versioning layers
- View-model materialization objects
- Pub/sub invalidation channels for intra-page state synchronization
- Undo/redo
- Optimistic mutation with rollback

## Applying To A New Page

To add a new settings page using this architecture:

1. Create the four standard files (`index.ts`, `index.html`, `page.css`, `page.ts`).
2. Define a flat `PageState` interface with the API data fields and UI state fields the page needs.
3. Write `load()`, mutation functions, and derived-value functions as plain functions in `page.ts`.
4. Create one or two custom elements (list + editor) if the page follows primary/detail.
5. Wire `store.subscribe()` → component `setState()` and component events → `store.update()` / mutations.
6. Add a `schema-fields.ts` only if the page uses JSON Schema to drive form fields and the logic is non-trivial.

