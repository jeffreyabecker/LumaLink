import '@modules/web_frontend/composite-parser/types.js';

export const CompositeSpecKeyPrefix = 'composite_effects/';

function prettyJson(value)
{
  return JSON.stringify(value, null, 2);
}

function createEntry(spec, source, storageKey = null)
{
  return {
    entryId: `${source}:${spec.id}`,
    source,
    storageKey,
    spec,
  };
}

export async function loadCompositeSpecEntries(api, bundledSpecs = [])
{
  const issues = [];
  const entries = [];

  for (const spec of bundledSpecs)
  {
    if (spec && typeof spec.id === 'string' && spec.id.length > 0)
    {
      entries.push(createEntry(spec, 'bundle'));
    }
  }

  try
  {
    const keysResponse = await api.presets.keys.get({ startsWith: CompositeSpecKeyPrefix });
    const keys = Array.isArray(keysResponse?.keys) ? keysResponse.keys : [];

    const loadedEntries = await Promise.all(keys.map(async (storageKey) =>
    {
      const response = await api.presets.value.get({ presetKey: storageKey });
      if (!response?.found || typeof response.value !== 'string')
      {
        return null;
      }

      try
      {
        const spec = JSON.parse(response.value);
        if (!spec || typeof spec.id !== 'string' || spec.id.length === 0)
        {
          issues.push(`Stored composite spec '${storageKey}' is missing a valid id.`);
          return null;
        }

        return createEntry(spec, 'device', storageKey);
      }
      catch (error)
      {
        issues.push(`Stored composite spec '${storageKey}' is not valid JSON: ${error instanceof Error ? error.message : 'unknown parse error'}`);
        return null;
      }
    }));

    for (const entry of loadedEntries)
    {
      if (entry)
      {
        entries.push(entry);
      }
    }
  }
  catch (error)
  {
    issues.push(`Unable to load device composite specs: ${error instanceof Error ? error.message : 'unknown error'}`);
  }

  entries.sort((left, right) => left.spec.displayName.localeCompare(right.spec.displayName));

  return { entries, issues };
}

export async function saveCompositeSpec(api, spec)
{
  const key = `${CompositeSpecKeyPrefix}${spec.id}`;
  await api.presets.value.set({
    key,
    value: prettyJson(spec),
  });

  return key;
}

export async function deleteCompositeSpec(api, specId)
{
  await api.presets.value.remove({ key: `${CompositeSpecKeyPrefix}${specId}` });
}