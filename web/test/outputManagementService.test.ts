import test from 'node:test';
import assert from 'node:assert/strict';

import {
  removeOutputDefinition,
  saveOutputDefinition,
} from '@modules/web_frontend/settings/outputs/commands';
import {
  loadOutputManagementSnapshot,
} from '@modules/web_frontend/settings/outputs/snapshot';

function createApi()
{
  const calls = [];
  const api = {
    calls,
    getRenderingOutputs: async () => ({
      stateVersion: 3,
      outputs: [
        { outputKey: 'out0', title: 'Output Zero', type: 'print', length: 16, config: { en: true } },
      ],
    }),
    getRenderingOutputCapabilities: async () => ({
      capabilityVersion: 2,
      capabilities: [
        {
          type: 'print',
          description: 'Console print output',
          configSchema: {
            type: 'object',
            required: ['id', 'tp', 'len'],
            properties: {
              id: { type: 'string' },
              tp: { type: 'string', const: 'print' },
              len: { type: 'integer', minimum: 1 },
              en: { type: 'boolean' },
            },
          },
          resourceHints: [],
        },
      ],
    }),
    getRenderingSegmentsOverview: async () => ({
      schemaVersion: 1,
      stateVersion: 5,
      segments: [
        {
          segment: {
            title: 'out0',
            segmentKey: 'out0',
            runs: [{ outputKey: 'out0', pixelStart: 0, pixelLength: 16 }],
          },
          active: false,
          activeState: null,
        },
        {
          segment: {
            title: 'front',
            segmentKey: 'front',
            runs: [{ outputKey: 'out0', pixelStart: 2, pixelLength: 10 }],
          },
          active: true,
          activeState: { segmentKey: 'front', enabled: true },
        },
      ],
    }),
    getSystemHardware: async () => ({
      stateVersion: 4,
      resourcePools: [],
    }),
    addRenderingOutput: async (output) => {
      calls.push(['add', output]);
    },
    removeRenderingOutput: async (outputKey) => {
      calls.push(['remove', outputKey]);
    },
  };

  return api;
}

test('loadOutputManagementSnapshot keeps output definitions separate from derived companion segment metadata', async () => {
  const snapshot = await loadOutputManagementSnapshot(createApi());

  assert.equal(snapshot.outputDefinitions.length, 1);
  assert.equal(snapshot.outputDefinitions[0].id, 'out0');
  assert.equal(snapshot.outputDefinitions[0].title, 'Output Zero');
  assert.equal(snapshot.viewModel.outputs[0].key, 'out0');
  assert.equal(snapshot.viewModel.outputs[0].title, 'Output Zero');
  assert.equal(snapshot.companionSegmentsByOutputKey.get('out0')?.segmentKey, 'out0');
  assert.equal(snapshot.companionSegmentsByOutputKey.get('out0')?.isOutputBackedCandidate, true);
  assert.equal(snapshot.companionSegmentsByOutputKey.has('front'), false);
});

test('saveOutputDefinition and removeOutputDefinition delegate through the output service seam', async () => {
  const api = createApi();

  await saveOutputDefinition(api, { id: 'out1', title: 'Output One', type: 'print', length: 24 });
  await removeOutputDefinition(api, 'out1');

  assert.deepEqual(api.calls, [
    ['add', { outputKey: 'out1', title: 'Output One', type: 'print', length: 24 }],
    ['remove', 'out1'],
  ]);
});