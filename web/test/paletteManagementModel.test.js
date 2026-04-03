import test from 'node:test';
import assert from 'node:assert/strict';

import {
  buildPaletteGradient,
  buildPaletteManagementViewModel,
  buildStoppedPaletteRecordPayload,
  createDuplicateStoppedPaletteDraft,
  parsePaletteStops,
  validateStoppedPaletteDraft,
  suggestStoppedPaletteId,
} from '@modules/web_frontend/palettes/model.js';

function createSavedPalettes()
{
  return [
    {
      id: 'sunset',
      displayName: 'Sunset',
      stops: '0,220044|96,FF7A18|255,FFE9A3',
    },
    {
      id: 'mint',
      displayName: 'Mint Wash',
      stops: '0,0B1F14|255,8DFFCC',
    },
  ];
}

function createBuiltInPalettes()
{
  return [
    {
      id: 'lw.random-cycle',
      displayName: 'Random Cycle',
      parameterCount: 2,
      parameters: [
        { id: 'seed', name: 'Seed' },
        { id: 'cycleStep', name: 'Cycle step' },
      ],
    },
  ];
}

test('parsePaletteStops validates and normalizes stop strings', () => {
  const parsed = parsePaletteStops('0,000000 | 128,AA00FF | 255,FFFFFF');

  assert.equal(parsed.ok, true);
  assert.equal(parsed.normalized, '0,000000|128,AA00FF|255,FFFFFF');
  assert.equal(parsed.stops.length, 3);
  assert.equal(parsed.stops[1].color, '#AA00FF');
});

test('parsePaletteStops preserves duplicate indices for hard transitions', () => {
  const parsed = parsePaletteStops('0,000000 | 68,161609 | 68,EF7C08 | 255,000134');

  assert.equal(parsed.ok, true);
  assert.equal(parsed.normalized, '0,000000|68,161609|68,EF7C08|255,000134');
  assert.equal(parsed.stops.length, 4);
  assert.equal(parsed.stops[1].index, 68);
  assert.equal(parsed.stops[2].index, 68);
});

test('buildPaletteManagementViewModel merges saved and built-in curation state', () => {
  const viewModel = buildPaletteManagementViewModel(createSavedPalettes(), createBuiltInPalettes(), {
    curatedSavedPaletteIds: ['sunset'],
    curatedBuiltInPaletteIds: ['lw.random-cycle'],
  });

  assert.equal(viewModel.savedCount, 2);
  assert.equal(viewModel.builtInCount, 1);
  assert.equal(viewModel.curatedCount, 2);
  assert.equal(viewModel.savedPalettes[0].entryId, 'saved:mint');
  assert.match(viewModel.savedPalettes[1].summary, /Saved stopped palette/);
  assert.equal(viewModel.builtInPalettes[0].curated, true);
});

test('createDuplicateStoppedPaletteDraft creates unique ids and names', () => {
  const duplicate = createDuplicateStoppedPaletteDraft(
    createSavedPalettes()[0],
    [...createSavedPalettes(), { id: 'sunset-copy', displayName: 'Sunset Copy' }]
  );

  assert.equal(duplicate.displayName, 'Sunset Copy 2');
  assert.equal(duplicate.id, '');
});

test('suggestStoppedPaletteId derives a unique key from the name', () => {
  assert.equal(suggestStoppedPaletteId('Sunset', createSavedPalettes()), 'sunset-2');
  assert.equal(suggestStoppedPaletteId('Mint Wash', createSavedPalettes(), 'mint'), 'mint-wash');
});

test('validateStoppedPaletteDraft rejects malformed stops', () => {
  assert.equal(
    validateStoppedPaletteDraft({ id: 'bad', displayName: 'Bad', stops: '12,GGGGGG' }),
    "Stop '12,GGGGGG' has an invalid color. Use 6-digit or 8-digit hex without #."
  );
});

test('validateStoppedPaletteDraft allows first-save drafts without an explicit key', () => {
  assert.equal(
    validateStoppedPaletteDraft({ id: '', displayName: 'Sunset Copy', stops: '0,000000|255,FFFFFF' }),
    ''
  );
});

test('buildStoppedPaletteRecordPayload normalizes stop strings', () => {
  const payload = buildStoppedPaletteRecordPayload({
    id: 'sunset',
    displayName: 'Sunset',
    stops: '0,220044 | 255,ffe9a3',
  });

  assert.deepEqual(payload, {
    schemaVersion: 1,
    kind: 'stopped-palette',
    id: 'sunset',
    displayName: 'Sunset',
    stops: '0,220044|255,FFE9A3',
  });
  assert.match(buildPaletteGradient(payload.stops), /linear-gradient/);
});