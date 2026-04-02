import test from 'node:test';
import assert from 'node:assert/strict';

import {
  loadOutputManagementSnapshot,
  removeOutputDefinition,
  saveOutputDefinition,
} from '@modules/web_frontend/settings/outputs/service.js';

function createApi()
{
  const calls = [];
  const api = {
    calls,
    rendering: {
      outputs: {
        get: async () => ({
          stateVersion: 3,
          outputs: [
            { id: 'out0', tp: 'print', len: 16, en: true },
          ],
        }),
      },
      outputCapabilities: {
        get: async () => ({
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
      },
      segments: {
        overview: {
          get: async () => ({
            schemaVersion: 1,
            stateVersion: 5,
            segments: [
              {
                segment: {
                  ttl: 'out0',
                  id: 'out0',
                  runs: [{ out: 'out0', ps: 0, pl: 16 }],
                },
                active: false,
                activeState: null,
              },
              {
                segment: {
                  ttl: 'front',
                  id: 'front',
                  runs: [{ out: 'out0', ps: 2, pl: 10 }],
                },
                active: true,
                activeState: { seg: 'front', en: true },
              },
            ],
          }),
        },
      },
      output: {
        add: async ({ output }) => {
          calls.push(['add', output]);
        },
        remove: async ({ outputKey }) => {
          calls.push(['remove', outputKey]);
        },
      },
    },
    system: {
      hardware: {
        get: async () => ({
          stateVersion: 4,
          resourcePools: [],
        }),
      },
    },
  };

  return api;
}

test('loadOutputManagementSnapshot keeps output definitions separate from derived companion segment metadata', async () => {
  const snapshot = await loadOutputManagementSnapshot(createApi());

  assert.equal(snapshot.outputDefinitions.length, 1);
  assert.equal(snapshot.outputDefinitions[0].id, 'out0');
  assert.equal(snapshot.viewModel.outputs[0].key, 'out0');
  assert.equal(snapshot.companionSegmentsByOutputKey.get('out0')?.segmentKey, 'out0');
  assert.equal(snapshot.companionSegmentsByOutputKey.get('out0')?.isOutputBackedCandidate, true);
  assert.equal(snapshot.companionSegmentsByOutputKey.has('front'), false);
});

test('saveOutputDefinition and removeOutputDefinition delegate through the output service seam', async () => {
  const api = createApi();

  await saveOutputDefinition(api, { id: 'out1', tp: 'print', len: 24 });
  await removeOutputDefinition(api, 'out1');

  assert.deepEqual(api.calls, [
    ['add', { id: 'out1', tp: 'print', len: 24 }],
    ['remove', 'out1'],
  ]);
});