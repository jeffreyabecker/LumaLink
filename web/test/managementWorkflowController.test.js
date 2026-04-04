import test from 'node:test';
import assert from 'node:assert/strict';

import { createSnapshotCache } from '../src/management/cache.js';
import {
  createManagementInvalidationChannel,
  publishManagementInvalidation,
} from '../src/management/invalidation.js';
import { createManagementWorkflowController, WorkflowStore } from '../src/management/workflowController.js';

function cloneValue(value)
{
  if (typeof globalThis.structuredClone === 'function')
  {
    return globalThis.structuredClone(value);
  }

  return JSON.parse(JSON.stringify(value));
}

function createStorage()
{
  const entries = new Map();

  return {
    get length()
    {
      return entries.size;
    },
    getItem(key)
    {
      return entries.has(key) ? entries.get(key) : null;
    },
    setItem(key, value)
    {
      entries.set(key, value);
    },
    removeItem(key)
    {
      entries.delete(key);
    },
    key(index)
    {
      return [...entries.keys()][index] ?? null;
    },
  };
}

function createWorkflowHarness()
{
  const storage = createStorage();
  const invalidationChannel = createManagementInvalidationChannel();
  const cache = createSnapshotCache({
    keyPrefix: 'picoled:test:records',
    entryKey: 'snapshot:v1',
    ttlMs: 1000,
    validator: (snapshot) => Array.isArray(snapshot?.entries),
  });

  let now = 100;
  let loadCount = 0;
  let liveSnapshot = {
    entries: [
      { id: 'alpha', name: 'Alpha' },
    ],
  };

  const controller = createManagementWorkflowController({
    loadSnapshot: async () => {
      loadCount += 1;
      now += 10;
      return cloneValue(liveSnapshot);
    },
    getEntries: (snapshot) => snapshot?.entries ?? [],
    getEntryKey: (entry) => entry.id,
    createDraftForCreate: () => ({ id: '', name: '', created: true }),
    createDraftForSelection: ({ entry }) => ({ id: entry.id, name: entry.name }),
    rebaseCreateDraft: ({ draft }) => ({ ...draft, rebased: true }),
    readCache: () => cache.read(storage, now),
    writeCache: (snapshot) => cache.write(snapshot, storage, now),
    invalidationChannel,
    invalidationFilter: { scope: 'records' },
    shouldRefreshOnInvalidation: ({ invalidation }) => invalidation?.scope === 'records',
    saveRecord: async ({ draft }) => {
      const savedRecord = {
        id: String(draft.id || 'generated').trim(),
        name: String(draft.name || '').trim(),
      };

      liveSnapshot = {
        entries: [
          ...liveSnapshot.entries.filter((entry) => entry.id !== savedRecord.id),
          savedRecord,
        ].sort((left, right) => left.id.localeCompare(right.id)),
      };

      return {
        selectionKey: savedRecord.id,
        notice: 'Saved record.',
        invalidations: [{ scope: 'records', reason: 'saved', keys: [savedRecord.id] }],
      };
    },
    deleteRecord: async ({ selectedEntry }) => {
      liveSnapshot = {
        entries: liveSnapshot.entries.filter((entry) => entry.id !== selectedEntry.id),
      };

      return {
        notice: 'Deleted record.',
        invalidations: [{ scope: 'records', reason: 'deleted', keys: [selectedEntry.id] }],
      };
    },
  });

  return {
    cache,
    controller,
    invalidationChannel,
    get loadCount()
    {
      return loadCount;
    },
    get liveSnapshot()
    {
      return liveSnapshot;
    },
    set liveSnapshot(value)
    {
      liveSnapshot = cloneValue(value);
    },
    now,
    storage,
  };
}

async function flushAsyncWork()
{
  await new Promise((resolve) => setTimeout(resolve, 0));
}

