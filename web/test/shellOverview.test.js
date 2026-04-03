import test from 'node:test';
import assert from 'node:assert/strict';

import {
  createOverview as createShellOverview,
  deriveDiagnostics as deriveShellDiagnostics,
  readCachedGlobalLight as readCachedShellGlobalLight,
  readDiagnostics as readShellDiagnostics,
  readOverview as readShellOverview,
  writeCachedGlobalLight as writeCachedShellGlobalLight,
} from '../src/shell/overview.js';

function createStorageStub()
{
  const values = new Map();

  return {
    get length()
    {
      return values.size;
    },
    getItem(key)
    {
      return values.has(key) ? values.get(key) : null;
    },
    setItem(key, value)
    {
      values.set(key, value);
    },
    removeItem(key)
    {
      values.delete(key);
    },
    key(index)
    {
      return [...values.keys()][index] ?? null;
    },
  };
}


test('deriveShellDiagnostics reports degraded runtime state from existing runtime status reads', () => {
  const diagnostics = deriveShellDiagnostics({
    runtimeStatus: {
      degraded: true,
      degradedReasons: ['External controller is active.'],
    },
    globalLight: {
      power: 'on',
      brightness: 128,
      brightnessRange: { min: 0, max: 255 },
    },
  });

  assert.equal(diagnostics.active, true);
  assert.equal(diagnostics.tone, 'warning');
  assert.equal(diagnostics.summary, 'Runtime degraded');
  assert.match(diagnostics.detail, /External controller is active/);
  assert.deepEqual(diagnostics.sources, ['/api/system/runtime']);
});


test('createShellOverview flags partial hydration when one existing shell read fails', () => {
  const overview = createShellOverview({
    runtimeStatus: {
      lifecycleState: 'Running',
      ready: true,
      degraded: false,
      degradedReasons: [],
    },
    globalLightError: new Error('boom'),
  });

  assert.equal(overview.partial, true);
  assert.equal(overview.diagnostics.active, true);
  assert.equal(overview.diagnostics.summary, 'Global controls unavailable');
  assert.equal(overview.notifications.length, 1);
  assert.equal(overview.notifications[0].level, 'warning');
});


test('readShellOverview composes the shell view from existing runtime and global-light reads', async () => {
  const fetchCalls = [];
  const fetchImpl = async (url) => {
    fetchCalls.push(String(url));

    if (String(url).endsWith('/system/runtime'))
    {
      return {
        ok: true,
        status: 200,
        json: async () => ({
          schemaVersion: 1,
          stateVersion: 11,
          lifecycleState: 'Running',
          ready: true,
          degraded: false,
          millisecondsPerTick: 16,
          degradedReasons: [],
        })
      };
    }

    return {
      ok: true,
      status: 200,
      json: async () => ({
        schemaVersion: 1,
        stateVersion: 12,
        power: 'on',
        brightness: 64,
        brightnessRange: { min: 0, max: 255 },
      })
    };
  };

  const overview = await readShellOverview(fetchImpl);

  assert.deepEqual([...fetchCalls].sort(), ['/api/system/global-light', '/api/system/runtime']);
  assert.equal(overview.partial, false);
  assert.equal(overview.runtimeStatus.lifecycleState, 'Running');
  assert.equal(overview.globalLight.power, 'on');
  assert.equal(overview.diagnostics.active, false);
});


test('readShellOverview writes global light state into session storage after a live fetch', async () => {
  const storage = createStorageStub();
  const fetchImpl = async (url) => {
    if (String(url).endsWith('/system/runtime'))
    {
      return {
        ok: true,
        status: 200,
        json: async () => ({ lifecycleState: 'Running', ready: true, degraded: false, degradedReasons: [] })
      };
    }

    return {
      ok: true,
      status: 200,
      json: async () => ({ power: 'off', brightness: 32, brightnessRange: { min: 0, max: 255 } })
    };
  };

  await readShellOverview(fetchImpl, { storage });

  assert.deepEqual(readCachedShellGlobalLight(storage), {
    power: 'off',
    brightness: 32,
    brightnessRange: { min: 0, max: 255 },
  });
});


test('readShellOverview prefers live global light state even when session cache is populated', async () => {
  const storage = createStorageStub();
  writeCachedShellGlobalLight({
    power: 'on',
    brightness: 96,
    brightnessRange: { min: 0, max: 255 },
  }, storage);

  const fetchCalls = [];
  const fetchImpl = async (url) => {
    fetchCalls.push(String(url));

    if (String(url).endsWith('/system/runtime'))
    {
      return {
        ok: true,
        status: 200,
        json: async () => ({ lifecycleState: 'Running', ready: true, degraded: false, degradedReasons: [] })
      };
    }

    return {
      ok: true,
      status: 200,
      json: async () => ({ power: 'off', brightness: 24, brightnessRange: { min: 0, max: 255 } })
    };
  };

  const overview = await readShellOverview(fetchImpl, { storage });

  assert.deepEqual([...fetchCalls].sort(), ['/api/system/global-light', '/api/system/runtime']);
  assert.equal(overview.globalLight.power, 'off');
  assert.equal(overview.globalLight.brightness, 24);
});


test('readCachedShellGlobalLight expires stale cached snapshots', () => {
  const storage = createStorageStub();
  storage.setItem('picoled:shell:global-light:v1', JSON.stringify({
    expiresAt: 1000,
    snapshot: {
      power: 'on',
      brightness: 64,
      brightnessRange: { min: 0, max: 255 },
    },
  }));

  assert.equal(readCachedShellGlobalLight(storage, 1001), null);
  assert.equal(storage.getItem('picoled:shell:global-light:v1'), null);
});


test('readShellDiagnostics returns derived diagnostics from the existing shell reads', async () => {
  const fetchImpl = async (url) => {
    if (String(url).endsWith('/system/runtime'))
    {
      return {
        ok: false,
        status: 503,
        json: async () => ({})
      };
    }

    return {
      ok: true,
      status: 200,
      json: async () => ({
        schemaVersion: 1,
        stateVersion: 12,
        power: 'on',
        brightness: 64,
        brightnessRange: { min: 0, max: 255 },
      })
    };
  };

  const diagnostics = await readShellDiagnostics(fetchImpl);

  assert.equal(diagnostics.active, true);
  assert.equal(diagnostics.summary, 'Runtime status unavailable');
  assert.deepEqual(diagnostics.sources, ['/api/system/runtime']);
});
