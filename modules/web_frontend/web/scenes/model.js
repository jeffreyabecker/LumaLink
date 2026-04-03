import {
  createDefaultAbstractValues,
  resolveCompositeSpec,
} from '@modules/web_frontend/composite-parser/resolver.js';
import {
  compositeSpecUsesDeviceConstant,
  normalizeTagList,
  validateCompositeSpec,
} from '@modules/web_frontend/composite-parser/validation.js';

function slugify(value)
{
  return String(value || '')
    .trim()
    .replace(/([a-z0-9])([A-Z])/g, '$1-$2')
    .replace(/[^a-zA-Z0-9]+/g, '-')
    .replace(/^-+|-+$/g, '')
    .toLowerCase();
}

function uniqueSortedStrings(values = [])
{
  return [...new Set((values || []).map((value) => String(value || '').trim()).filter(Boolean))]
    .sort((left, right) => left.localeCompare(right));
}

function nextUniqueId(baseId, existingIds)
{
  const ids = new Set(existingIds.map((value) => String(value || '').trim()).filter(Boolean));
  const normalizedBase = slugify(baseId) || 'scene';
  if (!ids.has(normalizedBase))
  {
    return normalizedBase;
  }

  let suffix = 2;
  while (ids.has(`${normalizedBase}-${suffix}`))
  {
    suffix += 1;
  }

  return `${normalizedBase}-${suffix}`;
}

function nextDuplicateDisplayName(baseName, existingNames)
{
  const names = new Set(existingNames.map((value) => String(value || '').trim()).filter(Boolean));
  const normalizedBase = String(baseName || '').trim() || 'Scene Copy';
  if (!names.has(normalizedBase))
  {
    return normalizedBase;
  }

  let suffix = 2;
  while (names.has(`${normalizedBase} ${suffix}`))
  {
    suffix += 1;
  }

  return `${normalizedBase} ${suffix}`;
}

function prettyJson(value)
{
  return JSON.stringify(value ?? {}, null, 2);
}

function parseFiniteNumber(value, label, required = true)
{
  const source = String(value ?? '').trim();
  if (!source)
  {
    if (required)
    {
      throw new Error(`${label} is required.`);
    }

    return undefined;
  }

  const numericValue = Number(source);
  if (!Number.isFinite(numericValue))
  {
    throw new Error(`${label} must be numeric.`);
  }

  return numericValue;
}

function parseInteger(value, label, required = true)
{
  const numericValue = parseFiniteNumber(value, label, required);
  if (numericValue === undefined)
  {
    return undefined;
  }

  if (!Number.isInteger(numericValue))
  {
    throw new Error(`${label} must be an integer.`);
  }

  return numericValue;
}

function parseBooleanLike(value, label)
{
  const source = String(value ?? '').trim().toLowerCase();
  if (source === 'true' || source === '1')
  {
    return true;
  }

  if (source === 'false' || source === '0')
  {
    return false;
  }

  throw new Error(`${label} must be true or false.`);
}

function parseJsonArray(text, label)
{
  const source = String(text || '').trim();
  if (!source)
  {
    return [];
  }

  let parsed;
  try
  {
    parsed = JSON.parse(source);
  }
  catch (error)
  {
    throw new Error(`${label} must be valid JSON: ${error instanceof Error ? error.message : 'unknown parse error'}`);
  }

  if (!Array.isArray(parsed))
  {
    throw new Error(`${label} must be a JSON array.`);
  }

  return parsed;
}

function parseJsonObject(text, label)
{
  const source = String(text || '').trim();
  if (!source)
  {
    return {};
  }

  let parsed;
  try
  {
    parsed = JSON.parse(source);
  }
  catch (error)
  {
    throw new Error(`${label} must be valid JSON: ${error instanceof Error ? error.message : 'unknown parse error'}`);
  }

  if (!parsed || typeof parsed !== 'object' || Array.isArray(parsed))
  {
    throw new Error(`${label} must be a JSON object.`);
  }

  return parsed;
}

