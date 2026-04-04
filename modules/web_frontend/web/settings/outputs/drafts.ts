import {
  cloneValue,
  toKebabCase,
} from '@modules/web_frontend/settings/frontendUtils';

import { projectCapabilityFields } from '@modules/web_frontend/settings/outputs/capabilities';

export function ensureDraftIdentity(capability, draft, configuredOutputs = [])
{
  const nextDraft = cloneValue(draft ?? {});

  const ensureTitle = (fallback) => {
    if (typeof nextDraft.title !== 'string' || nextDraft.title.trim().length === 0)
    {
      nextDraft.title = fallback;
    }
  };

  if (nextDraft.id)
  {
    ensureTitle(nextDraft.id);
    return nextDraft;
  }

  const baseId = toKebabCase(capability?.type || 'output') || 'output';
  const existingIds = new Set(
    (configuredOutputs ?? [])
      .map((output) => output?.output?.id ?? output?.id)
      .filter((id) => typeof id === 'string' && id.length > 0)
  );

  let candidate = baseId;
  let suffix = 1;
  while (existingIds.has(candidate))
  {
    suffix += 1;
    candidate = `${baseId}-${suffix}`;
  }

  nextDraft.id = candidate;
  ensureTitle(candidate);
  return nextDraft;
}

export function createDraftForCapability(capability, existingOutput = null)
{
  const draft = {};

  if (typeof existingOutput?.title === 'string' && existingOutput.title.trim().length > 0)
  {
    draft.title = existingOutput.title;
  }

  for (const field of projectCapabilityFields(capability))
  {
    if (existingOutput && Object.prototype.hasOwnProperty.call(existingOutput, field.key))
    {
      draft[field.key] = cloneValue(existingOutput[field.key]);
      continue;
    }

    if (field.constValue !== undefined)
    {
      draft[field.key] = cloneValue(field.constValue);
      continue;
    }

    if (field.enumValues.length > 0)
    {
      draft[field.key] = cloneValue(field.enumValues[0]);
      continue;
    }

    switch (field.type)
    {
      case 'boolean':
        draft[field.key] = false;
        break;
      case 'integer':
        draft[field.key] = Number.isFinite(field.minimum) ? field.minimum : 0;
        break;
      case 'array':
        draft[field.key] = [];
        break;
      case 'object':
        draft[field.key] = {};
        break;
      default:
        draft[field.key] = '';
        break;
    }
  }

  return draft;
}

export function parseFieldValue(field, rawValue)
{
  if (field.constValue !== undefined)
  {
    return cloneValue(field.constValue);
  }

  switch (field.type)
  {
    case 'boolean':
      return Boolean(rawValue);
    case 'integer':
      return rawValue === '' || rawValue === null || rawValue === undefined ? 0 : Number.parseInt(String(rawValue), 10);
    case 'array':
      if (Array.isArray(rawValue))
      {
        return rawValue.map((entry) => cloneValue(entry));
      }
      if (typeof rawValue !== 'string' || rawValue.trim() === '')
      {
        return [];
      }
      return JSON.parse(rawValue);
    case 'object':
      if (rawValue && typeof rawValue === 'object' && !Array.isArray(rawValue))
      {
        return cloneValue(rawValue);
      }
      if (typeof rawValue !== 'string' || rawValue.trim() === '')
      {
        return {};
      }
      return JSON.parse(rawValue);
    default:
      return rawValue ?? '';
  }
}

export function buildOutputPayload(fieldDefinitions, rawValues)
{
  const payload = {};

  for (const field of fieldDefinitions)
  {
    payload[field.key] = parseFieldValue(field, rawValues[field.key]);
  }

  return payload;
}

export function normalizeOutputDefinition(output)
{
  if (!output || typeof output !== 'object')
  {
    return null;
  }

  const config = output.config && typeof output.config === 'object' && !Array.isArray(output.config)
    ? cloneValue(output.config)
    : {};
  const outputId = String(output.outputKey ?? output.id ?? config.id ?? '').trim();
  const outputTitle = String(output.title ?? config.title ?? outputId).trim();
  const outputType = String(output.type ?? config.type ?? '').trim();
  const rawOutputLength = output.length ?? config.length;

  delete config.id;
  delete config.outputKey;
  delete config.title;
  delete config.type;
  delete config.tp;
  delete config.drv;
  delete config.length;
  delete config.len;

  const normalized = {
    ...config,
    id: outputId,
    title: outputTitle,
    type: outputType,
  };

  if (rawOutputLength !== undefined)
  {
    normalized.length = Number(rawOutputLength);
  }

  return normalized;
}

export function buildOutputMutationPayload(output)
{
  const outputKey = String(output?.id ?? '').trim();
  const outputTitle = String(output?.title ?? outputKey).trim();
  const outputType = String(output?.type ?? '').trim();
  const outputLength = Number(output?.length ?? 0);

  const config = cloneValue(output ?? {});
  delete config.id;
  delete config.title;
  delete config.type;
  delete config.length;

  const payload = {
    outputKey,
    title: outputTitle || outputKey,
    type: outputType,
    length: outputLength,
  };

  if (Object.keys(config).length > 0)
  {
    payload.config = config;
  }

  return payload;
}