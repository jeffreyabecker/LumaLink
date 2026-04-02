export const ScenePresetKeyPrefix = 'scenes/';
export const LegacyScenePresetKeyPrefix = 'composite_effects/';
export const SceneCurationPresetKey = 'scenes/curation';
export const LegacySceneCurationPresetKey = 'composite_effects/curation';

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

function normalizeSceneSpec(spec, fallbackId = '')
{
  const id = String(spec?.id || fallbackId || '').trim();
  const displayName = String(spec?.displayName || id || '').trim();
  if (!id || !displayName)
  {
    throw new Error('Scene specs must include id and displayName.');
  }

  const normalized = {
    ...spec,
    id,
    displayName,
    description: String(spec?.description || '').trim(),
    tags: uniqueSortedStrings(spec?.tags),
    version: Number.isFinite(spec?.version) ? Number(spec.version) : 1,
    abstractParameters: Array.isArray(spec?.abstractParameters) ? spec.abstractParameters : [],
    stages: Array.isArray(spec?.stages) ? spec.stages : [],
  };

  return normalized;
}

function normalizeSceneRecord(spec, storageKey, source)
{
  const normalizedSpec = normalizeSceneSpec(spec, parseSceneStorageKey(storageKey, source === 'legacy' ? LegacyScenePresetKeyPrefix : ScenePresetKeyPrefix));
  return {
    id: normalizedSpec.id,
    displayName: normalizedSpec.displayName,
    description: normalizedSpec.description,
    source,
    storageKey,
    spec: normalizedSpec,
  };
}

function normalizeSceneCuration(curation)
{
  return {
    schemaVersion: 1,
    curatedSceneIds: uniqueSortedStrings(curation?.curatedSceneIds),
  };
}

function parseSceneStorageKey(storageKey, prefix)
{
  const source = String(storageKey || '').trim();
  return source.startsWith(prefix) ? source.slice(prefix.length) : '';
}

async function loadSceneRecordsForPrefix(api, prefix, sourceLabel)
{
  const issues = [];
  const response = await api.presets.keys.get({ startsWith: prefix });
  const keys = Array.isArray(response?.keys) ? response.keys : [];

  const records = await Promise.all(keys.map(async (storageKey) => {
    const sceneId = parseSceneStorageKey(storageKey, prefix);
    if (!sceneId || sceneId === 'curation')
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

      return normalizeSceneRecord(parsePresetJsonValue(snapshot.value), storageKey, sourceLabel);
    }
    catch (error)
    {
      issues.push(`Unable to load ${sourceLabel === 'legacy' ? 'legacy composite' : 'scene'} preset '${storageKey}': ${error instanceof Error ? error.message : 'unknown error'}`);
      return null;
    }
  }));

  return {
    records: records.filter(Boolean),
    issues,
  };
}

export function buildScenePresetKey(sceneId)
{
  return `${ScenePresetKeyPrefix}${String(sceneId || '').trim()}`;
}

export function buildLegacyScenePresetKey(sceneId)
{
  return `${LegacyScenePresetKeyPrefix}${String(sceneId || '').trim()}`;
}

export async function loadSavedScenes(api)
{
  const issues = [];
  const [sceneResult, legacyResult] = await Promise.allSettled([
    loadSceneRecordsForPrefix(api, ScenePresetKeyPrefix, 'scene'),
    loadSceneRecordsForPrefix(api, LegacyScenePresetKeyPrefix, 'legacy'),
  ]);

  const recordsById = new Map();

  if (legacyResult.status === 'fulfilled')
  {
    issues.push(...legacyResult.value.issues);
    for (const record of legacyResult.value.records)
    {
      recordsById.set(record.id, record);
    }
  }
  else
  {
    issues.push(`Unable to load legacy composite presets: ${legacyResult.reason instanceof Error ? legacyResult.reason.message : 'unknown error'}`);
  }

  if (sceneResult.status === 'fulfilled')
  {
    issues.push(...sceneResult.value.issues);
    for (const record of sceneResult.value.records)
    {
      recordsById.set(record.id, record);
    }
  }
  else
  {
    issues.push(`Unable to load scene presets: ${sceneResult.reason instanceof Error ? sceneResult.reason.message : 'unknown error'}`);
  }

  return {
    savedScenes: [...recordsById.values()].sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id)),
    issues,
  };
}

export async function loadSceneCuration(api)
{
  const primarySnapshot = await api.presets.value.get({ presetKey: SceneCurationPresetKey });
  if (primarySnapshot?.found)
  {
    return normalizeSceneCuration(parsePresetJsonValue(primarySnapshot.value));
  }

  const legacySnapshot = await api.presets.value.get({ presetKey: LegacySceneCurationPresetKey });
  if (legacySnapshot?.found)
  {
    return normalizeSceneCuration(parsePresetJsonValue(legacySnapshot.value));
  }

  return normalizeSceneCuration();
}

export async function loadSceneManagementSnapshot(api)
{
  const issues = [];
  const [savedResult, curationResult] = await Promise.allSettled([
    loadSavedScenes(api),
    loadSceneCuration(api),
  ]);

  const savedScenes = savedResult.status === 'fulfilled' ? savedResult.value.savedScenes : [];
  const curation = curationResult.status === 'fulfilled' ? curationResult.value : normalizeSceneCuration();

  if (savedResult.status === 'fulfilled')
  {
    issues.push(...savedResult.value.issues);
  }
  else
  {
    issues.push(`Unable to load saved scenes: ${savedResult.reason instanceof Error ? savedResult.reason.message : 'unknown error'}`);
  }

  if (curationResult.status !== 'fulfilled')
  {
    issues.push(`Unable to load scene curation: ${curationResult.reason instanceof Error ? curationResult.reason.message : 'unknown error'}`);
  }

  return {
    savedScenes,
    curation,
    issues,
  };
}

export async function saveScene(api, spec, options = {})
{
  const normalizedSpec = normalizeSceneSpec(spec);
  const previousId = String(options?.previousId || '').trim();
  const legacyId = String(options?.legacyId || '').trim();

  await api.presets.value.set({
    key: buildScenePresetKey(normalizedSpec.id),
    value: prettyJson(normalizedSpec),
  });

  const keysToRemove = new Set();
  if (previousId && previousId !== normalizedSpec.id)
  {
    keysToRemove.add(buildScenePresetKey(previousId));
  }

  if (legacyId)
  {
    keysToRemove.add(buildLegacyScenePresetKey(legacyId));
  }
  else
  {
    keysToRemove.add(buildLegacyScenePresetKey(normalizedSpec.id));
  }

  await Promise.all([...keysToRemove].map((key) => api.presets.value.remove({ key }).catch(() => undefined)));

  return normalizedSpec;
}

export async function deleteScene(api, sceneId, legacyId = '')
{
  const keysToRemove = new Set([buildScenePresetKey(sceneId)]);
  if (legacyId)
  {
    keysToRemove.add(buildLegacyScenePresetKey(legacyId));
  }
  else
  {
    keysToRemove.add(buildLegacyScenePresetKey(sceneId));
  }

  await Promise.all([...keysToRemove].map((key) => api.presets.value.remove({ key }).catch(() => undefined)));
}

export async function saveSceneCuration(api, curation)
{
  const normalized = normalizeSceneCuration(curation);
  await api.presets.value.set({
    key: SceneCurationPresetKey,
    value: prettyJson(normalized),
  });

  return normalized;
}