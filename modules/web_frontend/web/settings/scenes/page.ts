import { createApi, type ApiClient } from '@shell/api';
import type {
  EffectCatalogEntry,
  PaletteCatalogEntry,
  ScalarValue,
} from '@shell/api/generated-client';
import { createStore } from '@shell/store';

import './components';

import {
  type SceneCardView,
  type SceneDraft,
  type SceneEditorState,
  type SceneEffectOption,
  type SceneParameterDraft,
  type SceneRuntimeControlView,
  type SceneStageDraft,
  type SceneValidationView,
} from './components';

const ScenePrefix = 'scenes/';
const LegacyScenePrefix = 'composite_effects/';
const SceneCurationKey = `${ScenePrefix}curation`;
const LegacySceneCurationKey = `${LegacyScenePrefix}curation`;

type SceneSource = 'scene' | 'legacy';
type SceneParameterType = SceneParameterDraft['type'];

export interface SceneLookupChoice {
  label: string;
  value: ScalarValue;
}

export interface SceneParameterSpec {
  id: string;
  displayName: string;
  type: SceneParameterType;
  icon?: string;
  unit?: string;
  minValue?: number;
  maxValue?: number;
  defaultValue?: ScalarValue;
  builtInType?: string;
  defaultChoice?: number;
  choices?: SceneLookupChoice[];
}

export interface SceneStageSpec {
  stageIndex: number;
  effectId: string;
  parameters: Record<string, unknown>;
}

export interface SceneSpec {
  id: string;
  displayName: string;
  description: string;
  tags: string[];
  version: number;
  abstractParameters: SceneParameterSpec[];
  stages: SceneStageSpec[];
}

export interface StoredSceneRecord {
  id: string;
  displayName: string;
  description: string;
  source: SceneSource;
  spec: SceneSpec;
}

export interface SceneCurationRecord {
  schemaVersion: number;
  curatedSceneIds: string[];
}

interface LoadedScenesSnapshot {
  scenes: StoredSceneRecord[];
  curation: SceneCurationRecord;
  legacyCount: number;
}

interface SaveSceneOptions {
  previousId?: string;
  legacyId?: string;
}

interface DiagnosticsResult {
  sceneSpecText: string;
  payloadText: string;
  validationTone: 'success' | 'warm';
  validationLabel: string;
  validationItems: SceneValidationView[];
  runtimeControls: SceneRuntimeControlView[];
  resolutionNote: string;
}

interface PageState {
  scenes: StoredSceneRecord[];
  effects: EffectCatalogEntry[];
  palettes: PaletteCatalogEntry[];
  curation: SceneCurationRecord;
  legacyCount: number;
  status: 'loading' | 'ready' | 'error';
  selectedKey: string | null;
  selectedSource: SceneSource | null;
  draft: SceneDraft | null;
  baseline: SceneDraft | null;
  draftMode: 'create' | 'edit' | null;
  error: string | null;
  notice: string | null;
}

function stringifyScalar(value: ScalarValue)
{
  if (typeof value === 'string')
  {
    return value;
  }
  if (typeof value === 'number' || typeof value === 'boolean')
  {
    return String(value);
  }
  return JSON.stringify(value);
}

function createDefaultCuration(): SceneCurationRecord
{
  return {
    schemaVersion: 1,
    curatedSceneIds: [],
  };
}

function createDefaultParameterDraft(): SceneParameterDraft
{
  return {
    id: '',
    displayName: '',
    type: 'Slider',
    icon: '',
    unit: '',
    minValue: '0',
    maxValue: '100',
    defaultValue: '50',
    builtInType: '',
    defaultChoice: '0',
    choicesText: '[]',
  };
}

function createDefaultStageDraft(effectId: string): SceneStageDraft
{
  return {
    effectId,
    parametersText: '{}',
  };
}

export function createSceneDraft(effects: EffectCatalogEntry[] = []): SceneDraft
{
  const sourceEffect = effects.find((entry) => entry.tags.includes('source'))?.id ?? effects[0]?.id ?? '';
  return {
    id: '',
    displayName: '',
    description: '',
    tagsText: '',
    curated: false,
    abstractParameters: [],
    stages: [createDefaultStageDraft(sourceEffect)],
  };
}

function cloneDraft(draft: SceneDraft): SceneDraft
{
  return {
    ...draft,
    abstractParameters: draft.abstractParameters.map((entry) => ({ ...entry })),
    stages: draft.stages.map((entry) => ({ ...entry })),
  };
}

function slugify(value: string)
{
  return value
    .trim()
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, '-')
    .replace(/^-+|-+$/g, '');
}

function suggestSceneId(displayName: string, scenes: StoredSceneRecord[], currentId = '')
{
  const base = slugify(displayName) || 'scene';
  const used = new Set(scenes.map((scene) => scene.id).filter((id) => id !== currentId));
  if (!used.has(base))
  {
    return base;
  }

  let suffix = 2;
  while (used.has(`${base}-${suffix}`))
  {
    suffix += 1;
  }
  return `${base}-${suffix}`;
}

