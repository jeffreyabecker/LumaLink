import test from 'node:test';
import assert from 'node:assert/strict';

import { createSegmentManagementController } from '@modules/web_frontend/settings/segments/workflow.js';

function createSegmentApi(initialSegments = [])
{
  const definitions = new Map(initialSegments.map((segment) => [segment.segmentKey, { ...segment }]));

  return {
    definitions,
    api: {
      async getRenderingSegmentsOverview()
      {
        return {
          segments: [...definitions.values()].map((segment) => ({ segment })),
        };
      },
      async getRenderingOutputs()
      {
        return {
          outputs: [
            { outputKey: 'strip-a', type: 'ws2812', length: 60 },
          ],
        };
      },
      async getRenderingSegmentStates()
      {
        return {
          segments: [],
        };
      },
      async addRenderingSegmentDefinition({ segment })
      {
        definitions.set(segment.segmentKey, { ...segment });
      },
      async removeRenderingSegmentDefinition({ segmentKey })
      {
        definitions.delete(segmentKey);
      },
    },
  };
}

test('segment management workflow keeps the detail pane empty until the user selects or creates a definition', async () => {
  const { api } = createSegmentApi([
    {
      title: 'Main Strip',
      segmentKey: 'main-strip',
      runs: [{ outputKey: 'strip-a', pixelStart: 0, pixelLength: 60 }],
    },
  ]);

  const controller = createSegmentManagementController(api);
  await controller.dispatch('loadSnapshot');

  assert.equal(controller.state.mode, 'empty');
  assert.equal(controller.state.selectionKey, '');
  assert.equal(controller.state.draft, null);
  assert.equal(controller.state.viewModel.segments.length, 1);

  controller.destroy();
});

test('segment management workflow saves new definitions and reselects them by key', async () => {
  const { api, definitions } = createSegmentApi();
  const controller = createSegmentManagementController(api);

  await controller.dispatch('loadSnapshot');
  controller.dispatch('startCreate');
  controller.dispatch('patchDraft', {
    title: 'Upper Rail',
    segmentKey: 'upper-rail',
    runs: [{ outputKey: 'strip-a', pixelStart: 0, pixelLength: 24 }],
  });

  await controller.dispatch('saveDraft');

  assert.equal(controller.state.mode, 'edit');
  assert.equal(controller.state.selectionKey, 'upper-rail');
  assert.equal(controller.state.notice, 'Added segment definition upper-rail.');
  assert.equal(definitions.has('upper-rail'), true);

  controller.destroy();
});
