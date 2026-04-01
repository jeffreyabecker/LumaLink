import '@modules/web_frontend/composite-parser/types.js';

import { resolveLookupChoices } from '@modules/web_frontend/composite-parser/builtins.js';
import {
  collectExpressionIdentifiers,
  parseCompositeExpression,
} from '@modules/web_frontend/composite-parser/expression.js';

const DeviceConstantIdentifiers = new Set(['ms_per_tick']);

function isPlainObject(value)
{
  return value !== null && typeof value === 'object' && !Array.isArray(value);
}

function normalizeTagList(tags)
{
  if (Array.isArray(tags))
  {
    return tags.map((tag) => String(tag).trim()).filter(Boolean);
  }

  if (typeof tags === 'string')
  {
    return tags.split(',').map((tag) => tag.trim()).filter(Boolean);
  }

  return [];
}

function createIssue(path, message)
{
  return { path, message };
}

function isExpressionValue(value)
{
  return isPlainObject(value) && typeof value.expr === 'string';
}

function isRefValue(value)
{
  return isPlainObject(value) && typeof value.ref === 'string';
}

function descriptorKind(effect)
{
  if (typeof effect?.stageKind === 'string' && effect.stageKind.length > 0)
  {
    return effect.stageKind;
  }

  const tags = Array.isArray(effect?.tags)
    ? effect.tags
    : normalizeTagList(effect?.tags);

  return tags.includes('overlay') ? 'filter' : 'source';
}

function validateAbstractParameter(parameter, parameterById, issues, path)
{
  if (!isPlainObject(parameter))
  {
    issues.push(createIssue(path, 'Abstract parameter must be an object.'));
    return;
  }

  if (typeof parameter.id !== 'string' || parameter.id.trim().length === 0)
  {
    issues.push(createIssue(`${path}.id`, 'Abstract parameter id is required.'));
  }
  else if (parameterById.has(parameter.id))
  {
    issues.push(createIssue(`${path}.id`, `Duplicate abstract parameter id '${parameter.id}'.`));
  }
  else
  {
    parameterById.set(parameter.id, parameter);
  }

  if (typeof parameter.displayName !== 'string' || parameter.displayName.trim().length === 0)
  {
    issues.push(createIssue(`${path}.displayName`, 'Abstract parameter displayName is required.'));
  }

  switch (parameter.type)
  {
    case 'Slider':
      if (!Number.isFinite(parameter.minValue) || !Number.isFinite(parameter.maxValue))
      {
        issues.push(createIssue(path, 'Slider parameters require numeric minValue and maxValue.'));
      }

      if (!Number.isFinite(parameter.defaultValue))
      {
        issues.push(createIssue(`${path}.defaultValue`, 'Slider parameters require a numeric defaultValue.'));
      }
      break;

    case 'Toggle':
      if (!(typeof parameter.defaultValue === 'boolean' || Number.isFinite(parameter.defaultValue)))
      {
        issues.push(createIssue(`${path}.defaultValue`, 'Toggle parameters require a boolean or numeric defaultValue.'));
      }
      break;

    case 'Select':
      if (!Number.isFinite(parameter.defaultValue))
      {
        issues.push(createIssue(`${path}.defaultValue`, 'Select parameters require a numeric defaultValue.'));
      }

      if (Array.isArray(parameter.choices))
      {
        parameter.choices.forEach((choice, choiceIndex) =>
        {
          if (!isPlainObject(choice) || !Number.isFinite(choice.value))
          {
            issues.push(createIssue(`${path}.choices[${choiceIndex}]`, 'Select choices must provide numeric values.'));
          }
        });
      }
      else if (!Number.isFinite(parameter.minValue) || !Number.isFinite(parameter.maxValue))
      {
        issues.push(createIssue(path, 'Select parameters require choices or a numeric minValue/maxValue range.'));
      }
      break;

    case 'Lookup':
    {
      const hasChoices = Array.isArray(parameter.choices);
      const hasBuiltInType = typeof parameter.builtInType === 'string' && parameter.builtInType.trim().length > 0;
      if ((hasChoices ? 1 : 0) + (hasBuiltInType ? 1 : 0) !== 1)
      {
        issues.push(createIssue(path, 'Lookup parameters must define exactly one of choices or builtInType.'));
      }

      const choices = resolveLookupChoices(parameter);
      if (!Array.isArray(choices) || choices.length === 0)
      {
        issues.push(createIssue(path, 'Lookup parameters must resolve at least one choice.'));
        break;
      }

      const defaultChoice = Number.isInteger(parameter.defaultChoice) ? parameter.defaultChoice : 0;
      if (defaultChoice < 0 || defaultChoice >= choices.length)
      {
        issues.push(createIssue(`${path}.defaultChoice`, 'Lookup defaultChoice must reference a valid choice index.'));
      }
      break;
    }

    default:
      issues.push(createIssue(`${path}.type`, `Unsupported abstract parameter type '${String(parameter.type)}'.`));
      break;
  }
}

