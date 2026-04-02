import test from 'node:test';
import assert from 'node:assert/strict';

import {
  PaletteCurationPresetKey,
  buildStoppedPalettePresetKey,
  loadPaletteManagementSnapshot,
  savePaletteCuration,
  saveStoppedPalette,
} from '@modules/web_frontend/palettes/service.js';

function createApi(overrides = {})
{
  const calls = [];
  const values = new Map([
    [buildStoppedPalettePresetKey('sunset'), JSON.stringify({ schemaVersion: 1, kind: 'stopped-palette', id: 'sunset', displayName: 'Sunset', stops: '0,220044|255,FFE9A3' })],
    [PaletteCurationPresetKey, JSON.stringify({ schemaVersion: 1, curatedSavedPaletteIds: ['sunset'], curatedBuiltInPaletteIds: ['lw.rainbow'] })],
  ]);

  const api = {
    presets: {
      keys: {
        async get(payload)
        {
          calls.push(['presets.keys.get', payload]);
          return {
            keys: [buildStoppedPalettePresetKey('sunset')],
          };
        },
      },
      value: {
        async get(payload)
        {
          calls.push(['presets.value.get', payload]);
          const value = values.get(payload.presetKey);
          return {
            found: value !== undefined,
            value: value ?? null,
          };
        },
        async set(payload)
        {
          calls.push(['presets.value.set', payload]);
          values.set(payload.key, payload.value);
          return { key: payload.key };
        },
        async remove(payload)
        {
          calls.push(['presets.value.remove', payload]);
          values.delete(payload.key);
          return { key: payload.key };
        },
      },
    },
    palettes: {
      catalog: {
        async get()
        {
          calls.push(['palettes.catalog.get', {}]);
          return {
            palettes: [
              {
                id: 'lw.rainbow',
                displayName: 'Rainbow',
                parameters: [{ id: 'stopCount', name: 'Stop count' }],
              },
            ],
          };
        },
      },
    },
    __calls: calls,
    __values: values,
    ...overrides,
  };

  return api;
}

test('loadPaletteManagementSnapshot merges saved presets, curation, and built-in catalog entries', async () => {
  const api = createApi();

  const snapshot = await loadPaletteManagementSnapshot(api);

  assert.equal(snapshot.savedPalettes.length, 1);
  assert.equal(snapshot.savedPalettes[0].id, 'sunset');
  assert.equal(snapshot.builtInPalettes.length, 1);
  assert.deepEqual(snapshot.curation.curatedBuiltInPaletteIds, ['lw.rainbow']);
  assert.equal(snapshot.issues.length, 0);
});

test('saveStoppedPalette writes the new record and removes an old key on rename', async () => {
  const api = createApi();

  await saveStoppedPalette(api, {
    id: 'sunset-v2',
    displayName: 'Sunset V2',
    stops: '0,220044|255,FFFFFF',
  }, 'sunset');

  assert.equal(api.__values.has(buildStoppedPalettePresetKey('sunset')), false);
  assert.equal(api.__values.has(buildStoppedPalettePresetKey('sunset-v2')), true);
});

test('savePaletteCuration persists both saved and built-in curated ids', async () => {
  const api = createApi();

  const curation = await savePaletteCuration(api, {
    curatedSavedPaletteIds: ['sunset'],
    curatedBuiltInPaletteIds: ['lw.rainbow', 'lw.random-cycle'],
  });

  assert.deepEqual(curation.curatedSavedPaletteIds, ['sunset']);
  assert.deepEqual(curation.curatedBuiltInPaletteIds, ['lw.rainbow', 'lw.random-cycle']);
  assert.match(String(api.__values.get(PaletteCurationPresetKey)), /lw.random-cycle/);
});