test('management workflow controller keeps cached hydration and an explicit empty detail state until selection or create', async () => {
  const harness = createWorkflowHarness();
  const cachedSnapshot = {
    entries: [{ id: 'alpha', name: 'Alpha' }],
  };

  harness.cache.write(cachedSnapshot, harness.storage, 100);

  harness.controller.dispatch('hydrateFromCache');

  assert.equal(harness.controller.state.snapshot.entries.length, 1);
  assert.equal(harness.controller.state.mode, 'empty');
  assert.equal(harness.controller.state.draft, null);
  assert.equal(harness.controller.state.cache.source, 'cache');

  await harness.controller.dispatch('loadSnapshot');

  assert.equal(harness.controller.state.snapshot.entries[0].id, 'alpha');
  assert.equal(harness.controller.state.mode, 'empty');
  assert.equal(harness.loadCount, 1);

  harness.controller.destroy();
});

test('management workflow controller compatibility factory returns the shared workflow store base class', () => {
  const controller = createManagementWorkflowController({
    loadSnapshot: async () => ({ entries: [] }),
    getEntries: (snapshot) => snapshot?.entries ?? [],
    createDraftForCreate: () => ({ id: '' }),
    createDraftForSelection: ({ entry }) => ({ id: entry.id }),
  });

  assert.equal(controller instanceof WorkflowStore, true);
  assert.equal(controller.store, controller);

  controller.destroy();
});

test('management workflow controller resets drafts, reconciles save/delete, and refreshes on typed invalidation signals', async () => {
  const harness = createWorkflowHarness();

  await harness.controller.dispatch('loadSnapshot');

  harness.controller.dispatch('startCreate');
  assert.equal(harness.controller.state.mode, 'create');
  assert.deepEqual(harness.controller.state.draft, { id: '', name: '', created: true });

  harness.controller.dispatch('patchDraft', { id: 'beta', name: 'Beta' });
  harness.controller.dispatch('resetDraft');
  assert.deepEqual(harness.controller.state.draft, { id: '', name: '', created: true });

  harness.controller.dispatch('patchDraft', { id: 'beta', name: 'Beta' });
  await harness.controller.dispatch('saveDraft');

  assert.equal(harness.controller.state.selectionKey, 'beta');
  assert.equal(harness.controller.state.mode, 'edit');
  assert.equal(harness.controller.state.notice, 'Saved record.');
  assert.equal(harness.controller.state.snapshot.entries.length, 2);
  assert.equal(harness.loadCount, 2);
  assert.deepEqual(harness.cache.read(harness.storage, 200)?.entries.map((entry) => entry.id), ['alpha', 'beta']);

  harness.controller.dispatch('patchDraft', { name: 'Beta Prime' });
  harness.controller.dispatch('resetDraft');
  assert.deepEqual(harness.controller.state.draft, { id: 'beta', name: 'Beta' });

  harness.liveSnapshot = {
    entries: [
      ...harness.liveSnapshot.entries,
      { id: 'gamma', name: 'Gamma' },
    ],
  };

  publishManagementInvalidation(harness.invalidationChannel, {
    scope: 'records',
    reason: 'saved',
    keys: ['gamma'],
    sourceId: 'external-controller',
  });

  await flushAsyncWork();

  assert.equal(harness.loadCount, 3);
  assert.deepEqual(harness.controller.state.snapshot.entries.map((entry) => entry.id), ['alpha', 'beta', 'gamma']);
  assert.equal(harness.controller.state.invalidation.count, 1);
  assert.equal(harness.controller.state.invalidation.last.scope, 'records');

  harness.controller.dispatch('selectEntry', { selectionKey: 'beta' });
  await harness.controller.dispatch('deleteSelection');

  assert.equal(harness.loadCount, 4);
  assert.equal(harness.controller.state.mode, 'empty');
  assert.equal(harness.controller.state.selectionKey, '');
  assert.equal(harness.controller.state.draft, null);
  assert.equal(harness.controller.state.notice, 'Deleted record.');
  assert.deepEqual(harness.controller.state.snapshot.entries.map((entry) => entry.id), ['alpha', 'gamma']);

  harness.controller.destroy();
});