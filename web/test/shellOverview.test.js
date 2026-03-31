import test from 'node:test';
import assert from 'node:assert/strict';

import { createShellOverview, deriveShellDiagnostics, readShellDiagnostics, readShellOverview } from '../src/shellOverview.js';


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
  assert.deepEqual(diagnostics.sources, ['system.runtime.status.get']);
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

    if (String(url).endsWith('/system/runtime/status'))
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

  assert.deepEqual(fetchCalls, ['/api/system/runtime/status', '/api/system/global-light']);
  assert.equal(overview.partial, false);
  assert.equal(overview.runtimeStatus.lifecycleState, 'Running');
  assert.equal(overview.globalLight.power, 'on');
  assert.equal(overview.diagnostics.active, false);
});


test('readShellDiagnostics returns derived diagnostics from the existing shell reads', async () => {
  const fetchImpl = async (url) => {
    if (String(url).endsWith('/system/runtime/status'))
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
  assert.deepEqual(diagnostics.sources, ['system.runtime.status.get']);
});
