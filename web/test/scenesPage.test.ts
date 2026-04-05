import test from 'node:test';
import assert from 'node:assert/strict';

import {
  buildSceneSpec,
  createSceneDraft,
  deleteSceneFromPresets,
  loadScenesFromPresets,
  resolveSceneSpec,
  saveSceneToPresets,
} from '@modules/web_frontend/settings/scenes/page';

test('buildSceneSpec normalizes tags and authored stage data', () => {
  const spec = buildSceneSpec({
    id: 'aurora-breath',
    displayName: 'Aurora Breath',
    description: 'Layered color motion.',
    tagsText: 'Ambient, color, ambient',
    curated: true,
    abstractParameters: [
      {
        id: 'speed',
        displayName: 'Speed',
        type: 'Slider',
        icon: 'gauge',
        unit: 'x',
        minValue: '1',
        maxValue: '10',
        defaultValue: '5',
        builtInType: '',
        defaultChoice: '0',
        choicesText: '[]',
      },
    ],
    stages: [
      {
        effectId: 'effects.colorloop',
        parametersText: '{"phase_rate":{"expr":"speed * 1000"}}',
      },
    ],
  });

  assert.deepEqual(spec, {
    id: 'aurora-breath',
    displayName: 'Aurora Breath',
    description: 'Layered color motion.',
    tags: ['ambient', 'color'],
    version: 1,
    abstractParameters: [
      {
        id: 'speed',
        displayName: 'Speed',
        type: 'Slider',
        icon: 'gauge',
        unit: 'x',
        minValue: 1,
        maxValue: 10,
        defaultValue: 5,
      },
    ],
    stages: [
      {
        stageIndex: 0,
        effectId: 'effects.colorloop',
        parameters: {
          phase_rate: { expr: 'speed * 1000' },
        },
      },
    ],
  });
});

test('resolveSceneSpec resolves refs, lookup defaults, and expressions', () => {
  const resolved = resolveSceneSpec({
    id: 'aurora-breath',
    displayName: 'Aurora Breath',
    description: '',
    tags: ['ambient'],
    version: 1,
    abstractParameters: [
      {
        id: 'speed',
        displayName: 'Speed',
        type: 'Slider',
        minValue: 1,
        maxValue: 10,
        defaultValue: 5,
      },
      {
        id: 'waveform',
        displayName: 'Waveform',
        type: 'Lookup',
        builtInType: 'waveform',
        defaultChoice: 1,
      },
    ],
    stages: [
      {
        stageIndex: 0,
        effectId: 'effects.colorloop',
        parameters: {
          phase_rate: { expr: 'speed * 1000' },
          waveform: { ref: 'waveform' },
        },
      },
    ],
  });

  assert.deepEqual(resolved.defaults, {
    speed: 5,
    waveform: 'triangle',
  });
  assert.deepEqual(resolved.resolvedStages, [
    {
      stageIndex: 0,
      effectId: 'effects.colorloop',
      parameters: {
        phase_rate: 5000,
        waveform: 'triangle',
      },
    },
  ]);
});

test('scene preset helpers prefer canonical scenes keys and clean up legacy entries', async () => {
  const store = new Map<string, string>([
    ['composite_effects/aurora', JSON.stringify({ id: 'aurora', displayName: 'Legacy Aurora', stages: [], abstractParameters: [] })],
    ['scenes/aurora', JSON.stringify({ id: 'aurora', displayName: 'Aurora', stages: [], abstractParameters: [] })],
    ['scenes/dawn', JSON.stringify({ id: 'dawn', displayName: 'Dawn', stages: [], abstractParameters: [] })],
    ['composite_effects/curation', JSON.stringify({ curatedSceneIds: ['aurora'] })],
  ]);

  const api = {
    async getPresetKeys({ startsWith }: { startsWith?: string; })
    {
      return { keys: [...store.keys()].filter((key) => key.startsWith(startsWith ?? '')) };
    },
    async getPresetValue({ presetKey }: { presetKey: string; })
    {
      return store.has(presetKey)
        ? { found: true, value: store.get(presetKey) ?? null }
        : { found: false, value: null };
    },
    async setPresetValue({ key, value }: { key: string; value: string; })
    {
      store.set(key, value);
      return { key };
    },
    async removePresetValue({ key }: { key: string; })
    {
      store.delete(key);
      return { key };
    },
  };

  const loaded = await loadScenesFromPresets(api);
  assert.equal(loaded.scenes.length, 2);
  assert.equal(loaded.scenes[0].displayName, 'Aurora');
  assert.equal(loaded.scenes[0].source, 'scene');
  assert.deepEqual(loaded.curation.curatedSceneIds, ['aurora']);

  await saveSceneToPresets(api, {
    id: 'aurora-wave',
    displayName: 'Aurora Wave',
    description: 'Migrated scene',
    tags: ['ambient'],
    version: 1,
    abstractParameters: [],
    stages: [],
  }, {
    previousId: 'aurora',
    legacyId: 'aurora',
  });

  assert.equal(store.has('scenes/aurora-wave'), true);
  assert.equal(store.has('scenes/aurora'), false);
  assert.equal(store.has('composite_effects/aurora'), false);

  await deleteSceneFromPresets(api, 'aurora-wave');
  assert.equal(store.has('scenes/aurora-wave'), false);
  assert.equal(store.has('composite_effects/aurora-wave'), false);
});

test('createSceneDraft seeds an initial stage from the first source effect when available', () => {
  const draft = createSceneDraft([
    {
      id: 'effects.colorloop',
      displayName: 'ColorLoop',
      sourceModule: 'effects_core',
      description: 'Rainbow source.',
      tags: ['source'],
      parameters: [],
    },
  ]);

  assert.equal(draft.stages[0].effectId, 'effects.colorloop');
  assert.equal(draft.curated, false);
});