function summarizeScene(spec)
{
  const stageCount = Array.isArray(spec?.stages) ? spec.stages.length : 0;
  const parameterCount = Array.isArray(spec?.abstractParameters) ? spec.abstractParameters.length : 0;
  return `${stageCount} stage${stageCount === 1 ? '' : 's'} • ${parameterCount} control${parameterCount === 1 ? '' : 's'}`;
}

function buildAbstractParameterSummary(parameter)
{
  switch (parameter.type)
  {
    case 'Slider':
      return `Slider • ${parameter.minValue}..${parameter.maxValue} • default ${parameter.defaultValue}${parameter.unit ? ` ${parameter.unit}` : ''}`;

    case 'Toggle':
      return `Toggle • default ${parameter.defaultValue ? 'on' : 'off'}`;

    case 'Select':
      if (Array.isArray(parameter.choices) && parameter.choices.length > 0)
      {
        return `Select • ${parameter.choices.length} choices • default ${parameter.defaultValue}`;
      }

      return `Select • ${parameter.minValue}..${parameter.maxValue} • default ${parameter.defaultValue}`;

    case 'Lookup':
      return parameter.builtInType
        ? `Lookup • built-in '${parameter.builtInType}'`
        : `Lookup • ${Array.isArray(parameter.choices) ? parameter.choices.length : 0} explicit choices`;

    default:
      return parameter.type;
  }
}

function projectScene(record, curatedSceneIds)
{
  const spec = record.spec || createBlankSceneSpec();
  return {
    entryId: `saved:${record.id}`,
    kind: 'saved',
    id: record.id,
    displayName: record.displayName,
    description: record.description,
    curated: curatedSceneIds.has(record.id),
    stageCount: Array.isArray(spec.stages) ? spec.stages.length : 0,
    parameterCount: Array.isArray(spec.abstractParameters) ? spec.abstractParameters.length : 0,
    summary: summarizeScene(spec),
    tags: normalizeTagList(spec.tags),
    source: record.source || 'scene',
    sourceLabel: record.source === 'legacy' ? 'Legacy composite key' : 'Scene preset',
    spec,
  };
}

function buildParameterDraftFromDescriptor(parameter = {})
{
  return {
    id: String(parameter.id || '').trim(),
    displayName: String(parameter.displayName || '').trim(),
    type: String(parameter.type || 'Slider').trim() || 'Slider',
    minValue: parameter.minValue === undefined ? '0' : String(parameter.minValue),
    maxValue: parameter.maxValue === undefined ? '100' : String(parameter.maxValue),
    defaultValue: parameter.defaultValue === undefined ? '0' : String(parameter.defaultValue),
    unit: String(parameter.unit || '').trim(),
    icon: String(parameter.icon || '').trim(),
    builtInType: String(parameter.builtInType || '').trim(),
    defaultChoice: parameter.defaultChoice === undefined ? '0' : String(parameter.defaultChoice),
    choicesText: prettyJson(Array.isArray(parameter.choices) ? parameter.choices : []),
  };
}

function buildStageDraftFromDescriptor(stage = {})
{
  return {
    effectId: String(stage.effectId || '').trim(),
    parametersText: prettyJson(stage.parameters || {}),
  };
}

export function createBlankSceneSpec()
{
  return {
    id: '',
    displayName: 'Untitled Scene',
    description: '',
    tags: [],
    version: 1,
    abstractParameters: [],
    stages: [],
  };
}

export function createAbstractParameterDraft(seed = {})
{
  return {
    id: String(seed.id || '').trim(),
    displayName: String(seed.displayName || '').trim(),
    type: String(seed.type || 'Slider').trim() || 'Slider',
    minValue: seed.minValue === undefined ? '0' : String(seed.minValue),
    maxValue: seed.maxValue === undefined ? '100' : String(seed.maxValue),
    defaultValue: seed.defaultValue === undefined ? (String(seed.type || 'Slider') === 'Toggle' ? 'false' : '0') : String(seed.defaultValue),
    unit: String(seed.unit || '').trim(),
    icon: String(seed.icon || '').trim(),
    builtInType: String(seed.builtInType || '').trim(),
    defaultChoice: seed.defaultChoice === undefined ? '0' : String(seed.defaultChoice),
    choicesText: typeof seed.choicesText === 'string'
      ? seed.choicesText
      : prettyJson(Array.isArray(seed.choices) ? seed.choices : []),
  };
}

