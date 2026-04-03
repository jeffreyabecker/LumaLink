import test from 'node:test';
import assert from 'node:assert/strict';

import {
  commitSegmentActivationDraft,
  loadSegmentManagementSnapshot,
  projectSegmentManagementViewModel,
  removeSegmentDefinition,
  saveSegmentDefinition,
  setSegmentActive,
  stageSegmentActivation,
} from '@modules/web_frontend/segments/service.js';

function createApi()
{
  const calls = [];
  const api = {
    calls,
    getRenderingSegmentsOverview: async () => ({
      schemaVersion: 1,
      stateVersion: 7,
      segments: [
        {
          segment: {
            title: 'Front',
            segmentKey: 'front',
            runs: [{ outputKey: 'main', pixelStart: 0, pixelLength: 12 }],
          },
          active: true,
          activeState: { segmentKey: 'front', enabled: true, renderMode: 'effect', paletteSource: 'palettes/stops/sunset', effectStages: [] },
        },
        {
          segment: {
            title: 'Accent',
            segmentKey: 'accent',
            runs: [{ outputKey: 'accent', pixelStart: 4, pixelLength: 8 }],
          },
          active: false,
          activeState: null,
        },
      ],
    }),
    getRenderingOutputs: async () => ({
      outputs: [
        { outputKey: 'main', length: 24, type: 'print' },
        { outputKey: 'accent', length: 12, type: 'print' },
      ],
    }),
    getRenderingSegmentStates: async () => ({
      schemaVersion: 1,
      stateVersion: 8,
      segments: [
        { segmentKey: 'front', enabled: true, renderMode: 'effect', paletteSource: 'palettes/stops/sunset', effectStages: [] },
      ],
    }),
    addRenderingSegmentDefinition: async ({ segment }) => {
      calls.push(['add-definition', segment]);
    },
    removeRenderingSegmentDefinition: async ({ segmentKey }) => {
      calls.push(['remove-definition', segmentKey]);
    },
    upsertRenderingSegmentState: async ({ segmentKey }) => {
      calls.push(['activate', segmentKey]);
    },
    removeRenderingSegmentState: async ({ segmentKey }) => {
      calls.push(['deactivate', segmentKey]);
    },
    applyRenderingDraft: async () => {
      calls.push(['apply']);
    },
    discardRenderingDraft: async () => {
      calls.push(['discard']);
    },
  };

  return api;
}

test('loadSegmentManagementSnapshot exposes segment definitions and committed render states separately', async () => {
  const snapshot = await loadSegmentManagementSnapshot(createApi());

  assert.equal(snapshot.segmentDefinitions.length, 2);
  assert.equal(snapshot.segmentDefinitions[0].segmentKey, 'front');
  assert.equal(snapshot.committedRenderStates.length, 1);
  assert.equal(snapshot.committedRenderStates[0].segmentKey, 'front');
  assert.equal(snapshot.viewModel.segments[0].definition.segmentKey, 'front');
  assert.equal(snapshot.viewModel.segments[0].renderState.committedActive, true);
});

test('projectSegmentManagementViewModel applies pending activation state over the service snapshot', async () => {
  const snapshot = await loadSegmentManagementSnapshot(createApi());
  const viewModel = projectSegmentManagementViewModel(snapshot, new Map([['accent', true]]));
  const accent = viewModel.segments.find((segment) => segment.key === 'accent');

  assert.equal(accent?.renderState.active, true);
  assert.equal(accent?.renderState.hasPendingActivation, true);
});

test('segment service mutation helpers route page actions through the service seam', async () => {
  const api = createApi();

  await saveSegmentDefinition(api, { segment: { segmentKey: 'front', title: 'Front', runs: [] } });
  await removeSegmentDefinition(api, 'front');
  await stageSegmentActivation(api, 'front', true);
  await stageSegmentActivation(api, 'front', false);
  await commitSegmentActivationDraft(api, false);
  await commitSegmentActivationDraft(api, true);

  assert.deepEqual(api.calls, [
    ['add-definition', { segmentKey: 'front', title: 'Front', runs: [] }],
    ['remove-definition', 'front'],
    ['activate', 'front'],
    ['deactivate', 'front'],
    ['apply'],
    ['discard'],
  ]);
});

test('setSegmentActive commits the active toggle immediately', async () => {
  const api = createApi();

  await setSegmentActive(api, 'accent', true);
  await setSegmentActive(api, 'front', false);

  assert.deepEqual(api.calls, [
    ['activate', 'accent'],
    ['apply'],
    ['deactivate', 'front'],
    ['apply'],
  ]);
});

test('stageSegmentActivation treats missing segment state delete as already inactive', async () => {
  const api = createApi();
  api.removeRenderingSegmentState = async ({ segmentKey }) => {
    api.calls.push(['deactivate', segmentKey]);
    const error = new Error('already inactive');
    error.status = 404;
    error.code = 'RENDERING_SEGMENT_STATE_NOT_FOUND';
    throw error;
  };

  await stageSegmentActivation(api, 'front', false);

  assert.deepEqual(api.calls, [
    ['deactivate', 'front'],
  ]);
});