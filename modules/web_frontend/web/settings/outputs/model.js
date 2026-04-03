function toTitleCase(value)
{
  return String(value || '')
    .split(/[-_]/)
    .filter(Boolean)
    .map((segment) => segment.charAt(0).toUpperCase() + segment.slice(1))
    .join(' ');
}

function cloneValue(value)
{
  if (Array.isArray(value))
  {
    return value.map((entry) => cloneValue(entry));
  }

  if (value && typeof value === 'object')
  {
    return Object.fromEntries(Object.entries(value).map(([key, entry]) => [key, cloneValue(entry)]));
  }

  return value;
}

function firstDefined(...values)
{
  for (const value of values)
  {
    if (value !== undefined && value !== null)
    {
      return value;
    }
  }

  return undefined;
}

function toKebabCase(value)
{
  return String(value || '')
    .trim()
    .replace(/([a-z0-9])([A-Z])/g, '$1-$2')
    .replace(/[^a-zA-Z0-9]+/g, '-')
    .replace(/^-+|-+$/g, '')
    .toLowerCase();
}

function fallbackFieldDescription(label, type)
{
  if (type === 'boolean')
  {
    return `Toggle ${label.toLowerCase()}.`;
  }

  return `Configure ${label.toLowerCase()}.`;
}

export function getCapabilityTitle(capability)
{
  return capability?.title
    || capability?.configSchema?.title
    || toTitleCase(capability?.type || 'Output');
}

export function indexHardwarePools(snapshot)
{
  const pools = new Map();

  for (const pool of snapshot?.resourcePools ?? [])
  {
    if (pool?.resourceType)
    {
      pools.set(pool.resourceType, pool);
    }
  }

  return pools;
}

export function projectCapabilityFields(capability)
{
  const properties = capability?.configSchema?.properties;
  const required = new Set(Array.isArray(capability?.configSchema?.required) ? capability.configSchema.required : []);

  if (!properties || typeof properties !== 'object')
  {
    return [];
  }

  return Object.entries(properties).map(([key, schema]) => ({
    key,
    label: schema?.title || toTitleCase(key),
    type: schema?.type || 'string',
    required: required.has(key),
    description: schema?.description || fallbackFieldDescription(schema?.title || toTitleCase(key), schema?.type || 'string'),
    enumValues: Array.isArray(schema?.enum) ? schema.enum : [],
    constValue: schema?.const,
    minimum: schema?.minimum,
    maximum: schema?.maximum,
    schema,
  }));
}