export function createStageDraft(seed = {})
{
  return {
    effectId: String(seed.effectId || '').trim(),
    parametersText: typeof seed.parametersText === 'string' ? seed.parametersText : prettyJson(seed.parameters || {}),
  };
}

export function createSceneDraft(seed = {})
{
  const stages = Array.isArray(seed.stages) && seed.stages.length > 0
    ? [...seed.stages].sort((left, right) => (left.stageIndex ?? 0) - (right.stageIndex ?? 0)).map((stage) => buildStageDraftFromDescriptor(stage))
    : [createStageDraft()];

  return {
    id: String(seed.id || '').trim(),
    displayName: String(seed.displayName || '').trim(),
    description: String(seed.description || '').trim(),
    tagsText: Array.isArray(seed.tags)
      ? normalizeTagList(seed.tags).join(', ')
      : String(seed.tagsText || seed.tags || '').trim(),
    curated: Boolean(seed.curated),
    abstractParameters: Array.isArray(seed.abstractParameters)
      ? seed.abstractParameters.map((parameter) => buildParameterDraftFromDescriptor(parameter))
      : [],
    stages,
  };
}

export function createSceneDraftFromEntry(entry)
{
  return createSceneDraft({
    ...entry?.spec,
    curated: Boolean(entry?.curated),
  });
}

export function createDuplicateSceneDraft(entry, existingEntries = [])
{
  const existingIds = existingEntries.map((candidate) => candidate?.id || '');
  const existingNames = existingEntries.map((candidate) => candidate?.displayName || '');
  const duplicateName = nextDuplicateDisplayName(`${entry?.displayName || entry?.id || 'Scene'} Copy`, existingNames);
  const duplicateId = nextUniqueId(`${entry?.id || entry?.displayName || 'scene'}-copy`, existingIds);

  return createSceneDraft({
    ...(entry?.spec || createBlankSceneSpec()),
    id: duplicateId,
    displayName: duplicateName,
    curated: false,
  });
}