function toCanonicalTags(text: string)
{
  return [...new Set(text
    .split(',')
    .map((entry) => entry.trim())
    .filter(Boolean)
    .map((entry) => entry.toLowerCase()))].sort((left, right) => left.localeCompare(right));
}

function parseJsonObject(text: string, label: string)
{
  try
  {
    const parsed = JSON.parse(text || '{}');
    if (typeof parsed !== 'object' || parsed === null || Array.isArray(parsed))
    {
      throw new Error();
    }
    return parsed as Record<string, unknown>;
  }
  catch
  {
    throw new Error(`${label} must be valid JSON object text.`);
  }
}

function parseChoices(text: string)
{
  try
  {
    const parsed = JSON.parse(text || '[]');
    if (!Array.isArray(parsed))
    {
      throw new Error();
    }

    return parsed.map((entry) => {
      if (typeof entry === 'object' && entry !== null && 'value' in entry)
      {
        const label = 'label' in entry && typeof entry.label === 'string'
          ? entry.label
          : 'displayName' in entry && typeof entry.displayName === 'string'
            ? entry.displayName
            : String(entry.value as ScalarValue);
        return {
          label,
          value: entry.value as ScalarValue,
        } satisfies SceneLookupChoice;
      }

      return {
        label: String(entry as ScalarValue),
        value: entry as ScalarValue,
      } satisfies SceneLookupChoice;
    });
  }
  catch
  {
    throw new Error('Choices JSON must be a valid array.');
  }
}

function parseNumber(value: string, label: string)
{
  const parsed = Number(value);
  if (!Number.isFinite(parsed))
  {
    throw new Error(`${label} must be a number.`);
  }
  return parsed;
}

function parseBoolean(value: string)
{
  const normalized = value.trim().toLowerCase();
  return normalized === 'true' || normalized === '1' || normalized === 'on';
}

const builtInLookupChoices: Record<string, SceneLookupChoice[]> = {
  waveform: [
    { label: 'Sine', value: 'sine' },
    { label: 'Triangle', value: 'triangle' },
    { label: 'Square', value: 'square' },
    { label: 'Saw', value: 'saw' },
  ],
};

function getLookupChoices(parameter: SceneParameterSpec)
{
  if (parameter.choices && parameter.choices.length > 0)
  {
    return parameter.choices;
  }

  if (parameter.builtInType && builtInLookupChoices[parameter.builtInType])
  {
    return builtInLookupChoices[parameter.builtInType];
  }

  return [] as SceneLookupChoice[];
}

function getDefaultParameterValue(parameter: SceneParameterSpec)
{
  if (parameter.type === 'Lookup')
  {
    const choices = getLookupChoices(parameter);
    const index = Math.max(0, Math.min(choices.length - 1, parameter.defaultChoice ?? 0));
    return choices[index]?.value ?? null;
  }

  if (parameter.type === 'Toggle')
  {
    return Boolean(parameter.defaultValue ?? false);
  }

  if (parameter.defaultValue !== undefined)
  {
    return parameter.defaultValue;
  }

  if (parameter.type === 'Select')
  {
    return parameter.choices?.[0]?.value ?? null;
  }

  return 0;
}

export function buildSceneSpec(draft: SceneDraft): SceneSpec
{
  const id = draft.id.trim();
  const displayName = draft.displayName.trim();
  if (id.length === 0)
  {
    throw new Error('Scene key is required.');
  }
  if (displayName.length === 0)
  {
    throw new Error('Scene name is required.');
  }

  const abstractParameters = draft.abstractParameters.map((parameter) => {
    const next: SceneParameterSpec = {
      id: parameter.id.trim(),
      displayName: parameter.displayName.trim(),
      type: parameter.type,
    };
    if (next.id.length === 0 || next.displayName.length === 0)
    {
      throw new Error('Each abstract control needs a name and key.');
    }
    if (parameter.icon.trim().length > 0)
    {
      next.icon = parameter.icon.trim();
    }
    if (parameter.unit.trim().length > 0)
    {
      next.unit = parameter.unit.trim();
    }
    if (parameter.type === 'Slider')
    {
      next.minValue = parseNumber(parameter.minValue, `${next.displayName} min`);
      next.maxValue = parseNumber(parameter.maxValue, `${next.displayName} max`);
      next.defaultValue = parseNumber(parameter.defaultValue, `${next.displayName} default`);
    }
    if (parameter.type === 'Toggle')
    {
      next.defaultValue = parseBoolean(parameter.defaultValue);
    }
    if (parameter.type === 'Select')
    {
      next.choices = parseChoices(parameter.choicesText);
      next.defaultValue = parameter.defaultValue.trim().length > 0
        ? parameter.defaultValue.trim()
        : next.choices[0]?.value ?? '';
      next.defaultChoice = Number.parseInt(parameter.defaultChoice || '0', 10) || 0;
    }
    if (parameter.type === 'Lookup')
    {
      next.defaultChoice = Number.parseInt(parameter.defaultChoice || '0', 10) || 0;
      if (parameter.builtInType.trim().length > 0)
      {
        next.builtInType = parameter.builtInType.trim();
      }
      else
      {
        next.choices = parseChoices(parameter.choicesText);
      }
    }
    return next;
  });

  const seenParameterIds = new Set<string>();
  for (const parameter of abstractParameters)
  {
    if (seenParameterIds.has(parameter.id))
    {
      throw new Error(`Duplicate abstract control id '${parameter.id}'.`);
    }
    seenParameterIds.add(parameter.id);
  }

  const stages = draft.stages.map((stage, index) => {
    const effectId = stage.effectId.trim();
    if (effectId.length === 0)
    {
      throw new Error(`Stage ${index} needs an effect.`);
    }
    return {
      stageIndex: index,
      effectId,
      parameters: parseJsonObject(stage.parametersText, `Stage ${index} parameters`),
    } satisfies SceneStageSpec;
  });

  if (stages.length === 0)
  {
    throw new Error('Add at least one stage before saving.');
  }

  return {
    id,
    displayName,
    description: draft.description.trim(),
    tags: toCanonicalTags(draft.tagsText),
    version: 1,
    abstractParameters,
    stages,
  };
}

