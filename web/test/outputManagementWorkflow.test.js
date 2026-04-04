import test from 'node:test';
import assert from 'node:assert/strict';

import { WorkflowActionKeys } from '@modules/web_frontend/workflow.js';
import { createOutputManagementStore } from '@modules/web_frontend/settings/outputs/workflow.js';

function createApi()
{
  const outputs = [
    { outputKey: 'out0', title: 'Output Zero', type: 'print', length: 16, config: { en: true } },
  ];
  const calls = [];
  return {
    calls,
    getRenderingOutputs: async () => ({
      stateVersion: 3,
      outputs,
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
      segments: [],
    }),
    getSystemHardware: async () => ({
      stateVersion: 4,
      resourcePools: [],
    }),
    addRenderingOutput: async ({ output }) => {
      calls.push(['add', output]);
      const existingIndex = outputs.findIndex((entry) => entry.outputKey === output.outputKey);
      if (existingIndex >= 0)
      {
        outputs.splice(existingIndex, 1, output);
        return;
      }

      outputs.push(output);
    },
    removeRenderingOutput: async ({ outputKey }) => {
      calls.push(['remove', outputKey]);
      const index = outputs.findIndex((entry) => entry.outputKey === outputKey);
      if (index >= 0)
      {
        outputs.splice(index, 1);
      }
    },
  };
}

test('output management workflow keeps the detail pane empty until the user selects or creates a record', async () => {
  const store = createOutputManagementStore(createApi());

  await store.dispatch(WorkflowActionKeys.LOAD_SNAPSHOT);

  assert.equal(store.state.mode, 'empty');
  assert.equal(store.state.selectionKey, '');
  assert.equal(store.state.draft, null);
  assert.equal(store.state.viewModel.outputs.length, 1);

  store.destroy();
});

test('output management workflow creates, selects, and saves output drafts through typed actions', async () => {
  const api = createApi();
  const store = createOutputManagementStore(api);

  await store.dispatch(WorkflowActionKeys.LOAD_SNAPSHOT);
  store.dispatch(WorkflowActionKeys.START_CREATE, { type: 'print' });

  assert.equal(store.state.mode, 'create');
  assert.equal(store.state.draft.tp, 'print');

  store.dispatch(WorkflowActionKeys.PATCH_DRAFT, {
    id: 'out1',
    title: 'Output One',
    len: '24',
    en: true,
  });

  await store.dispatch(WorkflowActionKeys.SAVE_DRAFT);

  assert.equal(store.state.selectionKey, 'out1');
  assert.equal(store.state.mode, 'edit');
  assert.equal(store.state.notice, "Added 'Output One'.");
  assert.deepEqual(api.calls, [
    ['add', { outputKey: 'out1', title: 'Output One', type: 'print', length: 24, config: { en: true } }],
  ]);

  store.destroy();
});