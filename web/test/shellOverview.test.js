import test from 'node:test';
import assert from 'node:assert/strict';

import {
  createChromeSnapshot,
  deriveChromeDiagnostics,
} from '../src/shell/chromeSnapshot.js';
import {
  readCachedGlobalLight as readCachedShellGlobalLight,
  writeCachedGlobalLight as writeCachedShellGlobalLight,
} from '../src/shell/chromeCache.js';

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
  const diagnostics = deriveChromeDiagnostics({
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
  const overview = createChromeSnapshot({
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


test('writeCachedShellGlobalLight persists snapshots for later reads', () => {
  const storage = createStorageStub();
  writeCachedShellGlobalLight({ power: 'off', brightness: 32, brightnessRange: { min: 0, max: 255 } }, storage);

  assert.deepEqual(readCachedShellGlobalLight(storage), {
    power: 'off',
    brightness: 32,
    brightnessRange: { min: 0, max: 255 },
  });
});


test('writeCachedShellGlobalLight replaces older cached snapshots', () => {
  const storage = createStorageStub();
  writeCachedShellGlobalLight({
    power: 'on',
    brightness: 96,
    brightnessRange: { min: 0, max: 255 },
  }, storage);

  writeCachedShellGlobalLight({
    power: 'off',
    brightness: 24,
    brightnessRange: { min: 0, max: 255 },
  }, storage);

  assert.deepEqual(readCachedShellGlobalLight(storage), {
    power: 'off',
    brightness: 24,
    brightnessRange: { min: 0, max: 255 },
  });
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


test('createShellOverview carries derived diagnostics for runtime failures', () => {
  const diagnostics = createChromeSnapshot({
    runtimeError: new Error('runtime unavailable'),
    globalLight: {
      power: 'on',
      brightness: 64,
      brightnessRange: { min: 0, max: 255 },
    },
  }).diagnostics;

  assert.equal(diagnostics.active, true);
  assert.equal(diagnostics.summary, 'Runtime status unavailable');
  assert.deepEqual(diagnostics.sources, ['/api/system/runtime']);
});