function tokenizeExpression(expression: string)
{
  const tokens: string[] = [];
  const matcher = /\s*([A-Za-z_][A-Za-z0-9_]*|\d+(?:\.\d+)?|[-+*/(),])/gy;
  let lastIndex = 0;
  while (true)
  {
    const match = matcher.exec(expression);
    if (!match)
    {
      break;
    }
    tokens.push(match[1]);
    lastIndex = matcher.lastIndex;
  }
  if (expression.slice(lastIndex).trim().length > 0)
  {
    throw new Error(`Unsupported expression '${expression}'.`);
  }
  return tokens;
}

function evaluateExpression(expression: string, values: Record<string, ScalarValue>)
{
  const tokens = tokenizeExpression(expression);
  let index = 0;

  function peek()
  {
    return tokens[index] ?? '';
  }

  function take(expected?: string)
  {
    const token = tokens[index] ?? '';
    if (expected && token !== expected)
    {
      throw new Error(`Expected '${expected}' in expression '${expression}'.`);
    }
    index += 1;
    return token;
  }

  function parsePrimary(): number
  {
    const token = peek();
    if (token === '(')
    {
      take('(');
      const value = parseSum();
      take(')');
      return value;
    }
    if (/^\d/.test(token))
    {
      take();
      return Number(token);
    }
    if (/^[A-Za-z_]/.test(token))
    {
      const identifier = take();
      if (peek() === '(')
      {
        take('(');
        const args: number[] = [];
        if (peek() !== ')')
        {
          args.push(parseSum());
          while (peek() === ',')
          {
            take(',');
            args.push(parseSum());
          }
        }
        take(')');
        if (identifier === 'min')
        {
          return Math.min(...args);
        }
        if (identifier === 'max')
        {
          return Math.max(...args);
        }
        if (identifier === 'abs')
        {
          return Math.abs(args[0] ?? 0);
        }
        if (identifier === 'clamp')
        {
          return Math.max(args[1] ?? 0, Math.min(args[2] ?? 0, args[0] ?? 0));
        }
        throw new Error(`Unsupported function '${identifier}'.`);
      }

      const value = values[identifier];
      if (typeof value !== 'number' && typeof value !== 'boolean')
      {
        throw new Error(`Expression '${expression}' references non-numeric value '${identifier}'.`);
      }
      return typeof value === 'boolean' ? (value ? 1 : 0) : value;
    }
    throw new Error(`Unexpected token '${token}' in expression '${expression}'.`);
  }

  function parseUnary(): number
  {
    if (peek() === '-')
    {
      take('-');
      return -parseUnary();
    }
    return parsePrimary();
  }

  function parseProduct(): number
  {
    let value = parseUnary();
    while (peek() === '*' || peek() === '/')
    {
      const operator = take();
      const right = parseUnary();
      value = operator === '*' ? value * right : value / right;
    }
    return value;
  }

  function parseSum(): number
  {
    let value = parseProduct();
    while (peek() === '+' || peek() === '-')
    {
      const operator = take();
      const right = parseProduct();
      value = operator === '+' ? value + right : value - right;
    }
    return value;
  }

  const result = parseSum();
  if (index !== tokens.length)
  {
    throw new Error(`Could not resolve expression '${expression}'.`);
  }
  return Math.round(result);
}

function resolveStageValue(value: unknown, defaults: Record<string, ScalarValue>): ScalarValue | Record<string, unknown> | unknown[]
{
  if (Array.isArray(value))
  {
    return value.map((entry) => resolveStageValue(entry, defaults));
  }
  if (typeof value !== 'object' || value === null)
  {
    return value as ScalarValue;
  }
  if ('ref' in value && typeof value.ref === 'string' && Object.keys(value).length === 1)
  {
    return defaults[value.ref] ?? null;
  }
  if ('expr' in value && typeof value.expr === 'string' && Object.keys(value).length === 1)
  {
    return evaluateExpression(value.expr, defaults);
  }

  return Object.fromEntries(Object.entries(value).map(([key, entry]) => [key, resolveStageValue(entry, defaults)]));
}