export function buildSceneSpecFromDraft(draft)
{
  if (!draft || typeof draft !== 'object')
  {
    throw new Error('Scene draft is missing.');
  }

  const id = String(draft.id || '').trim();
  const displayName = String(draft.displayName || '').trim();
  if (!id)
  {
    throw new Error('Scene key is required.');
  }

  if (!displayName)
  {
    throw new Error('Scene name is required.');
  }

  const abstractParameters = (draft.abstractParameters || []).map((parameter, index) => {
    const parameterId = String(parameter?.id || '').trim();
    const parameterName = String(parameter?.displayName || '').trim();
    const type = String(parameter?.type || '').trim();
    const labelBase = parameterName || parameterId || `Control ${index + 1}`;

    if (!parameterId)
    {
      throw new Error(`${labelBase}: control key is required.`);
    }

    if (!parameterName)
    {
      throw new Error(`${labelBase}: control name is required.`);
    }

    const descriptor = {
      id: parameterId,
      displayName: parameterName,
      type,
    };

    const unit = String(parameter?.unit || '').trim();
    const icon = String(parameter?.icon || '').trim();
    if (unit)
    {
      descriptor.unit = unit;
    }

    if (icon)
    {
      descriptor.icon = icon;
    }

    switch (type)
    {
      case 'Slider':
        descriptor.minValue = parseFiniteNumber(parameter?.minValue, `${labelBase}: minValue`);
        descriptor.maxValue = parseFiniteNumber(parameter?.maxValue, `${labelBase}: maxValue`);
        descriptor.defaultValue = parseFiniteNumber(parameter?.defaultValue, `${labelBase}: defaultValue`);
        break;

      case 'Toggle':
        descriptor.defaultValue = parseBooleanLike(parameter?.defaultValue, `${labelBase}: defaultValue`);
        break;

      case 'Select':
      {
        const choices = parseJsonArray(parameter?.choicesText, `${labelBase}: choices JSON`);
        descriptor.defaultValue = parseFiniteNumber(parameter?.defaultValue, `${labelBase}: defaultValue`);
        if (choices.length > 0)
        {
          descriptor.choices = choices;
        }
        else
        {
          descriptor.minValue = parseFiniteNumber(parameter?.minValue, `${labelBase}: minValue`);
          descriptor.maxValue = parseFiniteNumber(parameter?.maxValue, `${labelBase}: maxValue`);
        }
        break;
      }

      case 'Lookup':
      {
        const choices = parseJsonArray(parameter?.choicesText, `${labelBase}: choices JSON`);
        const builtInType = String(parameter?.builtInType || '').trim();
        if (builtInType && choices.length > 0)
        {
          throw new Error(`${labelBase}: provide either built-in choices or explicit choices, not both.`);
        }

        if (builtInType)
        {
          descriptor.builtInType = builtInType;
        }
        else if (choices.length > 0)
        {
          descriptor.choices = choices;
        }
        else
        {
          throw new Error(`${labelBase}: lookup controls require a built-in type or explicit choices.`);
        }

        descriptor.defaultChoice = parseInteger(parameter?.defaultChoice, `${labelBase}: defaultChoice`, false) ?? 0;
        break;
      }

      default:
        throw new Error(`${labelBase}: unsupported control type '${type || 'unknown'}'.`);
    }

    return descriptor;
  });

  const stages = (draft.stages || []).map((stage, index) => {
    const effectId = String(stage?.effectId || '').trim();
    if (!effectId)
    {
      throw new Error(`Stage ${index}: effect id is required.`);
    }

    return {
      stageIndex: index,
      effectId,
      parameters: parseJsonObject(stage?.parametersText, `Stage ${index}: parameters JSON`),
    };
  });

  return {
    id,
    displayName,
    description: String(draft.description || '').trim(),
    tags: uniqueSortedStrings(normalizeTagList(draft.tagsText)),
    version: 1,
    abstractParameters,
    stages,
  };
}

export function buildSceneManagementViewModel(savedScenes = [], curation = {})
{
  const curatedSceneIds = new Set(uniqueSortedStrings(curation?.curatedSceneIds));

  const savedSceneEntries = (savedScenes || [])
    .map((record) => projectScene(record, curatedSceneIds))
    .sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id));

  return {
    savedScenes: savedSceneEntries,
    savedCount: savedSceneEntries.length,
    curatedCount: savedSceneEntries.filter((entry) => entry.curated).length,
    legacyCount: savedSceneEntries.filter((entry) => entry.source === 'legacy').length,
  };
}

export function summarizeAbstractParameter(parameter)
{
  return buildAbstractParameterSummary(parameter);
}

export function buildSceneDraftDiagnostics(draft, effectsById, msPerTick = 33)
{
  const diagnostics = {
    spec: null,
    buildError: '',
    validation: { valid: false, issues: [] },
    abstractValues: {},
    resolvedStages: null,
    resolutionError: '',
    usesMillisecondsPerTick: false,
  };

  try
  {
    diagnostics.spec = buildSceneSpecFromDraft(draft);
    diagnostics.validation = validateCompositeSpec(diagnostics.spec, { effectsById });
    diagnostics.abstractValues = createDefaultAbstractValues(diagnostics.spec);
    diagnostics.usesMillisecondsPerTick = compositeSpecUsesDeviceConstant(diagnostics.spec, 'ms_per_tick');

    if (diagnostics.validation.valid)
    {
      diagnostics.resolvedStages = resolveCompositeSpec(diagnostics.spec, diagnostics.abstractValues, {
        effectsById,
        msPerTick,
      });
    }
  }
  catch (error)
  {
    diagnostics.buildError = error instanceof Error ? error.message : 'Unable to build the Scene spec.';
    return diagnostics;
  }

  return diagnostics;
}