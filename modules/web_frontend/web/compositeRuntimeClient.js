import { createDefaultAbstractValues, resolveCompositeSpec, serializeResolvedStagesForPayload, synchronizeAbstractValues } from '../../composite/web/resolver.js';
import { loadCompositeSpecEntries } from '../../composite/web/store.js';
import { compositeSpecUsesDeviceConstant, createEffectCatalogIndex, normalizeTagList, validateCompositeSpec } from '../../composite/web/validation.js';

export const DefaultCompositeSegmentKey = 'main';
export const DefaultCompositeMillisecondsPerTick = 33;

function normalizeParameter(parameter)
{
  return {
    id: parameter?.id || '',
    displayName: parameter?.displayName || parameter?.id || 'Parameter',
    icon: parameter?.icon || '',
    valueType: parameter?.valueType || 'integer',
    controlType: parameter?.controlType || 'auto',
    initialValue: parameter?.initialValue,
    minValue: parameter?.minValue,
    maxValue: parameter?.maxValue,
    unit: parameter?.unit || '',
    options: Array.isArray(parameter?.options) ? parameter.options : [],
  };
}

export function normalizeCompositeRuntimeEffect(effect)
{
  const tags = normalizeTagList(effect?.tags);
  return {
    id: effect?.id || '',
    displayName: effect?.displayName || effect?.id || 'Unnamed Effect',
    sourceModule: effect?.sourceModule || 'unknown',
    description: effect?.description || '',
    tags,
    stageKind: tags.includes('overlay') ? 'filter' : 'source',
    parameters: Array.isArray(effect?.parameters) ? effect.parameters.map(normalizeParameter) : [],
  };
}

export async function loadCompositeRuntimeCatalog(api)
{
  const payload = await api.effects.catalog.get();
  const effects = Array.isArray(payload?.effects) ? payload.effects.map(normalizeCompositeRuntimeEffect) : [];
  const loadedEntries = await loadCompositeSpecEntries(api);

  return {
    effects,
    effectsById: createEffectCatalogIndex(effects),
    entries: loadedEntries.entries,
    entryIssues: loadedEntries.issues,
  };
}

export function prepareCompositeRuntimeState(spec, effectsById, options = {})
{
  const abstractValues = synchronizeAbstractValues(
    options.abstractValues ?? createDefaultAbstractValues(spec),
    spec
  );
  const validation = validateCompositeSpec(spec, { effectsById });
  const usesMillisecondsPerTick = compositeSpecUsesDeviceConstant(spec, 'ms_per_tick');

  let resolvedStages = null;
  let resolutionError = '';
  if (validation.valid)
  {
    try
    {
      resolvedStages = resolveCompositeSpec(spec, abstractValues, {
        effectsById,
        msPerTick: options.msPerTick ?? DefaultCompositeMillisecondsPerTick,
      });
    }
    catch (error)
    {
      resolutionError = error instanceof Error ? error.message : 'Unable to resolve the composite spec.';
    }
  }

  return {
    abstractValues,
    validation,
    usesMillisecondsPerTick,
    resolvedStages,
    resolutionError,
  };
}

export function createCompositeRuntimePayload({ segmentKey = DefaultCompositeSegmentKey, resolvedStages })
{
  if (!Array.isArray(resolvedStages) || resolvedStages.length === 0)
  {
    throw new Error('Resolve at least one composite stage before applying it.');
  }

  return {
    segmentKey: String(segmentKey || DefaultCompositeSegmentKey).trim() || DefaultCompositeSegmentKey,
    effectStages: serializeResolvedStagesForPayload(resolvedStages),
  };
}

export async function applyCompositeRuntimeSelection(api, { segmentKey = DefaultCompositeSegmentKey, resolvedStages })
{
  const payload = createCompositeRuntimePayload({ segmentKey, resolvedStages });

  await api.rendering.segmentState.upsert({ segmentKey: payload.segmentKey });
  await api.rendering.segmentState.renderMode.set({
    segmentKey: payload.segmentKey,
    renderMode: 'effect',
  });
  await api.rendering.segmentState.effectStages.set(payload);

  let snapshot = null;
  try
  {
    snapshot = await api.rendering.segmentState.get({ segmentKey: payload.segmentKey });
  }
  catch
  {
    snapshot = null;
  }

  return { payload, snapshot };
}