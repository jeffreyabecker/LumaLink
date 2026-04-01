import test from 'node:test';
import assert from 'node:assert/strict';

import {
  DefaultCompositeMillisecondsPerTick,
  DefaultCompositeSegmentKey,
  applyCompositeRuntimeSelection,
  createCompositeRuntimePayload,
  loadCompositeRuntimeCatalog,
  prepareCompositeRuntimeState,
} from '../../modules/web_frontend/web/compositeRuntimeClient.js';

import { createEffectCatalogIndex } from '../../modules/composite/web/validation.js';

const effectCatalog = createEffectCatalogIndex([
  {
    id: 'effects.core.colorloop',
    displayName: 'ColorLoop',
    tags: ['source'],
    parameters: [
      { id: 'scale_palette', valueType: 'boolean' },
      { id: 'scroll_rate', valueType: 'float', minValue: 0.5, maxValue: 60 },
    ],
  },
  {
    id: 'effects.core.intensity-in-time-overlay',
    displayName: 'Intensity In Time Overlay',
    tags: ['overlay'],
    parameters: [
      { id: 'cycle_rate', valueType: 'float', minValue: 0.25, maxValue: 60 },
      { id: 'maximum_level', valueType: 'float', minValue: 0, maxValue: 1 },
      { id: 'minimum_level', valueType: 'float', minValue: 0, maxValue: 1 },
      { id: 'background_mode', valueType: 'enum' },
      { id: 'waveform', valueType: 'enum' },
    ],
  },
]);

const compositeSpec = {
  id: 'aurora-wash',
  displayName: 'Aurora Wash',
  tags: ['ambient'],
  abstractParameters: [
    {
      id: 'speed',
      displayName: 'Speed',
      type: 'Slider',
      minValue: 1,
      maxValue: 10,
      defaultValue: 4,
    },
  ],
  stages: [
    {
      effectId: 'effects.core.colorloop',
      parameters: {
        scale_palette: true,
        scroll_rate: { expr: 'speed * 1.5' },
      },
    },
    {
      effectId: 'effects.core.intensity-in-time-overlay',
      parameters: {
        cycle_rate: { expr: '6000 / ms_per_tick' },
        maximum_level: 1,
        minimum_level: 0.15,
        background_mode: 'blend',
        waveform: 'sine',
      },
    },
  ],
};

test('prepareCompositeRuntimeState validates and resolves a saved composite entry', () => {
  const prepared = prepareCompositeRuntimeState(compositeSpec, effectCatalog, {
    msPerTick: DefaultCompositeMillisecondsPerTick,
  });

  assert.equal(prepared.validation.valid, true);
  assert.equal(prepared.usesMillisecondsPerTick, true);
  assert.equal(Array.isArray(prepared.resolvedStages), true);
  assert.equal(prepared.resolvedStages.length, 2);
  assert.equal(prepared.abstractValues.speed, 4);
});

test('createCompositeRuntimePayload normalizes segment key and serializes resolved stages', () => {
  const prepared = prepareCompositeRuntimeState(compositeSpec, effectCatalog, {});
  const payload = createCompositeRuntimePayload({
    segmentKey: 'accent',
    resolvedStages: prepared.resolvedStages,
  });

  assert.equal(payload.segmentKey, 'accent');
  assert.equal(Array.isArray(payload.effectStages), true);
  assert.equal(payload.effectStages.length, 2);
});

test('applyCompositeRuntimeSelection drives the existing rendering control messages', async () => {
  const calls = [];
  const prepared = prepareCompositeRuntimeState(compositeSpec, effectCatalog, {});
  const api = {
    rendering: {
      segmentState: {
        upsert: async (payload) => {
          calls.push(['upsert', payload]);
        },
        renderMode: {
          set: async (payload) => {
            calls.push(['renderMode.set', payload]);
          },
        },
        effectStages: {
          set: async (payload) => {
            calls.push(['effectStages.set', payload]);
          },
        },
        get: async (payload) => {
          calls.push(['get', payload]);
          return { stateVersion: 19 };
        },
      },
    },
  };

  const applied = await applyCompositeRuntimeSelection(api, {
    segmentKey: DefaultCompositeSegmentKey,
    resolvedStages: prepared.resolvedStages,
  });

  assert.equal(applied.payload.segmentKey, DefaultCompositeSegmentKey);
  assert.equal(applied.snapshot.stateVersion, 19);
  assert.deepEqual(calls.map(([name]) => name), ['upsert', 'renderMode.set', 'effectStages.set', 'get']);
});

test('loadCompositeRuntimeCatalog normalizes live effects and stored entries', async () => {
  const api = {
    effects: {
      catalog: {
        get: async () => ({
          effects: [
            {
              id: 'effects.core.colorloop',
              displayName: 'ColorLoop',
              tags: ['source'],
              parameters: [],
            },
          ],
        }),
      },
    },
    presets: {
      keys: {
        get: async () => ({
          keys: ['composite_effects/aurora-wash'],
        }),
      },
      value: {
        get: async () => ({
          found: true,
          value: JSON.stringify(compositeSpec),
        }),
      },
    },
  };

  const catalog = await loadCompositeRuntimeCatalog(api);
  assert.equal(catalog.effects.length, 1);
  assert.equal(catalog.entries.length, 1);
  assert.equal(catalog.entryIssues.length, 0);
  assert.equal(catalog.entries[0].spec.id, 'aurora-wash');
});