function validateStageParameters(stage, path, parameterById, effect, issues)
{
  if (!isPlainObject(stage.parameters))
  {
    issues.push(createIssue(`${path}.parameters`, 'Stage parameters must be an object.'));
    return;
  }

  const effectParameters = effect?.parameterMap ?? new Map();

  for (const [parameterId, parameterValue] of Object.entries(stage.parameters))
  {
    if (effect && !effectParameters.has(parameterId))
    {
      issues.push(createIssue(`${path}.parameters.${parameterId}`, `Unknown parameter '${parameterId}' for effect '${stage.effectId}'.`));
    }

    if (isExpressionValue(parameterValue))
    {
      try
      {
        const identifiers = collectExpressionIdentifiers(parseCompositeExpression(parameterValue.expr));
        for (const identifier of identifiers)
        {
          if (DeviceConstantIdentifiers.has(identifier))
          {
            continue;
          }

          if (!parameterById.has(identifier))
          {
            issues.push(createIssue(`${path}.parameters.${parameterId}`, `Expression references unknown abstract parameter '${identifier}'.`));
            continue;
          }

          if (parameterById.get(identifier)?.type === 'Lookup')
          {
            issues.push(createIssue(`${path}.parameters.${parameterId}`, `Lookup parameter '${identifier}' cannot be used inside expr; use { ref: '${identifier}' } instead.`));
          }
        }
      }
      catch (error)
      {
        issues.push(createIssue(`${path}.parameters.${parameterId}`, error instanceof Error ? error.message : 'Invalid expression.'));
      }

      continue;
    }

    if (isRefValue(parameterValue))
    {
      const referencedParameter = parameterById.get(parameterValue.ref);
      if (!referencedParameter)
      {
        issues.push(createIssue(`${path}.parameters.${parameterId}`, `Reference targets unknown abstract parameter '${parameterValue.ref}'.`));
      }
      else if (referencedParameter.type !== 'Lookup')
      {
        issues.push(createIssue(`${path}.parameters.${parameterId}`, `Reference '${parameterValue.ref}' must target a Lookup abstract parameter.`));
      }

      continue;
    }

    if (isPlainObject(parameterValue))
    {
      issues.push(createIssue(`${path}.parameters.${parameterId}`, 'Stage parameter objects must be either { expr } or { ref }.'));
    }
  }
}

export function createEffectCatalogIndex(effects)
{
  const effectsById = new Map();

  for (const effect of effects ?? [])
  {
    if (typeof effect?.id !== 'string' || effect.id.length === 0)
    {
      continue;
    }

    const tags = normalizeTagList(effect.tags);
    const parameterMap = new Map();
    for (const parameter of effect.parameters ?? [])
    {
      if (typeof parameter?.id === 'string' && parameter.id.length > 0)
      {
        parameterMap.set(parameter.id, parameter);
      }
    }

    effectsById.set(effect.id, {
      ...effect,
      tags,
      tagsSet: new Set(tags),
      stageKind: descriptorKind(effect),
      parameterMap,
    });
  }

  return effectsById;
}