export function resolveSceneSpec(scene: SceneSpec)
{
  const defaults = Object.fromEntries(scene.abstractParameters.map((parameter) => [parameter.id, getDefaultParameterValue(parameter)]));
  return {
    defaults,
    resolvedStages: scene.stages.map((stage) => ({
      stageIndex: stage.stageIndex,
      effectId: stage.effectId,
      parameters: resolveStageValue(stage.parameters, defaults),
    })),
  };
}

function toParameterDraft(parameter: SceneParameterSpec): SceneParameterDraft
{
  return {
    id: parameter.id,
    displayName: parameter.displayName,
    type: parameter.type,
    icon: parameter.icon ?? '',
    unit: parameter.unit ?? '',
    minValue: parameter.minValue !== undefined ? String(parameter.minValue) : '0',
    maxValue: parameter.maxValue !== undefined ? String(parameter.maxValue) : '100',
    defaultValue: parameter.defaultValue !== undefined ? stringifyScalar(parameter.defaultValue) : '',
    builtInType: parameter.builtInType ?? '',
    defaultChoice: parameter.defaultChoice !== undefined ? String(parameter.defaultChoice) : '0',
    choicesText: JSON.stringify(parameter.choices ?? [], null, 2),
  };
}

function toStageDraft(stage: SceneStageSpec): SceneStageDraft
{
  return {
    effectId: stage.effectId,
    parametersText: JSON.stringify(stage.parameters, null, 2),
  };
}

function createDraftFromRecord(scene: StoredSceneRecord, curated: boolean): SceneDraft
{
  return {
    id: scene.spec.id,
    displayName: scene.spec.displayName,
    description: scene.spec.description,
    tagsText: scene.spec.tags.join(', '),
    curated,
    abstractParameters: scene.spec.abstractParameters.map(toParameterDraft),
    stages: scene.spec.stages.map(toStageDraft),
  };
}

function normalizeSceneSpec(raw: unknown, fallbackId: string): SceneSpec
{
  const source = typeof raw === 'object' && raw !== null ? raw as Record<string, unknown> : {};
  const abstractParameters = Array.isArray(source.abstractParameters)
    ? source.abstractParameters.map((entry) => {
      const parameter = typeof entry === 'object' && entry !== null ? entry as Record<string, unknown> : {};
      return {
        id: typeof parameter.id === 'string' ? parameter.id : '',
        displayName: typeof parameter.displayName === 'string' ? parameter.displayName : typeof parameter.id === 'string' ? parameter.id : 'Parameter',
        type: typeof parameter.type === 'string' && ['Slider', 'Toggle', 'Select', 'Lookup'].includes(parameter.type)
          ? parameter.type as SceneParameterType
          : 'Slider',
        icon: typeof parameter.icon === 'string' ? parameter.icon : undefined,
        unit: typeof parameter.unit === 'string' ? parameter.unit : undefined,
        minValue: typeof parameter.minValue === 'number' ? parameter.minValue : undefined,
        maxValue: typeof parameter.maxValue === 'number' ? parameter.maxValue : undefined,
        defaultValue: parameter.defaultValue as ScalarValue,
        builtInType: typeof parameter.builtInType === 'string' ? parameter.builtInType : undefined,
        defaultChoice: typeof parameter.defaultChoice === 'number' ? parameter.defaultChoice : undefined,
        choices: Array.isArray(parameter.choices)
          ? parameter.choices.map((choice) => typeof choice === 'object' && choice !== null && 'value' in choice
            ? { label: typeof choice.label === 'string' ? choice.label : String((choice as { value: ScalarValue; }).value), value: (choice as { value: ScalarValue; }).value }
            : { label: String(choice as ScalarValue), value: choice as ScalarValue })
          : undefined,
      } satisfies SceneParameterSpec;
    })
    : [];

  const stages = Array.isArray(source.stages)
    ? source.stages.map((entry, index) => {
      const stage = typeof entry === 'object' && entry !== null ? entry as Record<string, unknown> : {};
      return {
        stageIndex: typeof stage.stageIndex === 'number' ? stage.stageIndex : index,
        effectId: typeof stage.effectId === 'string' ? stage.effectId : '',
        parameters: typeof stage.parameters === 'object' && stage.parameters !== null && !Array.isArray(stage.parameters)
          ? stage.parameters as Record<string, unknown>
          : {},
      } satisfies SceneStageSpec;
    }).sort((left, right) => left.stageIndex - right.stageIndex)
    : [];

  return {
    id: typeof source.id === 'string' && source.id.length > 0 ? source.id : fallbackId,
    displayName: typeof source.displayName === 'string' && source.displayName.length > 0 ? source.displayName : fallbackId,
    description: typeof source.description === 'string' ? source.description : '',
    tags: Array.isArray(source.tags) ? source.tags.filter((tag): tag is string => typeof tag === 'string') : [],
    version: typeof source.version === 'number' ? source.version : 1,
    abstractParameters,
    stages,
  };
}

