import test from 'node:test';
import assert from 'node:assert/strict';

import { createDefaultAbstractValues, resolveCompositeSpec } from '../../modules/web_frontend/web/composite-parser/resolver.js';
import { createEffectCatalogIndex, validateCompositeSpec } from '../../modules/web_frontend/web/composite-parser/validation.js';

const effectCatalog = createEffectCatalogIndex([
  {
    id: 'colorloop',
    displayName: 'ColorLoop',
    tags: ['source'],
    parameters: [
      { id: 'scale_palette', valueType: 'boolean' },
      { id: 'phase_rate', valueType: 'integer', minValue: 0, maxValue: 65535 },
    ],
  },
  {
    id: 'intensity_in_time',
    displayName: 'Intensity In Time Overlay',
    tags: ['overlay'],
    parameters: [
      { id: 'background_mode', valueType: 'enum' },
      { id: 'phase_offset_fraction', valueType: 'integer', minValue: 0, maxValue: 65535 },
      { id: 'waveform', valueType: 'enum' },
      { id: 'cycle_rate', valueType: 'integer', minValue: 0, maxValue: 65535 },
      { id: 'maximum_level', valueType: 'integer', minValue: 0, maxValue: 65535 },
      { id: 'minimum_level', valueType: 'integer', minValue: 0, maxValue: 65535 },
    ],
  },
  {
    id: 'effects.core.colorloop',
    displayName: 'ColorLoop',
    tags: ['source'],
    parameters: [
      { id: 'scroll_rate', valueType: 'float', minValue: 0.5, maxValue: 60 },
      { id: 'scale_palette', valueType: 'boolean' },
    ],
  },
  {
    id: 'effects.core.intensity-in-time-overlay',
    displayName: 'Intensity In Time Overlay',
    tags: ['overlay'],
    parameters: [
      { id: 'cycle_rate', valueType: 'float', minValue: 0.25, maxValue: 60 },
      { id: 'waveform', valueType: 'enum' },
      { id: 'maximum_level', valueType: 'float', minValue: 0, maxValue: 1 },
      { id: 'minimum_level', valueType: 'float', minValue: 0, maxValue: 1 },
      { id: 'background_mode', valueType: 'enum' },
    ],
  },
]);

test('resolver reproduces the A4 worked example using integer parameter domains', () =>
{
  const spec = {
    id: 'temporal_rainbow_breath',
    displayName: 'Temporal Rainbow Breath Cycle',
    version: 1,
    abstractParameters: [
      { id: 'speed', displayName: 'Speed', type: 'Slider', minValue: 1, maxValue: 10, defaultValue: 5 },
      { id: 'breath_rate', displayName: 'Breath Rate', type: 'Slider', minValue: 1, maxValue: 10, defaultValue: 4 },
      { id: 'breath_depth', displayName: 'Breath Depth', type: 'Slider', minValue: 0, maxValue: 100, defaultValue: 70 },
      { id: 'waveform', displayName: 'Waveform', type: 'Lookup', builtInType: 'waveform', defaultChoice: 0 },
    ],
    stages: [
      {
        stageIndex: 0,
        effectId: 'colorloop',
        parameters: {
          scale_palette: false,
          phase_rate: { expr: 'speed * -3800 + 42000' },
        },
      },
      {
        stageIndex: 1,
        effectId: 'intensity_in_time',
        parameters: {
          background_mode: 'hold_minimum',
          phase_offset_fraction: 0,
          waveform: { ref: 'waveform' },
          cycle_rate: { expr: 'breath_rate * -3000 + 35000' },
          maximum_level: { expr: 'breath_depth * 655' },
          minimum_level: { expr: 'breath_depth * -328 + 32768' },
        },
      },
    ],
  };

  const resolved = resolveCompositeSpec(spec, {
    speed: 5,
    breath_rate: 4,
    breath_depth: 70,
    waveform: 0,
  }, { effectsById: effectCatalog, msPerTick: 33 });

  assert.deepEqual(resolved, [
    {
      stageIndex: 0,
      effectId: 'colorloop',
      parameters: {
        scale_palette: false,
        phase_rate: 23000,
      },
    },
    {
      stageIndex: 1,
      effectId: 'intensity_in_time',
      parameters: {
        background_mode: 'hold_minimum',
        phase_offset_fraction: 0,
        waveform: 'sine',
        cycle_rate: 23000,
        maximum_level: 45850,
        minimum_level: 9808,
      },
    },
  ]);
});

test('resolver preserves float domains for the live effects catalog model', () =>
{
  const spec = {
    id: 'soft-breath',
    displayName: 'Soft Breath',
    abstractParameters: [
      { id: 'speed', displayName: 'Speed', type: 'Slider', minValue: 1, maxValue: 10, defaultValue: 5 },
      { id: 'depth', displayName: 'Depth', type: 'Slider', minValue: 0, maxValue: 100, defaultValue: 70 },
      { id: 'waveform', displayName: 'Waveform', type: 'Lookup', builtInType: 'waveform', defaultChoice: 4 },
    ],
    stages: [
      {
        stageIndex: 0,
        effectId: 'effects.core.colorloop',
        parameters: {
          scroll_rate: { expr: 'max(0.5, 11 - speed)' },
          scale_palette: false,
        },
      },
      {
        stageIndex: 1,
        effectId: 'effects.core.intensity-in-time-overlay',
        parameters: {
          cycle_rate: { expr: '12 - speed' },
          waveform: { ref: 'waveform' },
          maximum_level: { expr: 'depth / 100' },
          minimum_level: { expr: 'max(0, (depth - 55) / 200)' },
          background_mode: 'black',
        },
      },
    ],
  };

  const resolved = resolveCompositeSpec(spec, {
    speed: 5,
    depth: 70,
    waveform: 4,
  }, { effectsById: effectCatalog, msPerTick: 33 });

  assert.equal(resolved[0].parameters.scroll_rate, 6);
  assert.equal(resolved[1].parameters.cycle_rate, 7);
  assert.equal(resolved[1].parameters.waveform, 'eased_breathe');
  assert.equal(resolved[1].parameters.maximum_level, 0.7);
  assert.equal(resolved[1].parameters.minimum_level, 0.075);
});

test('default abstract values are created from descriptor defaults', () =>
{
  const spec = {
    id: 'defaults',
    displayName: 'Defaults',
    abstractParameters: [
      { id: 'amount', displayName: 'Amount', type: 'Slider', minValue: 0, maxValue: 10, defaultValue: 2 },
      { id: 'enabled', displayName: 'Enabled', type: 'Toggle', defaultValue: true },
      { id: 'waveform', displayName: 'Waveform', type: 'Lookup', builtInType: 'waveform', defaultChoice: 2 },
    ],
    stages: [],
  };

  assert.deepEqual(createDefaultAbstractValues(spec), {
    amount: 2,
    enabled: true,
    waveform: 2,
  });
});

test('validation rejects lookup identifiers inside expressions', () =>
{
  const spec = {
    id: 'bad-spec',
    displayName: 'Bad Spec',
    abstractParameters: [
      { id: 'waveform', displayName: 'Waveform', type: 'Lookup', builtInType: 'waveform', defaultChoice: 0 },
    ],
    stages: [
      {
        stageIndex: 0,
        effectId: 'colorloop',
        parameters: {
          phase_rate: { expr: 'waveform + 1' },
        },
      },
    ],
  };

  const validation = validateCompositeSpec(spec, { effectsById: effectCatalog });
  assert.equal(validation.valid, false);
  assert.match(validation.issues[0].message, /Lookup parameter 'waveform' cannot be used inside expr/);
});