export function validateCompositeSpec(spec, options = {})
{
  const issues = [];
  const effectsById = options.effectsById instanceof Map ? options.effectsById : new Map();
  const parameterById = new Map();

  if (!isPlainObject(spec))
  {
    return {
      valid: false,
      issues: [createIssue('spec', 'Composite spec must be an object.')],
    };
  }

  if (typeof spec.id !== 'string' || spec.id.trim().length === 0)
  {
    issues.push(createIssue('id', 'Composite spec id is required.'));
  }

  if (typeof spec.displayName !== 'string' || spec.displayName.trim().length === 0)
  {
    issues.push(createIssue('displayName', 'Composite spec displayName is required.'));
  }

  if (!Array.isArray(spec.abstractParameters))
  {
    issues.push(createIssue('abstractParameters', 'Composite spec abstractParameters must be an array.'));
  }
  else
  {
    spec.abstractParameters.forEach((parameter, index) =>
    {
      validateAbstractParameter(parameter, parameterById, issues, `abstractParameters[${index}]`);
    });
  }

  const seenStageIndexes = new Set();
  if (!Array.isArray(spec.stages))
  {
    issues.push(createIssue('stages', 'Composite spec stages must be an array.'));
  }
  else
  {
    spec.stages.forEach((stage, index) =>
    {
      const path = `stages[${index}]`;
      if (!isPlainObject(stage))
      {
        issues.push(createIssue(path, 'Stage must be an object.'));
        return;
      }

      if (!Number.isInteger(stage.stageIndex) || stage.stageIndex < 0)
      {
        issues.push(createIssue(`${path}.stageIndex`, 'Stage index must be a non-negative integer.'));
      }
      else if (seenStageIndexes.has(stage.stageIndex))
      {
        issues.push(createIssue(`${path}.stageIndex`, `Duplicate stageIndex '${stage.stageIndex}'.`));
      }
      else
      {
        seenStageIndexes.add(stage.stageIndex);
      }

      if (typeof stage.effectId !== 'string' || stage.effectId.trim().length === 0)
      {
        issues.push(createIssue(`${path}.effectId`, 'Stage effectId is required.'));
      }

      const effect = effectsById.get(stage.effectId);
      if (effectsById.size > 0)
      {
        if (!effect)
        {
          issues.push(createIssue(`${path}.effectId`, `Unknown effect id '${stage.effectId}'.`));
        }
        else if (stage.stageIndex === 0 && effect.stageKind !== 'source')
        {
          issues.push(createIssue(`${path}.effectId`, `Stage 0 must use a source-stage effect id, but '${stage.effectId}' is tagged as ${effect.stageKind}.`));
        }
        else if (stage.stageIndex > 0 && effect.stageKind !== 'filter')
        {
          issues.push(createIssue(`${path}.effectId`, `Stage ${stage.stageIndex} must use a filter-stage effect id, but '${stage.effectId}' is tagged as ${effect.stageKind}.`));
        }
      }

      validateStageParameters(stage, path, parameterById, effect, issues);
    });

    const expectedIndexes = [...seenStageIndexes].sort((left, right) => left - right);
    expectedIndexes.forEach((stageIndex, index) =>
    {
      if (stageIndex !== index)
      {
        issues.push(createIssue('stages', 'Stage indexes must form a contiguous zero-based sequence.'));
      }
    });
  }

  return {
    valid: issues.length === 0,
    issues,
  };
}

export function compositeSpecUsesDeviceConstant(spec, identifier)
{
  if (!Array.isArray(spec?.stages))
  {
    return false;
  }

  for (const stage of spec.stages)
  {
    if (!isPlainObject(stage?.parameters))
    {
      continue;
    }

    for (const parameterValue of Object.values(stage.parameters))
    {
      if (!isExpressionValue(parameterValue))
      {
        continue;
      }

      try
      {
        if (collectExpressionIdentifiers(parseCompositeExpression(parameterValue.expr)).has(identifier))
        {
          return true;
        }
      }
      catch
      {
        return false;
      }
    }
  }

  return false;
}

export { isExpressionValue, isRefValue, normalizeTagList };