export async function loadScenesFromPresets(api: Pick<ApiClient, 'getPresetKeys' | 'getPresetValue'>): Promise<LoadedScenesSnapshot>
{
  const [sceneKeysResponse, legacyKeysResponse, sceneCurationResponse, legacyCurationResponse] = await Promise.all([
    api.getPresetKeys({ startsWith: ScenePrefix }),
    api.getPresetKeys({ startsWith: LegacyScenePrefix }),
    api.getPresetValue({ presetKey: SceneCurationKey }),
    api.getPresetValue({ presetKey: LegacySceneCurationKey }),
  ]);

  const loadRecords = async (keys: string[], source: SceneSource, prefix: string) => {
    const sceneKeys = keys.filter((key) => key !== `${prefix}curation`);
    const results = await Promise.all(sceneKeys.map(async (key) => {
      const response = await api.getPresetValue({ presetKey: key });
      if (!response.found || response.value === null)
      {
        return null;
      }
      const fallbackId = key.slice(prefix.length);
      const spec = normalizeSceneSpec(JSON.parse(response.value), fallbackId);
      return {
        id: spec.id,
        displayName: spec.displayName,
        description: spec.description,
        source,
        spec,
      } satisfies StoredSceneRecord;
    }));
    return results.filter((entry): entry is StoredSceneRecord => entry !== null);
  };

  const [sceneRecords, legacyRecords] = await Promise.all([
    loadRecords(sceneKeysResponse.keys, 'scene', ScenePrefix),
    loadRecords(legacyKeysResponse.keys, 'legacy', LegacyScenePrefix),
  ]);

  const scenesById = new Map<string, StoredSceneRecord>();
  for (const record of [...sceneRecords, ...legacyRecords])
  {
    if (!scenesById.has(record.id) || record.source === 'scene')
    {
      scenesById.set(record.id, record);
    }
  }

  const curationSource = sceneCurationResponse.found && sceneCurationResponse.value
    ? sceneCurationResponse.value
    : legacyCurationResponse.found && legacyCurationResponse.value
      ? legacyCurationResponse.value
      : null;
  const curation = curationSource
    ? {
      ...createDefaultCuration(),
      ...(JSON.parse(curationSource) as SceneCurationRecord),
    }
    : createDefaultCuration();

  const scenes = [...scenesById.values()].sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id));
  return {
    scenes,
    curation,
    legacyCount: scenes.filter((scene) => scene.source === 'legacy').length,
  };
}

export async function saveSceneToPresets(api: Pick<ApiClient, 'setPresetValue' | 'removePresetValue'>, spec: SceneSpec, options: SaveSceneOptions = {})
{
  await api.setPresetValue({
    key: `${ScenePrefix}${spec.id}`,
    value: JSON.stringify(spec, null, 2),
  });

  if (options.previousId && options.previousId !== spec.id)
  {
    await api.removePresetValue({ key: `${ScenePrefix}${options.previousId}` });
  }

  const legacyId = options.legacyId ?? (options.previousId && options.previousId !== spec.id ? options.previousId : undefined);
  if (legacyId)
  {
    await api.removePresetValue({ key: `${LegacyScenePrefix}${legacyId}` });
  }
}

export async function deleteSceneFromPresets(api: Pick<ApiClient, 'removePresetValue'>, sceneId: string)
{
  await api.removePresetValue({ key: `${ScenePrefix}${sceneId}` });
  await api.removePresetValue({ key: `${LegacyScenePrefix}${sceneId}` });
}

function buildDiagnostics(draft: SceneDraft | null, effects: EffectCatalogEntry[], palettes: PaletteCatalogEntry[]): DiagnosticsResult
{
  if (!draft)
  {
    return {
      sceneSpecText: '',
      payloadText: '',
      validationTone: 'warm',
      validationLabel: 'Empty',
      validationItems: [{ tone: 'default', text: 'Select a scene or start a draft to inspect the generated payload.' }],
      runtimeControls: [],
      resolutionNote: '',
    };
  }

  try
  {
    const spec = buildSceneSpec(draft);
    const effectById = new Map(effects.map((effect) => [effect.id, effect]));
    const issues: string[] = [];
    for (const stage of spec.stages)
    {
      const effect = effectById.get(stage.effectId);
      if (!effect)
      {
        issues.push(`Stage ${stage.stageIndex} references unknown effect '${stage.effectId}'.`);
        continue;
      }
      if (stage.stageIndex === 0 && !effect.tags.includes('source'))
      {
        issues.push(`Stage 0 should use a source-tagged effect, not '${effect.displayName}'.`);
      }
      if (stage.stageIndex > 0 && effect.tags.includes('source'))
      {
        issues.push(`Stage ${stage.stageIndex} should not reuse source effect '${effect.displayName}'.`);
      }
    }

    const resolved = resolveSceneSpec(spec);
    const validationItems = issues.length > 0
      ? issues.map((issue) => ({ tone: 'warm', text: issue } satisfies SceneValidationView))
      : [{ tone: 'success', text: 'Scene spec resolves cleanly against the current effect catalog.' } satisfies SceneValidationView];
    const runtimeControls = spec.abstractParameters.map((parameter) => ({
      label: parameter.displayName,
      value: stringifyScalar(getDefaultParameterValue(parameter)),
      meta: parameter.type === 'Lookup'
        ? `Lookup${parameter.builtInType ? ` · ${parameter.builtInType}` : ''}`
        : parameter.type,
    } satisfies SceneRuntimeControlView));

    return {
      sceneSpecText: JSON.stringify(spec, null, 2),
      payloadText: JSON.stringify(resolved.resolvedStages, null, 2),
      validationTone: issues.length > 0 ? 'warm' : 'success',
      validationLabel: issues.length > 0 ? 'Needs attention' : 'Ready',
      validationItems,
      runtimeControls,
      resolutionNote: `Resolved with ${effects.length} effects and ${palettes.length} palette entries available for authoring context.`,
    };
  }
  catch (error)
  {
    return {
      sceneSpecText: '',
      payloadText: '',
      validationTone: 'warm',
      validationLabel: 'Needs attention',
      validationItems: [{ tone: 'warm', text: error instanceof Error ? error.message : String(error) }],
      runtimeControls: [],
      resolutionNote: 'Fix the draft fields above to regenerate the Scene spec preview.',
    };
  }
}

