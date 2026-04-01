import test from 'node:test';
import assert from 'node:assert/strict';

import { createApi } from '../src/api/catalog.js';
import { catalogApiManifest } from '../src/api/catalog.api-spec.js';

test('catalog api spec exposes segment enabled toggle', () => {
  assert.deepEqual(catalogApiManifest.renderingSegmentStateEnabledSet, {
    messageId: 'rendering.segment-state.enabled.set',
    proxyPath: 'rendering.segmentState.enabled.set',
    bindingKind: 'rest.PUT',
    addressTemplate: '/rendering/segment-state/enabled',
  });
});

test('createApi returns a usable proxy without being treated as a thenable', async () => {
  const responses = [
    {
      ok: true,
      status: 200,
      json: async () => ({
        messages: [
          {
            messageId: 'rendering.outputs.get',
            transportBindings: [
              {
                transportId: 'http',
                bindingKind: 'rest.GET',
                addressTemplate: '/rendering/outputs',
                successSemantic: 'http.200',
                parameters: [],
              },
            ],
          },
        ],
      }),
    },
    {
      ok: true,
      status: 200,
      json: async () => ({ outputs: [{ id: 'out0', tp: 'print' }] }),
    },
  ];

  const fetchCalls = [];
  const originalFetch = globalThis.fetch;
  globalThis.fetch = async (url, options = {}) => {
    fetchCalls.push({ url, options });
    const nextResponse = responses.shift();
    if (!nextResponse)
    {
      throw new Error(`Unexpected fetch call for ${url}`);
    }

    return nextResponse;
  };

  try
  {
    const api = await createApi();
    const outputs = await api.rendering.outputs.get();

    assert.deepEqual(outputs, { outputs: [{ id: 'out0', tp: 'print' }] });
    assert.equal(fetchCalls.length, 2);
    assert.equal(fetchCalls[0].url, '/api/control/catalog');
    assert.equal(fetchCalls[1].url, '/api/rendering/outputs');
  }
  finally
  {
    globalThis.fetch = originalFetch;
  }
});