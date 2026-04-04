import {
  fallbackFieldDescription,
  toTitleCase,
} from '@modules/web_frontend/settings/frontendUtils';

const CanonicalOutputFieldKeyBySchemaKey = Object.freeze({
  outputKey: 'id',
  tp: 'type',
  drv: 'type',
  len: 'length',
});

function toCanonicalOutputFieldKey(key)
{
  const normalizedKey = String(key || '').trim();
  return CanonicalOutputFieldKeyBySchemaKey[normalizedKey] ?? normalizedKey;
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

  const fieldMap = new Map();

  for (const [sourceKey, schema] of Object.entries(properties))
  {
    const key = toCanonicalOutputFieldKey(sourceKey);
    const projectedField = {
      key,
      label: schema?.title || toTitleCase(key),
      type: schema?.type || 'string',
      required: required.has(sourceKey),
      description: schema?.description || fallbackFieldDescription(schema?.title || toTitleCase(key), schema?.type || 'string'),
      enumValues: Array.isArray(schema?.enum) ? schema.enum : [],
      constValue: schema?.const,
      minimum: schema?.minimum,
      maximum: schema?.maximum,
      schema,
    };

    if (!fieldMap.has(key))
    {
      fieldMap.set(key, projectedField);
      continue;
    }

    const existingField = fieldMap.get(key);
    fieldMap.set(key, {
      ...existingField,
      required: existingField.required || projectedField.required,
      constValue: existingField.constValue ?? projectedField.constValue,
      enumValues: existingField.enumValues.length > 0 ? existingField.enumValues : projectedField.enumValues,
      minimum: existingField.minimum ?? projectedField.minimum,
      maximum: existingField.maximum ?? projectedField.maximum,
      description: existingField.description || projectedField.description,
    });
  }

  return [...fieldMap.values()];
}

export function getVisibleCapabilityFields(capability)
{
  return projectCapabilityFields(capability).filter((field) => field.key !== 'type' && field.key !== 'id');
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

    if (output.type === capability.type)
    {
      return capability;
    }
  }

  return null;
}