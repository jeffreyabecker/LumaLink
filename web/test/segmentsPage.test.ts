import test from 'node:test';
import assert from 'node:assert/strict';

import { createSegmentDraft } from '@modules/web_frontend/settings/segments/page';

test('createSegmentDraft seeds the first run from the first configured output', () => {
  const draft = createSegmentDraft([
    { outputKey: 'main', title: 'Main strip', type: 'ws2812', length: 48, config: {} },
  ]);

  assert.deepEqual(draft, {
    segmentKey: '',
    title: '',
    runs: [{ outputKey: 'main', pixelStart: 0, pixelLength: 48 }],
    active: false,
    enabled: true,
    renderMode: 'effect',
    paletteSource: '0,000000|255,FFFFFF',
    effectId: '',
  });
});