import '@modules/web_frontend/composite-parser/types.js';

import { resolveLookupChoices } from '@modules/web_frontend/composite-parser/builtins.js';
import { evaluateCompositeExpression } from '@modules/web_frontend/composite-parser/expression.js';
import {
  createEffectCatalogIndex,
  isExpressionValue,
  isRefValue,
  validateCompositeSpec,
} from '@modules/web_frontend/composite-parser/validation.js';

function readDefaultValue(parameter)
{
  switch (parameter?.type)
  {
    case 'Slider':
      return Number.isFinite(parameter.defaultValue) ? Number(parameter.defaultValue) : Number(parameter.minValue ?? 0);

    case 'Toggle':
      return Boolean(parameter.defaultValue);

    case 'Select':
      if (Array.isArray(parameter.choices) && parameter.choices.length > 0)
      {
        const fallbackValue = parameter.choices[0]?.value;
        return Number.isFinite(parameter.defaultValue) ? Number(parameter.defaultValue) : Number(fallbackValue ?? 0);
      }

      return Number.isFinite(parameter.defaultValue) ? Number(parameter.defaultValue) : Number(parameter.minValue ?? 0);

    case 'Lookup':
    {
      const choices = resolveLookupChoices(parameter) ?? [];
      const defaultChoice = Number.isInteger(parameter.defaultChoice) ? parameter.defaultChoice : 0;
      return choices.length === 0 ? 0 : Math.min(Math.max(defaultChoice, 0), choices.length - 1);
    }

    default:
      return 0;
  }
}

function getNumericAbstractValue(parameter, value)
{
  switch (parameter?.type)
  {
    case 'Toggle':
      return typeof value === 'boolean' ? (value ? 1 : 0) : (Number(value) ? 1 : 0);

    case 'Slider':
    case 'Select':
      return Number(value ?? 0);

    default:
      return Number(value ?? 0);
  }
}

function clampNumber(value, descriptor)
{
  if (!Number.isFinite(value))
  {
    throw new Error('Expression resolved to a non-finite numeric value.');
  }

  let nextValue = value;
  if (Number.isFinite(descriptor?.minValue))
  {
    nextValue = Math.max(nextValue, Number(descriptor.minValue));
  }

  if (Number.isFinite(descriptor?.maxValue))
  {
    nextValue = Math.min(nextValue, Number(descriptor.maxValue));
  }

  return nextValue;
}

function coerceResolvedValue(value, descriptor)
{
  if (!descriptor)
  {
    return typeof value === 'number' ? Math.round(value) : value;
  }

  switch (descriptor.valueType)
  {
    case 'integer':
      return Math.round(clampNumber(Number(value), descriptor));

    case 'float':
      return clampNumber(Number(value), descriptor);

    case 'boolean':
      return Boolean(value);

    case 'enum':
    case 'color':
      return typeof value === 'string' ? value : String(value);

    default:
      return value;
  }
}

function buildExpressionContext(spec, abstractValues, msPerTick)
{
  const context = { ms_per_tick: Number(msPerTick) };

  for (const parameter of spec.abstractParameters ?? [])
  {
    if (parameter?.type === 'Lookup')
    {
      continue;
    }

    context[parameter.id] = getNumericAbstractValue(parameter, abstractValues[parameter.id]);
  }

  return context;
}

function resolveLookupValue(parameter, rawValue)
{
  const choices = resolveLookupChoices(parameter) ?? [];
  if (choices.length === 0)
  {
    throw new Error(`Lookup parameter '${parameter.id}' does not resolve any choices.`);
  }

  const index = Number.isInteger(rawValue) ? rawValue : Number.parseInt(String(rawValue ?? 0), 10);
  const choice = choices[Math.min(Math.max(index, 0), choices.length - 1)];
  return choice.value;
}

export function createDefaultAbstractValues(spec)
{
  const values = {};
  for (const parameter of spec?.abstractParameters ?? [])
  {
    if (typeof parameter?.id !== 'string' || parameter.id.length === 0)
    {
      continue;
    }

    values[parameter.id] = readDefaultValue(parameter);
  }

  return values;
}

export function synchronizeAbstractValues(currentValues, spec)
{
  const nextValues = {};
  for (const parameter of spec?.abstractParameters ?? [])
  {
    if (typeof parameter?.id !== 'string' || parameter.id.length === 0)
    {
      continue;
    }

    nextValues[parameter.id] = Object.prototype.hasOwnProperty.call(currentValues ?? {}, parameter.id)
      ? currentValues[parameter.id]
      : readDefaultValue(parameter);
  }

  return nextValues;
}

export function resolveCompositeSpec(spec, abstractValues, options = {})
{
  const effectsById = options.effectsById instanceof Map
    ? options.effectsById
    : createEffectCatalogIndex(options.effects ?? []);

  const validation = validateCompositeSpec(spec, { effectsById });
  if (!validation.valid)
  {
    throw new Error(validation.issues.map((issue) => `${issue.path}: ${issue.message}`).join('\n'));
  }

  const parametersById = new Map((spec.abstractParameters ?? []).map((parameter) => [parameter.id, parameter]));
  const expressionContext = buildExpressionContext(spec, abstractValues, options.msPerTick ?? 33);

  return [...(spec.stages ?? [])]
    .sort((left, right) => left.stageIndex - right.stageIndex)
    .map((stage) =>
    {
      const effect = effectsById.get(stage.effectId);
      const resolvedParameters = {};

      for (const [parameterId, parameterValue] of Object.entries(stage.parameters ?? {}))
      {
        const descriptor = effect?.parameterMap?.get(parameterId);

        if (isExpressionValue(parameterValue))
        {
          const numericValue = evaluateCompositeExpression(parameterValue.expr, expressionContext);
          resolvedParameters[parameterId] = coerceResolvedValue(numericValue, descriptor);
          continue;
        }

        if (isRefValue(parameterValue))
        {
          const parameter = parametersById.get(parameterValue.ref);
          if (!parameter)
          {
            throw new Error(`Reference '${parameterValue.ref}' could not be resolved.`);
          }

          resolvedParameters[parameterId] = coerceResolvedValue(
            resolveLookupValue(parameter, abstractValues[parameter.id]),
            descriptor
          );
          continue;
        }

        resolvedParameters[parameterId] = coerceResolvedValue(parameterValue, descriptor);
      }

      return {
        stageIndex: stage.stageIndex,
        effectId: stage.effectId,
        parameters: resolvedParameters,
      };
    });
}

export function serializeResolvedStagesForPayload(stages)
{
  return stages.map((stage) => ({
    eid: stage.effectId,
    en: true,
    prm: Object.entries(stage.parameters ?? {}).map(([id, val]) => ({ id, val })),
  }));
}