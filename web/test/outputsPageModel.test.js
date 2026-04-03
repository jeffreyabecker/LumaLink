import test from 'node:test';
import assert from 'node:assert/strict';

import {
  buildOutputManagementViewModel,
  buildOutputMutationPayload,
  buildOutputPayload,
  classifyCapabilityAvailability,
  createDraftForCapability,
  ensureDraftIdentity,
  getCapabilityTitle,
  getVisibleCapabilityFields,
  normalizeOutputDefinition,
  projectCapabilityFields,
} from '@modules/web_frontend/settings/outputs/model.js';

function createCapability(overrides = {})
{
  return {
    type: 'print',
    description: 'Native print output',
    configSchema: {
      type: 'object',
      required: ['id', 'tp', 'len'],
      properties: {
        id: { type: 'string', description: 'Output key' },
        tp: { type: 'string', const: 'print' },
        len: { type: 'integer', minimum: 1 },
        en: { type: 'boolean' },
      },
    },
    resourceHints: [],
    ...overrides,
  };
}

test('classifyCapabilityAvailability treats hintless capabilities as available', () => {
  const availability = classifyCapabilityAvailability(createCapability(), { resourcePools: [] });

  assert.equal(availability.status, 'available');
  assert.equal(availability.label, 'No hardware constraint');
});

test('classifyCapabilityAvailability distinguishes unsupported and unavailable resource states', () => {
  const unsupported = classifyCapabilityAvailability(
    createCapability({ type: 'clocked', resourceHints: ['spi-bus'] }),
    { resourcePools: [{ resourceType: 'gpio-pin', totalCount: 24, allocatedCount: 2, availableCount: 22 }] }
  );
  const unavailable = classifyCapabilityAvailability(
    createCapability({ type: 'onewire', resourceHints: ['gpio-pin', 'dma-channel'] }),
    {
      resourcePools: [
        { resourceType: 'gpio-pin', totalCount: 24, allocatedCount: 24, availableCount: 0 },
        { resourceType: 'dma-channel', totalCount: 8, allocatedCount: 8, availableCount: 0 },
      ],
    }
  );

  assert.equal(unsupported.status, 'unsupported');
  assert.match(unsupported.detail, /spi-bus/);
  assert.equal(unavailable.status, 'unavailable');
  assert.match(unavailable.detail, /gpio-pin/);
});

test('projectCapabilityFields preserves required flags and const projections', () => {
  const fields = projectCapabilityFields(createCapability());

  assert.deepEqual(fields.map((field) => field.key), ['id', 'tp', 'len', 'en']);
  assert.equal(fields.find((field) => field.key === 'id')?.description, 'Output key');
  assert.equal(fields.find((field) => field.key === 'tp')?.constValue, 'print');
  assert.equal(fields.find((field) => field.key === 'len')?.required, true);
  assert.equal(fields.find((field) => field.key === 'en')?.description, 'Toggle en.');
});

test('getVisibleCapabilityFields omits hidden identity and type fields', () => {
  const fields = getVisibleCapabilityFields(createCapability());

  assert.deepEqual(fields.map((field) => field.key), ['len', 'en']);
});

test('getCapabilityTitle prefers schema titles and falls back to the type label', () => {
  assert.equal(getCapabilityTitle(createCapability({ configSchema: { title: 'Console Print Output', properties: {}, required: [] } })), 'Console Print Output');
  assert.equal(getCapabilityTitle(createCapability({ type: 'onewire_rgb' })), 'Onewire Rgb');
});

test('createDraftForCapability seeds const and typed defaults', () => {
  const draft = createDraftForCapability(createCapability());

  assert.deepEqual(draft, {
    id: '',
    tp: 'print',
    len: 1,
    en: false,
  });
});

