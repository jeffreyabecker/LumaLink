import test from 'node:test';
import assert from 'node:assert/strict';

import {
  buildSegmentDefinitionPayload,
  buildSegmentsManagementViewModel,
  createDuplicateSegmentDraft,
  createSegmentDraft,
  validateSegmentDraft,
} from '@modules/web_frontend/segments/model.js';

function createOverviewSnapshot()
{
  return {
    schemaVersion: 1,
    stateVersion: 9,
    segments: [
      {
        segment: {
          title: 'Front rail',
          segmentKey: 'front',
          runs: [
            { outputKey: 'main', pixelStart: 0, pixelLength: 30 },
          ],
        },
        active: true,
        activeState: {
          segmentKey: 'front',
          enabled: true,
          renderMode: 'effect',
          paletteSource: 'palettes/stops/sunset',
          effectStages: [
            { effectId: 'effects.test.wave', enabled: true, parameters: [] },
          ],
        },
      },
      {
        segment: {
          title: 'Accent',
          segmentKey: 'accent',
          runs: [
            { outputKey: 'accent', pixelStart: 10, pixelLength: 12 },
          ],
        },
        active: false,
        activeState: null,
      },
    ],
  };
}

function createOutputsSnapshot()
{
  return {
    stateVersion: 4,
    outputs: [
      { outputKey: 'main', length: 60, type: 'print' },
      { outputKey: 'accent', length: 20, type: 'print' },
    ],
  };
}

test('buildSegmentsManagementViewModel projects counts and active summaries', () => {
  const viewModel = buildSegmentsManagementViewModel(createOverviewSnapshot(), createOutputsSnapshot());

  assert.equal(viewModel.totalCount, 2);
  assert.equal(viewModel.activeCount, 1);
  assert.equal(viewModel.inactiveCount, 1);
  assert.equal(viewModel.pendingActivationCount, 0);
  assert.equal(viewModel.segments[0].key, 'front');
  assert.equal(viewModel.segments[0].definition.segmentKey, 'front');
  assert.equal(viewModel.segments[0].renderState.active, true);
  assert.equal(viewModel.segments[0].renderState.committedActive, true);
  assert.match(viewModel.segments[0].renderState.summary, /Enabled/);
  assert.match(viewModel.segments[0].renderState.summary, /wave/);
  assert.match(viewModel.segments[0].renderState.summary, /sunset/);
  assert.equal(viewModel.segments[1].renderState.summary, 'Library only. No committed render-state entry.');
});

test('buildSegmentsManagementViewModel overlays pending activation changes', () => {
  const pending = new Map([
    ['accent', true],
    ['front', false],
  ]);

  const viewModel = buildSegmentsManagementViewModel(createOverviewSnapshot(), createOutputsSnapshot(), pending);
  const front = viewModel.segments.find((segment) => segment.key === 'front');
  const accent = viewModel.segments.find((segment) => segment.key === 'accent');

  assert.equal(viewModel.activeCount, 1);
  assert.equal(viewModel.pendingActivationCount, 2);
  assert.equal(front?.renderState.active, false);
  assert.equal(front?.renderState.hasPendingActivation, true);
  assert.match(front?.renderState.summary || '', /Pending removal/);
  assert.equal(accent?.renderState.active, true);
  assert.equal(accent?.renderState.hasPendingActivation, true);
  assert.match(accent?.renderState.summary || '', /Pending activation/);
});

test('createSegmentDraft seeds a first run from configured outputs', () => {
  const draft = createSegmentDraft([{ id: 'main', length: 48 }]);

  assert.deepEqual(draft, {
    title: '',
    segmentKey: '',
    runs: [
      { outputKey: 'main', pixelStart: 0, pixelLength: 48 },
    ],
  });
});

test('createDuplicateSegmentDraft generates a unique title and key', () => {
  const existingEntries = createOverviewSnapshot().segments.map((entry) => ({
    definition: entry.segment,
  }));
  existingEntries.push({ definition: { title: 'Front rail Copy', segmentKey: 'front-copy', runs: [] } });

  const duplicate = createDuplicateSegmentDraft(
    { definition: createOverviewSnapshot().segments[0].segment },
    existingEntries,
    [{ id: 'main', length: 60 }]
  );

  assert.equal(duplicate.title, 'Front rail Copy 2');
  assert.equal(duplicate.segmentKey, 'front-copy-2');
  assert.equal(duplicate.runs[0].outputKey, 'main');
});

test('validateSegmentDraft rejects empty ids and zero-length runs', () => {
  assert.equal(validateSegmentDraft({ title: 'Front', segmentKey: '', runs: [{ outputKey: 'main', pixelStart: 0, pixelLength: 10 }] }), 'Segment key is required.');
  assert.equal(validateSegmentDraft({ title: 'Front', segmentKey: 'front', runs: [{ outputKey: 'main', pixelStart: 0, pixelLength: 0 }] }), 'Run length must be greater than zero.');
});

test('buildSegmentDefinitionPayload normalizes strings and numeric run fields', () => {
  const payload = buildSegmentDefinitionPayload({
    title: 'Front rail',
    segmentKey: 'front',
    runs: [
      { outputKey: 'main', pixelStart: '10', pixelLength: '20' },
      { outputKey: '', pixelStart: '0', pixelLength: '12' },
    ],
  });

  assert.deepEqual(payload, {
    segment: {
      title: 'Front rail',
      segmentKey: 'front',
      runs: [
        { outputKey: 'main', pixelStart: 10, pixelLength: 20 },
      ],
    },
  });
});