function toSceneCardViews(state: PageState): SceneCardView[]
{
  return state.scenes.map((scene) => ({
    id: scene.id,
    title: scene.displayName,
    key: `${scene.source === 'scene' ? ScenePrefix : LegacyScenePrefix}${scene.id}`,
    summary: `${scene.spec.abstractParameters.length} control${scene.spec.abstractParameters.length === 1 ? '' : 's'} · ${scene.spec.stages.length} stage${scene.spec.stages.length === 1 ? '' : 's'}`,
    sourceLabel: scene.source === 'scene' ? 'Saved' : 'Legacy key',
    sourceTone: scene.source === 'scene' ? 'default' : 'legacy',
    curated: state.curation.curatedSceneIds.includes(scene.id),
  }));
}

function toEffectOptions(effects: EffectCatalogEntry[]): SceneEffectOption[]
{
  return effects.map((effect) => ({
    id: effect.id,
    label: effect.displayName,
    hint: `${effect.tags.join(', ') || 'untagged'} · ${effect.description}`,
  }));
}

function toEditorState(state: PageState): SceneEditorState
{
  const diagnostics = buildDiagnostics(state.draft, state.effects, state.palettes);
  return {
    mode: state.draftMode ?? 'empty',
    draft: state.draft,
    effectOptions: toEffectOptions(state.effects),
    canDelete: state.draftMode === 'edit',
    canDuplicate: state.draft !== null,
    legacyNote: state.selectedSource === 'legacy' ? 'This scene was loaded from a legacy composite_effects key. Saving will migrate it to scenes/.' : '',
    validationTone: diagnostics.validationTone,
    validationLabel: diagnostics.validationLabel,
    validationItems: diagnostics.validationItems,
    runtimeControls: diagnostics.runtimeControls,
    sceneSpecText: diagnostics.sceneSpecText,
    payloadText: diagnostics.payloadText,
    resolutionNote: diagnostics.resolutionNote,
  };
}

function getErrorMessage(error: unknown)
{
  return error instanceof Error ? error.message : String(error);
}

