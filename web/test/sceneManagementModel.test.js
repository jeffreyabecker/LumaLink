import test from 'node:test';
import assert from 'node:assert/strict';

import { createEffectCatalogIndex } from '../../modules/web_frontend/web/composite-parser/validation.js';
import {
  buildSceneDraftDiagnostics,
  buildSceneManagementViewModel,
  buildSceneSpecFromDraft,
  createDuplicateSceneDraft,
} from '../../modules/web_frontend/web/scenes/model.js';

test('buildSceneSpecFromDraft projects metadata, abstract controls, and ordered stages', () =>
{
  const spec = buildSceneSpecFromDraft({
    id: 'aurora-breath',
    displayName: 'Aurora Breath',
    description: 'Layered aurora motion with breathing intensity.',
    tagsText: 'aurora, ambient, ambient',
    abstractParameters: [
      {
        id: 'speed',
        displayName: 'Speed',
        type: 'Slider',
        minValue: '1',
        maxValue: '10',
        defaultValue: '5',
        unit: 'x',
        icon: 'gauge',
        builtInType: '',
        defaultChoice: '0',
        choicesText: '[]',
      },
      {
        id: 'waveform',
        displayName: 'Waveform',
        type: 'Lookup',
        minValue: '0',
        maxValue: '0',
        defaultValue: '0',
        unit: '',
        icon: '',
        builtInType: 'waveform',
        defaultChoice: '2',
        choicesText: '[]',
      },
    ],
    stages: [
      {
        effectId: 'colorloop',
        parametersText: JSON.stringify({
          scale_palette: false,
          phase_rate: { expr: 'speed * -3800 + 42000' },
        }, null, 2),
      },
      {
        effectId: 'intensity_in_time',
        parametersText: JSON.stringify({
          waveform: { ref: 'waveform' },
          background_mode: 'hold_minimum',
        }, null, 2),
      },
    ],
    curated: true,
  });

  assert.deepEqual(spec, {
    id: 'aurora-breath',
    displayName: 'Aurora Breath',
    description: 'Layered aurora motion with breathing intensity.',
    tags: ['ambient', 'aurora'],
    version: 1,
    abstractParameters: [
      {
        id: 'speed',
        displayName: 'Speed',
        type: 'Slider',
        minValue: 1,
        maxValue: 10,
        defaultValue: 5,
        unit: 'x',
        icon: 'gauge',
      },
      {
        id: 'waveform',
        displayName: 'Waveform',
        type: 'Lookup',
        builtInType: 'waveform',
        defaultChoice: 2,
      },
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
          waveform: { ref: 'waveform' },
          background_mode: 'hold_minimum',
        },
      },
    ],
  });
});

test('buildSceneDraftDiagnostics validates and resolves a generated Scene spec', () =>
{
  const effectsById = createEffectCatalogIndex([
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
        { id: 'waveform', valueType: 'enum' },
        { id: 'background_mode', valueType: 'enum' },
      ],
    },
  ]);

  const diagnostics = buildSceneDraftDiagnostics({
    id: 'aurora-breath',
    displayName: 'Aurora Breath',
    description: '',
    tagsText: 'ambient',
    abstractParameters: [
      {
        id: 'waveform',
        displayName: 'Waveform',
        type: 'Lookup',
        minValue: '0',
        maxValue: '0',
        defaultValue: '0',
        unit: '',
        icon: '',
        builtInType: 'waveform',
        defaultChoice: '1',
        choicesText: '[]',
      },
    ],
    stages: [
      {
        effectId: 'colorloop',
        parametersText: '{"scale_palette": false, "phase_rate": 1200}',
      },
      {
        effectId: 'intensity_in_time',
        parametersText: '{"waveform": {"ref": "waveform"}, "background_mode": "hold_minimum"}',
      },
    ],
    curated: false,
  }, effectsById, 33);

  assert.equal(diagnostics.buildError, '');
  assert.equal(diagnostics.validation.valid, true);
  assert.deepEqual(diagnostics.abstractValues, { waveform: 1 });
  assert.deepEqual(diagnostics.resolvedStages, [
    {
      stageIndex: 0,
      effectId: 'colorloop',
      parameters: {
        scale_palette: false,
        phase_rate: 1200,
      },
    },
    {
      stageIndex: 1,
      effectId: 'intensity_in_time',
      parameters: {
        waveform: 'triangle',
        background_mode: 'hold_minimum',
      },
    },
  ]);
});

test('createDuplicateSceneDraft and view model preserve curated and legacy metadata', () =>
{
  const duplicate = createDuplicateSceneDraft({
    id: 'aurora',
    displayName: 'Aurora',
    spec: {
      id: 'aurora',
      displayName: 'Aurora',
      description: 'Base scene',
      tags: ['ambient'],
      abstractParameters: [],
      stages: [{ stageIndex: 0, effectId: 'colorloop', parameters: {} }],
    },
  }, [
    { id: 'aurora', displayName: 'Aurora' },
    { id: 'aurora-copy', displayName: 'Aurora Copy' },
  ]);

  assert.equal(duplicate.id, 'aurora-copy-2');
  assert.equal(duplicate.displayName, 'Aurora Copy 2');
  assert.equal(duplicate.curated, false);

  const viewModel = buildSceneManagementViewModel([
    {
      id: 'aurora',
      displayName: 'Aurora',
      description: 'Primary scene',
      source: 'scene',
      spec: {
        id: 'aurora',
        displayName: 'Aurora',
        description: 'Primary scene',
        tags: ['ambient'],
        abstractParameters: [{ id: 'speed', displayName: 'Speed', type: 'Slider', minValue: 1, maxValue: 10, defaultValue: 5 }],
        stages: [{ stageIndex: 0, effectId: 'colorloop', parameters: {} }],
      },
    },
    {
      id: 'legacy-wave',
      displayName: 'Legacy Wave',
      description: 'Migrated composite',
      source: 'legacy',
      spec: {
        id: 'legacy-wave',
        displayName: 'Legacy Wave',
        description: 'Migrated composite',
        tags: [],
        abstractParameters: [],
        stages: [{ stageIndex: 0, effectId: 'colorloop', parameters: {} }],
      },
    },
  ], {
    schemaVersion: 1,
    curatedSceneIds: ['aurora'],
  });

  assert.equal(viewModel.savedCount, 2);
  assert.equal(viewModel.curatedCount, 1);
  assert.equal(viewModel.legacyCount, 1);
  assert.equal(viewModel.savedScenes[0].id, 'aurora');
  assert.equal(viewModel.savedScenes[0].curated, true);
  assert.equal(viewModel.savedScenes[1].sourceLabel, 'Legacy composite key');
});