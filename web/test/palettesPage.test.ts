import test from 'node:test';
import assert from 'node:assert/strict';

import {
  buildPaletteRecord,
  parsePaletteStops,
  serializePaletteStops,
  suggestPaletteId,
} from '@modules/web_frontend/settings/palettes/page';

test('parsePaletteStops normalizes stopped palette entries and preserves duplicate indices', () => {
  const stops = parsePaletteStops('0,000000 | 68,161609 | 68,EF7C08 | 255,ffffff');

  assert.deepEqual(stops, [
    { index: 0, color: '000000' },
    { index: 68, color: '161609' },
    { index: 68, color: 'EF7C08' },
    { index: 255, color: 'FFFFFF' },
  ]);
  assert.equal(serializePaletteStops(stops), '0,000000|68,161609|68,EF7C08|255,FFFFFF');
});

test('buildPaletteRecord emits the canonical stopped-palette payload', () => {
  const record = buildPaletteRecord({
    id: 'sunset',
    displayName: 'Sunset',
    stops: '',
    stopDrafts: parsePaletteStops('0,220044|255,FFE9A3'),
    available: true,
  });

  assert.deepEqual(record, {
    schemaVersion: 1,
    kind: 'stopped-palette',
    id: 'sunset',
    displayName: 'Sunset',
    stops: '0,220044|255,FFE9A3',
  });
});

test('suggestPaletteId creates a stable unique id from the display name', () => {
  const nextId = suggestPaletteId('Sunset Glow', [
    { id: 'sunset-glow', displayName: 'Sunset Glow', stops: '0,000000|255,FFFFFF' },
    { id: 'sunset-glow-2', displayName: 'Sunset Glow 2', stops: '0,000000|255,FFFFFF' },
  ]);

  assert.equal(nextId, 'sunset-glow-3');
});