async function mountScenesPage(root: HTMLElement)
{
  const api = await createApi();
  const listElement = root.querySelector('[data-region="scene-list"]') as HTMLElement & { setState: (state: unknown) => void; };
  const editorElement = root.querySelector('[data-region="editor-surface"]') as HTMLElement & { setState: (state: unknown) => void; };
  const createButton = root.querySelector('[data-action="start-create"]') as HTMLButtonElement;
  const refreshButton = root.querySelector('[data-action="refresh"]') as HTMLButtonElement;
  const titleNode = root.querySelector('[data-inspector="title"]') as HTMLElement;
  const subtitleNode = root.querySelector('[data-inspector="subtitle"]') as HTMLElement;
  const stateChip = root.querySelector('[data-inspector="state-chip"]') as HTMLElement;
  const savedSummary = root.querySelector('[data-summary="saved"]') as HTMLElement;
  const curatedSummary = root.querySelector('[data-summary="curated"]') as HTMLElement;
  const effectsSummary = root.querySelector('[data-summary="effects"]') as HTMLElement;
  const legacySummary = root.querySelector('[data-summary="legacy"]') as HTMLElement;
  const noticeBanner = root.querySelector('[data-banner="notice"]') as HTMLElement;
  const errorBanner = root.querySelector('[data-banner="error"]') as HTMLElement;

  const store = createStore<PageState>({
    scenes: [],
    effects: [],
    palettes: [],
    curation: createDefaultCuration(),
    legacyCount: 0,
    status: 'loading',
    selectedKey: null,
    selectedSource: null,
    draft: null,
    baseline: null,
    draftMode: null,
    error: null,
    notice: null,
  });

  async function saveCuration(curation: SceneCurationRecord)
  {
    await api.setPresetValue({
      key: SceneCurationKey,
      value: JSON.stringify(curation, null, 2),
    });
  }

  async function load(options: { preferredKey?: string | null; draftMode?: 'create' | 'edit' | null; notice?: string | null; } = {})
  {
    const current = store.get();
    store.update((state) => ({
      ...state,
      status: 'loading',
      error: null,
      notice: options.notice ?? state.notice,
    }));

    try
    {
      const [effectsResponse, palettesResponse, scenesSnapshot] = await Promise.all([
        api.getEffectCatalog(),
        api.getPaletteCatalog(),
        loadScenesFromPresets(api),
      ]);

      const preferredKey = options.preferredKey !== undefined ? options.preferredKey : current.selectedKey;
      const selected = preferredKey ? scenesSnapshot.scenes.find((scene) => scene.id === preferredKey) ?? null : null;
      const draftMode = options.draftMode !== undefined ? options.draftMode : selected ? 'edit' : null;
      const draft = draftMode === 'edit' && selected ? createDraftFromRecord(selected, scenesSnapshot.curation.curatedSceneIds.includes(selected.id)) : null;

      store.set({
        scenes: scenesSnapshot.scenes,
        effects: [...effectsResponse.effects].sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id)),
        palettes: [...palettesResponse.palettes].sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id)),
        curation: scenesSnapshot.curation,
        legacyCount: scenesSnapshot.legacyCount,
        status: 'ready',
        selectedKey: selected?.id ?? null,
        selectedSource: selected?.source ?? null,
        draft,
        baseline: draft ? cloneDraft(draft) : null,
        draftMode,
        error: null,
        notice: options.notice ?? null,
      });
    }
    catch (error)
    {
      store.update((state) => ({
        ...state,
        status: 'error',
        error: getErrorMessage(error),
        notice: null,
      }));
    }
  }

  async function saveScene()
  {
    const state = store.get();
    if (!state.draft)
    {
      return;
    }

    try
    {
      const nextId = state.draft.id.trim().length > 0 ? state.draft.id.trim() : suggestSceneId(state.draft.displayName, state.scenes, state.baseline?.id ?? '');
      const spec = buildSceneSpec({ ...state.draft, id: nextId });
      const duplicate = state.scenes.find((scene) => scene.id === spec.id && scene.id !== state.baseline?.id);
      if (duplicate)
      {
        throw new Error(`Scene key '${spec.id}' is already in use.`);
      }

      await saveSceneToPresets(api, spec, {
        previousId: state.baseline?.id,
        legacyId: state.selectedSource === 'legacy' ? state.baseline?.id ?? state.selectedKey ?? undefined : undefined,
      });

      const curatedSceneIds = state.curation.curatedSceneIds.filter((id) => id !== state.baseline?.id);
      if (state.draft.curated)
      {
        curatedSceneIds.push(spec.id);
      }
      await saveCuration({
        schemaVersion: 1,
        curatedSceneIds: [...new Set(curatedSceneIds)].sort((left, right) => left.localeCompare(right)),
      });
      await load({ preferredKey: spec.id, draftMode: 'edit', notice: `Saved ${spec.displayName}.` });
    }
    catch (error)
    {
      store.update((current) => ({
        ...current,
        error: getErrorMessage(error),
        notice: null,
      }));
    }
  }

  async function deleteScene()
  {
    const state = store.get();
    if (!state.draft || state.draftMode !== 'edit')
    {
      return;
    }

    try
    {
      await deleteSceneFromPresets(api, state.draft.id);
      const nextCuration = {
        ...state.curation,
        curatedSceneIds: state.curation.curatedSceneIds.filter((id) => id !== state.draft?.id),
      };
      await saveCuration(nextCuration);
      await load({ preferredKey: null, draftMode: null, notice: `Deleted ${state.draft.displayName || state.draft.id}.` });
    }
    catch (error)
    {
      store.update((current) => ({
        ...current,
        error: getErrorMessage(error),
        notice: null,
      }));
    }
  }

  store.subscribe((state) => {
    const editorState = toEditorState(state);
    listElement.setState({
      items: toSceneCardViews(state),
      selectedKey: state.selectedKey,
      emptyMessage: state.status === 'loading' ? 'Loading scenes…' : 'No saved scenes yet.',
    });
    editorElement.setState(editorState);
    titleNode.textContent = state.draftMode === 'create'
      ? 'New Scene'
      : state.draft?.displayName || state.draft?.id || 'Select a Scene';
    subtitleNode.textContent = state.draftMode === 'create'
      ? 'Build a new saved Scene from the library header.'
      : state.draft
        ? 'Edit the preset-backed Scene record and inspect the resolved runtime payload.'
        : 'Choose a saved record or start a new draft from the library.';
    stateChip.dataset.tone = editorState.validationTone;
    stateChip.textContent = state.draft ? editorState.validationLabel : 'Empty';
    savedSummary.textContent = String(state.scenes.length);
    curatedSummary.textContent = String(state.curation.curatedSceneIds.length);
    effectsSummary.textContent = String(state.effects.length);
    legacySummary.textContent = String(state.legacyCount);
    noticeBanner.hidden = !state.notice;
    noticeBanner.textContent = state.notice ?? '';
    errorBanner.hidden = !state.error;
    errorBanner.textContent = state.error ?? '';
    root.hidden = false;
  });

  createButton.addEventListener('click', () => {
    const draft = createSceneDraft(store.get().effects);
    store.update((state) => ({
      ...state,
      selectedKey: null,
      selectedSource: null,
      draft,
      baseline: cloneDraft(draft),
      draftMode: 'create',
      error: null,
      notice: 'Draft started.',
    }));
  });

  refreshButton.addEventListener('click', () => {
    void load({ preferredKey: store.get().selectedKey });
  });

  listElement.addEventListener('item-select', (event) => {
    const detail = (event as CustomEvent<{ key: string; }>).detail;
    const selected = store.get().scenes.find((scene) => scene.id === detail.key) ?? null;
    if (!selected)
    {
      return;
    }
    const draft = createDraftFromRecord(selected, store.get().curation.curatedSceneIds.includes(selected.id));
    store.update((state) => ({
      ...state,
      selectedKey: selected.id,
      selectedSource: selected.source,
      draft,
      baseline: cloneDraft(draft),
      draftMode: 'edit',
      error: null,
      notice: null,
    }));
  });

  editorElement.addEventListener('draft-patch', (event) => {
    const detail = (event as CustomEvent<{ key: keyof SceneDraft; value: string | boolean; }>).detail;
    store.update((state) => ({
      ...state,
      draft: state.draft ? {
        ...state.draft,
        [detail.key]: typeof detail.value === 'boolean' ? detail.value : String(detail.value),
      } : null,
      error: null,
      notice: null,
    }));
  });

  editorElement.addEventListener('parameter-add', () => {
    store.update((state) => ({
      ...state,
      draft: state.draft ? {
        ...state.draft,
        abstractParameters: [...state.draft.abstractParameters, createDefaultParameterDraft()],
      } : null,
    }));
  });

  editorElement.addEventListener('parameter-patch', (event) => {
    const detail = (event as CustomEvent<{ index: number; key: keyof SceneParameterDraft; value: string; }>).detail;
    store.update((state) => ({
      ...state,
      draft: state.draft ? {
        ...state.draft,
        abstractParameters: state.draft.abstractParameters.map((parameter, index) => index === detail.index
          ? { ...parameter, [detail.key]: detail.value }
          : parameter),
      } : null,
      error: null,
      notice: null,
    }));
  });

  editorElement.addEventListener('parameter-remove', (event) => {
    const detail = (event as CustomEvent<{ index: number; }>).detail;
    store.update((state) => ({
      ...state,
      draft: state.draft ? {
        ...state.draft,
        abstractParameters: state.draft.abstractParameters.filter((_, index) => index !== detail.index),
      } : null,
    }));
  });

  editorElement.addEventListener('stage-add', () => {
    const defaultEffect = store.get().effects.find((effect) => effect.tags.includes('source'))?.id ?? store.get().effects[0]?.id ?? '';
    store.update((state) => ({
      ...state,
      draft: state.draft ? {
        ...state.draft,
        stages: [...state.draft.stages, createDefaultStageDraft(defaultEffect)],
      } : null,
    }));
  });

  editorElement.addEventListener('stage-patch', (event) => {
    const detail = (event as CustomEvent<{ index: number; key: keyof SceneStageDraft; value: string; }>).detail;
    store.update((state) => ({
      ...state,
      draft: state.draft ? {
        ...state.draft,
        stages: state.draft.stages.map((stage, index) => index === detail.index
          ? { ...stage, [detail.key]: detail.value }
          : stage),
      } : null,
      error: null,
      notice: null,
    }));
  });

  editorElement.addEventListener('stage-remove', (event) => {
    const detail = (event as CustomEvent<{ index: number; }>).detail;
    store.update((state) => ({
      ...state,
      draft: state.draft ? {
        ...state.draft,
        stages: state.draft.stages.filter((_, index) => index !== detail.index),
      } : null,
    }));
  });

  editorElement.addEventListener('stage-move', (event) => {
    const detail = (event as CustomEvent<{ index: number; direction: number; }>).detail;
    store.update((state) => {
      if (!state.draft)
      {
        return state;
      }
      const targetIndex = detail.index + detail.direction;
      if (targetIndex < 0 || targetIndex >= state.draft.stages.length)
      {
        return state;
      }
      const stages = [...state.draft.stages];
      const [moved] = stages.splice(detail.index, 1);
      stages.splice(targetIndex, 0, moved);
      return {
        ...state,
        draft: {
          ...state.draft,
          stages,
        },
      };
    });
  });

  editorElement.addEventListener('save', () => {
    void saveScene();
  });

  editorElement.addEventListener('delete', () => {
    void deleteScene();
  });

  editorElement.addEventListener('reset', () => {
    store.update((state) => ({
      ...state,
      draft: state.baseline ? cloneDraft(state.baseline) : null,
      error: null,
      notice: null,
    }));
  });

  editorElement.addEventListener('duplicate', () => {
    store.update((state) => {
      if (!state.draft)
      {
        return state;
      }
      const draft = cloneDraft(state.draft);
      draft.id = '';
      draft.displayName = `${state.draft.displayName || 'Scene'} Copy`;
      draft.curated = false;
      return {
        ...state,
        selectedKey: null,
        selectedSource: null,
        draft,
        baseline: cloneDraft(draft),
        draftMode: 'create',
        error: null,
        notice: 'Draft duplicated.',
      };
    });
  });

  await load();
}

if (typeof document !== 'undefined')
{
  const root = document.querySelector('[data-scenes-page]') as HTMLElement | null;
  if (root)
  {
    void mountScenesPage(root);
  }
}