export const StoppedPalettePresetKeyPrefix = 'palettes/stops/';
export const PaletteCurationPresetKey = 'palettes/curation';

function prettyJson(value)
{
  return JSON.stringify(value, null, 2);
}

function uniqueSortedStrings(values = [])
{
  return [...new Set((values || []).map((value) => String(value || '').trim()).filter(Boolean))]
    .sort((left, right) => left.localeCompare(right));
}

function parsePresetJsonValue(rawValue)
{
  if (typeof rawValue === 'string')
  {
    return JSON.parse(rawValue);
  }

  if (rawValue && typeof rawValue === 'object')
  {
    return rawValue;
  }

  throw new Error('Stored preset value is not valid JSON text.');
}

function normalizeStoppedPaletteRecord(record, fallbackId = '')
{
  const id = String(record?.id || fallbackId || '').trim();
  const displayName = String(record?.displayName || id || '').trim();
  const stops = String(record?.stops || '').trim();

  if (!id || !displayName || !stops)
  {
    throw new Error('Stopped palette records must include id, displayName, and stops.');
  }

  return {
    schemaVersion: 1,
    kind: 'stopped-palette',
    id,
    displayName,
    stops,
  };
}

function normalizeBuiltInPaletteEntry(entry)
{
  const id = String(entry?.id || '').trim();
  if (!id)
  {
    return null;
  }

  const parameters = Array.isArray(entry?.parameters)
    ? entry.parameters.filter((parameter) => parameter && typeof parameter === 'object')
    : [];

  return {
    id,
    displayName: String(entry?.displayName || id).trim(),
    parameters,
    parameterCount: parameters.length,
  };
}

function normalizePaletteCuration(curation)
{
  return {
    schemaVersion: 1,
    curatedSavedPaletteIds: uniqueSortedStrings(curation?.curatedSavedPaletteIds),
    curatedBuiltInPaletteIds: uniqueSortedStrings(curation?.curatedBuiltInPaletteIds),
  };
}

function parseStoppedPaletteStorageKey(storageKey)
{
  const source = String(storageKey || '').trim();
  if (!source.startsWith(StoppedPalettePresetKeyPrefix))
  {
    return '';
  }

  return source.slice(StoppedPalettePresetKeyPrefix.length);
}

export function buildStoppedPalettePresetKey(paletteId)
{
  return `${StoppedPalettePresetKeyPrefix}${String(paletteId || '').trim()}`;
}

export async function loadSavedStoppedPalettes(api)
{
  const issues = [];
  const response = await api.presets.keys.get({ startsWith: StoppedPalettePresetKeyPrefix });
  const keys = Array.isArray(response?.keys) ? response.keys : [];

  const records = await Promise.all(keys.map(async (storageKey) => {
    const paletteId = parseStoppedPaletteStorageKey(storageKey);
    if (!paletteId)
    {
      return null;
    }

    try
    {
      const snapshot = await api.presets.value.get({ presetKey: storageKey });
      if (!snapshot?.found)
      {
        return null;
      }

      return normalizeStoppedPaletteRecord(parsePresetJsonValue(snapshot.value), paletteId);
    }
    catch (error)
    {
      issues.push(`Unable to load saved palette '${storageKey}': ${error instanceof Error ? error.message : 'unknown error'}`);
      return null;
    }
  }));

  return {
    savedPalettes: records.filter(Boolean).sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id)),
    issues,
  };
}

export async function loadBuiltInPalettes(api)
{
  const snapshot = await api.palettes.catalog.get();
  const palettes = Array.isArray(snapshot?.palettes) ? snapshot.palettes : [];

  return palettes
    .map((entry) => normalizeBuiltInPaletteEntry(entry))
    .filter(Boolean)
    .sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id));
}

export async function loadPaletteCuration(api)
{
  const snapshot = await api.presets.value.get({ presetKey: PaletteCurationPresetKey });
  if (!snapshot?.found)
  {
    return normalizePaletteCuration();
  }

  return normalizePaletteCuration(parsePresetJsonValue(snapshot.value));
}

export async function loadPaletteManagementSnapshot(api)
{
  const issues = [];

  const [savedResult, builtInResult, curationResult] = await Promise.allSettled([
    loadSavedStoppedPalettes(api),
    loadBuiltInPalettes(api),
    loadPaletteCuration(api),
  ]);

  const savedPalettes = savedResult.status === 'fulfilled' ? savedResult.value.savedPalettes : [];
  const builtInPalettes = builtInResult.status === 'fulfilled' ? builtInResult.value : [];
  const curation = curationResult.status === 'fulfilled' ? curationResult.value : normalizePaletteCuration();

  if (savedResult.status === 'fulfilled')
  {
    issues.push(...savedResult.value.issues);
  }
  else
  {
    issues.push(`Unable to load saved palettes: ${savedResult.reason instanceof Error ? savedResult.reason.message : 'unknown error'}`);
  }

  if (builtInResult.status !== 'fulfilled')
  {
    issues.push(`Unable to load built-in palettes: ${builtInResult.reason instanceof Error ? builtInResult.reason.message : 'unknown error'}`);
  }

  if (curationResult.status !== 'fulfilled')
  {
    issues.push(`Unable to load palette curation: ${curationResult.reason instanceof Error ? curationResult.reason.message : 'unknown error'}`);
  }

  return {
    savedPalettes,
    builtInPalettes,
    curation,
    issues,
  };
}

export async function saveStoppedPalette(api, record, previousId = null)
{
  const normalized = normalizeStoppedPaletteRecord(record);

  await api.presets.value.set({
    key: buildStoppedPalettePresetKey(normalized.id),
    value: prettyJson(normalized),
  });

  const previous = String(previousId || '').trim();
  if (previous && previous !== normalized.id)
  {
    await api.presets.value.remove({ key: buildStoppedPalettePresetKey(previous) });
  }

  return normalized;
}

export async function deleteStoppedPalette(api, paletteId)
{
  await api.presets.value.remove({ key: buildStoppedPalettePresetKey(paletteId) });
}

export async function savePaletteCuration(api, curation)
{
  const normalized = normalizePaletteCuration(curation);

  await api.presets.value.set({
    key: PaletteCurationPresetKey,
    value: prettyJson(normalized),
  });

  return normalized;
}