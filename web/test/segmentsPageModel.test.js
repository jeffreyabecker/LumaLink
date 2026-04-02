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
          ttl: 'Front rail',
          id: 'front',
          runs: [
            { out: 'main', ps: 0, pl: 30 },
          ],
        },
        active: true,
        activeState: {
          en: true,
          rm: 'effect',
          pal: 'palettes/stops/sunset',
          stg: [
            { eid: 'effects.test.wave', en: true, prm: [] },
          ],
        },
      },
      {
        segment: {
          ttl: 'Accent',
          id: 'accent',
          runs: [
            { out: 'accent', ps: 10, pl: 12 },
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
      { id: 'main', len: 60, tp: 'print' },
      { id: 'accent', len: 20, tp: 'print' },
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
  assert.equal(viewModel.segments[0].definition.id, 'front');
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
    ttl: '',
    id: '',
    runs: [
      { out: 'main', ps: 0, pl: 48 },
    ],
  });
});

test('createDuplicateSegmentDraft generates a unique title and key', () => {
  const existingEntries = createOverviewSnapshot().segments.map((entry) => ({
    definition: entry.segment,
  }));
  existingEntries.push({ definition: { ttl: 'Front rail Copy', id: 'front-copy', runs: [] } });

  const duplicate = createDuplicateSegmentDraft(
    { definition: createOverviewSnapshot().segments[0].segment },
    existingEntries,
    [{ id: 'main', length: 60 }]
  );

  assert.equal(duplicate.ttl, 'Front rail Copy 2');
  assert.equal(duplicate.id, 'front-copy-2');
  assert.equal(duplicate.runs[0].out, 'main');
});

test('validateSegmentDraft rejects empty ids and zero-length runs', () => {
  assert.equal(validateSegmentDraft({ ttl: 'Front', id: '', runs: [{ out: 'main', ps: 0, pl: 10 }] }), 'Segment key is required.');
  assert.equal(validateSegmentDraft({ ttl: 'Front', id: 'front', runs: [{ out: 'main', ps: 0, pl: 0 }] }), 'Run length must be greater than zero.');
});

test('buildSegmentDefinitionPayload normalizes strings and numeric run fields', () => {
  const payload = buildSegmentDefinitionPayload({
    ttl: 'Front rail',
    id: 'front',
    runs: [
      { out: 'main', ps: '10', pl: '20' },
      { out: '', ps: '0', pl: '12' },
    ],
  });

  assert.deepEqual(payload, {
    segment: {
      ttl: 'Front rail',
      id: 'front',
      runs: [
        { out: 'main', ps: 10, pl: 20 },
      ],
    },
  });
});