export function getVisibleCapabilityFields(capability)
{
  return projectCapabilityFields(capability).filter((field) => field.key !== 'tp' && field.key !== 'id');
}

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

  if (typeof nextDraft.outputKey === 'string' && nextDraft.outputKey.length > 0)
  {
    nextDraft.id = nextDraft.outputKey;
    ensureTitle(nextDraft.id);
    return nextDraft;
  }

  const baseId = toKebabCase(capability?.type || 'output') || 'output';
  const existingIds = new Set(
    (configuredOutputs ?? [])
      .map((output) => output?.output?.id ?? output?.output?.outputKey ?? output?.id ?? output?.outputKey)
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

export function classifyCapabilityAvailability(capability, hardwareSnapshot)
{
  const resourceHints = Array.isArray(capability?.resourceHints) ? capability.resourceHints : [];
  if (resourceHints.length === 0)
  {
    return {
      status: 'available',
      tone: 'available',
      label: 'No hardware constraint',
      detail: 'This output type does not depend on a tracked hardware pool.',
      resourceHints: [],
    };
  }

  const pools = indexHardwarePools(hardwareSnapshot);
  const missing = [];
  const exhausted = [];
  const resources = [];

  for (const hint of resourceHints)
  {
    const pool = pools.get(hint) ?? null;
    resources.push({
      resourceType: hint,
      totalCount: pool?.totalCount ?? 0,
      allocatedCount: pool?.allocatedCount ?? 0,
      availableCount: pool?.availableCount ?? 0,
      individuallyAddressable: pool?.individuallyAddressable ?? false,
    });

    if (!pool || (pool.totalCount ?? 0) === 0)
    {
      missing.push(hint);
      continue;
    }

    if ((pool.availableCount ?? 0) === 0)
    {
      exhausted.push(hint);
    }
  }

  if (missing.length > 0)
  {
    return {
      status: 'unsupported',
      tone: 'warning',
      label: 'Unsupported on this device',
      detail: `Missing hardware pool${missing.length === 1 ? '' : 's'}: ${missing.join(', ')}.`,
      resourceHints: resources,
    };
  }

  if (exhausted.length > 0)
  {
    return {
      status: 'unavailable',
      tone: 'warning',
      label: 'Temporarily unavailable',
      detail: `All tracked capacity is currently allocated for: ${exhausted.join(', ')}.`,
      resourceHints: resources,
    };
  }

  return {
    status: 'available',
    tone: 'available',
    label: 'Ready to configure',
    detail: 'Required hardware pools report available capacity.',
    resourceHints: resources,
  };
}

export function findCapabilityForOutput(output, capabilities)
{
  if (!output || typeof output !== 'object')
  {
    return null;
  }

  for (const capability of capabilities ?? [])
  {
    const fields = projectCapabilityFields(capability);
    for (const field of fields)
    {
      if (field.constValue !== undefined && output[field.key] === field.constValue)
      {
        return capability;
      }
    }

    if (output.type === capability.type || output.tp === capability.type || output.drv === capability.type)
    {
      return capability;
    }
  }

  return null;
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
  const outputKey = firstDefined(output.outputKey, output.id, config.outputKey, config.id);
  const outputTitle = firstDefined(output.title, config.title);
  const outputType = firstDefined(output.type, output.tp, output.drv, config.type, config.tp, config.drv);
  const outputLength = firstDefined(output.length, output.len, config.length, config.len);

  const normalized = {
    ...config,
  };

  if (outputKey !== undefined)
  {
    normalized.outputKey = outputKey;
    normalized.id = normalized.id ?? outputKey;
  }

  if (outputTitle !== undefined)
  {
    normalized.title = outputTitle;
  }
  else if (outputKey !== undefined)
  {
    normalized.title = outputKey;
  }

  if (outputType !== undefined)
  {
    normalized.type = outputType;
    if (normalized.tp === undefined)
    {
      normalized.tp = outputType;
    }
  }

  if (outputLength !== undefined)
  {
    normalized.length = outputLength;
    if (normalized.len === undefined)
    {
      normalized.len = outputLength;
    }
  }

  return normalized;
}

export function buildOutputMutationPayload(output)
{
  const normalized = normalizeOutputDefinition(output) ?? {};
  const outputKey = String(firstDefined(output?.outputKey, output?.id, normalized.outputKey, normalized.id) ?? '').trim();
  const outputTitle = String(firstDefined(output?.title, normalized.title, outputKey) ?? '').trim();
  const outputType = String(firstDefined(output?.type, output?.tp, output?.drv, normalized.type, normalized.tp, normalized.drv) ?? '').trim();
  const outputLength = Number(firstDefined(output?.length, output?.len, normalized.length, normalized.len) ?? 0);

  const config = {
    ...cloneValue(output ?? {}),
    ...cloneValue(normalized),
  };
  delete config.id;
  delete config.outputKey;
  delete config.title;
  delete config.tp;
  delete config.type;
  delete config.drv;
  delete config.len;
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

function describeConfiguredOutput(output, capability, availability)
{
  const key = output?.outputKey || output?.id || 'unnamed-output';
  const title = String(output?.title || key);
  const type = capability?.type || output?.type || output?.tp || output?.drv || 'unknown';
  const enabled = output?.en === false ? 'Disabled' : 'Enabled';
  const capabilityTitle = getCapabilityTitle(capability ?? { type });

  return {
    key,
    title,
    capabilityTitle,
    type,
    enabled,
    availability,
    output,
    capability,
    summary: `${capabilityTitle} · ${enabled} · ${key}`,
  };
}

export function buildOutputManagementViewModel(outputsSnapshot, capabilitiesSnapshot, hardwareSnapshot)
{
  const capabilities = Array.isArray(capabilitiesSnapshot?.capabilities) ? capabilitiesSnapshot.capabilities : [];
  const configuredOutputs = Array.isArray(outputsSnapshot?.outputs)
    ? outputsSnapshot.outputs.map((output) => normalizeOutputDefinition(output)).filter(Boolean)
    : [];

  const capabilityCards = capabilities.map((capability) => ({
    type: capability.type,
    title: getCapabilityTitle(capability),
    description: capability.description || 'No descriptor summary available.',
    availability: classifyCapabilityAvailability(capability, hardwareSnapshot),
    fields: getVisibleCapabilityFields(capability),
    capability,
  }));

  const outputs = configuredOutputs.map((output) => {
    const capability = findCapabilityForOutput(output, capabilities);
    const availability = capability
      ? classifyCapabilityAvailability(capability, hardwareSnapshot)
      : {
          status: 'unknown',
          tone: 'warning',
          label: 'Descriptor unavailable',
          detail: 'The configured output no longer matches any registered output descriptor.',
          resourceHints: [],
        };

    return describeConfiguredOutput(output, capability, availability);
  });

  return {
    stateVersion: outputsSnapshot?.stateVersion ?? 0,
    capabilityVersion: capabilitiesSnapshot?.capabilityVersion ?? 0,
    hardwareStateVersion: hardwareSnapshot?.stateVersion ?? 0,
    outputs,
    capabilityCards,
    supportedCount: capabilityCards.length,
    configuredCount: outputs.length,
  };
}