test('ensureDraftIdentity preserves existing ids and auto-generates new ids by type', () => {
  const capability = createCapability();

  assert.deepEqual(
    ensureDraftIdentity(capability, { id: 'existing-output', tp: 'print' }, []),
    { id: 'existing-output', title: 'existing-output', tp: 'print' }
  );

  assert.deepEqual(
    ensureDraftIdentity(capability, { tp: 'print', len: 8 }, [{ output: { id: 'print' } }, { output: { id: 'print-2' } }]),
    { id: 'print-3', title: 'print-3', tp: 'print', len: 8 }
  );
});

test('buildOutputPayload converts typed raw values into an output config', () => {
  const fields = projectCapabilityFields(createCapability());
  const payload = buildOutputPayload(fields, {
    id: 'main',
    tp: 'print',
    len: '24',
    en: true,
  });

  assert.deepEqual(payload, {
    id: 'main',
    tp: 'print',
    len: 24,
    en: true,
  });
});

test('normalizeOutputDefinition flattens runtime output snapshots into the page draft shape', () => {
  const normalized = normalizeOutputDefinition({
    outputKey: 'main',
    title: 'Main Strip',
    type: 'print',
    length: 24,
    config: {
      en: true,
    },
  });

  assert.deepEqual(normalized, {
    outputKey: 'main',
    id: 'main',
    title: 'Main Strip',
    type: 'print',
    tp: 'print',
    length: 24,
    len: 24,
    en: true,
  });
});

test('buildOutputMutationPayload translates page drafts into the runtime output contract', () => {
  const payload = buildOutputMutationPayload({
    id: 'main',
    title: 'Main Strip',
    tp: 'print',
    len: 24,
    en: true,
  });

  assert.deepEqual(payload, {
    outputKey: 'main',
    title: 'Main Strip',
    type: 'print',
    length: 24,
    config: {
      en: true,
    },
  });
});

test('buildOutputManagementViewModel separates configured outputs from capability availability', () => {
  const capabilitiesSnapshot = {
    capabilityVersion: 3,
    capabilities: [
      createCapability(),
      createCapability({
        type: 'onewire',
        description: 'One-wire strip',
        resourceHints: ['gpio-pin', 'pio-state-machine'],
        configSchema: {
          type: 'object',
          required: ['id', 'tp'],
          properties: {
            id: { type: 'string' },
            tp: { type: 'string', const: 'onewire' },
          },
        },
      }),
    ],
  };
  const outputsSnapshot = {
    stateVersion: 9,
    outputs: [
      { outputKey: 'console', title: 'Console Output', type: 'print', length: 16, config: { en: true } },
    ],
  };
  const hardwareSnapshot = {
    stateVersion: 5,
    resourcePools: [
      { resourceType: 'gpio-pin', totalCount: 24, allocatedCount: 24, availableCount: 0 },
      { resourceType: 'pio-state-machine', totalCount: 4, allocatedCount: 4, availableCount: 0 },
    ],
  };

  const viewModel = buildOutputManagementViewModel(outputsSnapshot, capabilitiesSnapshot, hardwareSnapshot);

  assert.equal(viewModel.configuredCount, 1);
  assert.equal(viewModel.supportedCount, 2);
  assert.equal(viewModel.outputs[0].key, 'console');
  assert.equal(viewModel.outputs[0].title, 'Console Output');
  assert.equal(viewModel.outputs[0].capabilityTitle, 'Print');
  assert.equal(viewModel.outputs[0].availability.status, 'available');
  assert.deepEqual(viewModel.capabilityCards.find((card) => card.type === 'print')?.fields.map((field) => field.key), ['len', 'en']);
  assert.equal(viewModel.capabilityCards.find((card) => card.type === 'onewire')?.availability.status, 'unavailable');
});

test('createDraftForCapability preserves an existing output title', () => {
  const draft = createDraftForCapability(createCapability(), {
    id: 'main',
    title: 'Main Strip',
    tp: 'print',
    len: 24,
    en: true,
  });

  assert.equal(draft.title, 'Main Strip');
});