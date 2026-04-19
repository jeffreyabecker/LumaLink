import { describe, expect, it, vi } from 'vitest';

import { createApi } from './index';

describe('createApi', () => {
  it('routes relative API calls through the temporary localhost native app root', async () => {
    const fetchImpl = vi.fn(async () => new Response(JSON.stringify({
      power: true,
      brightness: 128,
      maxBrightness: 255,
      lifecycleState: 'ready',
      ready: true,
      degraded: false,
      millisecondsPerTick: 16,
      degradedReasons: [],
    }), {
      status: 200,
      headers: {
        'content-type': 'application/json',
      },
    }));

    const api = await createApi({ fetchImpl: fetchImpl as typeof fetch });

    await api.getSystemStatus();

    expect(fetchImpl).toHaveBeenCalledTimes(1);
    expect(fetchImpl).toHaveBeenCalledWith('http://localhost:6402/api/system/', {
      method: 'GET',
      headers: {
        Accept: 'application/json',
      },
    });
  });
});