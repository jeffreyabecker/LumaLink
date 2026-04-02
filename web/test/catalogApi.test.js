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

test('createApi sends query-bound delete identifiers in the URL', async () => {
  const responses = [
    {
      ok: true,
      status: 200,
      json: async () => ({
        messages: [
          {
            messageId: 'rendering.segment-definition.remove',
            transportBindings: [
              {
                transportId: 'http',
                bindingKind: 'rest.DELETE',
                addressTemplate: '/rendering/segment-definition',
                successSemantic: 'http.204',
                parameters: [
                  {
                    sourceKind: 'query',
                    sourceName: 'segmentKey',
                    payloadField: 'segmentKey',
                    required: true,
                  },
                ],
              },
            ],
          },
        ],
      }),
    },
    {
      ok: true,
      status: 204,
      json: async () => null,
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
    const result = await api.rendering.segmentDefinition.remove({ segmentKey: 'out0' });

    assert.equal(result, null);
    assert.equal(fetchCalls.length, 2);
    assert.equal(fetchCalls[1].url, '/api/rendering/segment-definition?segmentKey=out0');
    assert.equal(fetchCalls[1].options.method, 'DELETE');
    assert.equal(fetchCalls[1].options.body, JSON.stringify({ segmentKey: 'out0' }));
  }
  finally
  {
    globalThis.fetch = originalFetch;
  }
});

test('createApi surfaces structured HTTP error details from failed bindings', async () => {
  const responses = [
    {
      ok: true,
      status: 200,
      json: async () => ({
        messages: [
          {
            messageId: 'rendering.segment-state.remove',
            transportBindings: [
              {
                transportId: 'http',
                bindingKind: 'rest.DELETE',
                addressTemplate: '/rendering/segment-state',
                successSemantic: 'http.204',
                parameters: [
                  {
                    sourceKind: 'query',
                    sourceName: 'segmentKey',
                    payloadField: 'segmentKey',
                    required: true,
                  },
                ],
              },
            ],
          },
        ],
      }),
    },
    {
      ok: false,
      status: 404,
      json: async () => ({
        code: 'RENDERING_SEGMENT_STATE_NOT_FOUND',
        message: 'Requested segment state was not found',
      }),
    },
  ];

  const originalFetch = globalThis.fetch;
  globalThis.fetch = async () => {
    const nextResponse = responses.shift();
    if (!nextResponse)
    {
      throw new Error('Unexpected fetch call');
    }

    return nextResponse;
  };

  try
  {
    const api = await createApi();

    await assert.rejects(
      () => api.rendering.segmentState.remove({ segmentKey: 'seg0' }),
      (error) => {
        assert.equal(error.name, 'HttpApiError');
        assert.equal(error.status, 404);
        assert.equal(error.code, 'RENDERING_SEGMENT_STATE_NOT_FOUND');
        assert.equal(error.responseMessage, 'Requested segment state was not found');
        return true;
      }
    );
  }
  finally
  {
    globalThis.fetch = originalFetch;
  }
});