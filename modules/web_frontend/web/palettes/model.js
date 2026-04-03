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
  const normalizedBase = slugify(baseId) || 'palette';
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

export function suggestStoppedPaletteId(displayName, existingEntries = [], currentId = '')
{
  const existingIds = existingEntries
    .map((value) => String(value?.id || value || '').trim())
    .filter(Boolean)
    .filter((value) => value !== String(currentId || '').trim());

  const source = String(displayName || '').trim();
  if (!source)
  {
    return '';
  }

  return nextUniqueId(source, existingIds);
}

function nextDuplicateDisplayName(baseName, existingNames)
{
  const names = new Set(existingNames.map((value) => String(value || '').trim()).filter(Boolean));
  if (!names.has(baseName))
  {
    return baseName;
  }

  let suffix = 2;
  while (names.has(`${baseName} ${suffix}`))
  {
    suffix += 1;
  }

  return `${baseName} ${suffix}`;
}

function normalizeStopColor(color)
{
  return String(color || '').trim().toUpperCase();
}

export function parsePaletteStops(stopsString)
{
  const source = String(stopsString || '').trim();
  if (!source)
  {
    return { ok: false, error: 'Palette stops are required.', stops: [], normalized: '' };
  }

  const parts = source.split('|').map((part) => part.trim()).filter(Boolean);
  if (parts.length === 0)
  {
    return { ok: false, error: 'Palette stops are required.', stops: [], normalized: '' };
  }

  const stops = [];
  let previousIndex = -1;
  for (const part of parts)
  {
    const [indexPart, colorPart, ...remainder] = part.split(',').map((segment) => segment.trim());
    if (!indexPart || !colorPart || remainder.length > 0)
    {
      return { ok: false, error: `Invalid stop '${part}'. Use index,color pairs separated by |.`, stops: [], normalized: '' };
    }

    const index = Number(indexPart);
    if (!Number.isInteger(index) || index < 0 || index > 255)
    {
      return { ok: false, error: `Stop '${part}' has an invalid index. Use integers from 0 to 255.`, stops: [], normalized: '' };
    }

    if (index < previousIndex)
    {
      return { ok: false, error: 'Stop indices must be non-decreasing.', stops: [], normalized: '' };
    }

    const normalizedColor = normalizeStopColor(colorPart);
    if (!/^[0-9A-F]{6}([0-9A-F]{2})?$/.test(normalizedColor))
    {
      return { ok: false, error: `Stop '${part}' has an invalid color. Use 6-digit or 8-digit hex without #.`, stops: [], normalized: '' };
    }

    previousIndex = index;
    stops.push({
      index,
      color: `#${normalizedColor}`,
      encodedColor: normalizedColor,
    });
  }

  return {
    ok: true,
    error: '',
    stops,
    normalized: stops.map((stop) => `${stop.index},${stop.encodedColor}`).join('|'),
  };
}

export function buildPaletteGradient(stopsString)
{
  const parsed = parsePaletteStops(stopsString);
  if (!parsed.ok || parsed.stops.length === 0)
  {
    return 'linear-gradient(90deg, rgba(30, 41, 59, 0.94), rgba(71, 85, 105, 0.94))';
  }

  const segments = parsed.stops.map((stop) => `${stop.color} ${(stop.index / 255) * 100}%`);
  return `linear-gradient(90deg, ${segments.join(', ')})`;
}

function countStops(stopsString)
{
  const parsed = parsePaletteStops(stopsString);
  return parsed.ok ? parsed.stops.length : 0;
}

function buildBuiltInParameterSummary(parameters = [])
{
  if (!Array.isArray(parameters) || parameters.length === 0)
  {
    return 'Animated catalog palette with runtime-owned defaults.';
  }

  const labels = parameters
    .map((parameter) => String(parameter?.id || parameter?.name || '').trim())
    .filter(Boolean);

  if (labels.length === 0)
  {
    return 'Animated catalog palette with runtime-owned parameter surface.';
  }

  const preview = labels.slice(0, 3).join(', ');
  return labels.length > 3
    ? `${preview}, +${labels.length - 3} more parameter${labels.length - 3 === 1 ? '' : 's'}`
    : preview;
}

function projectSavedPalette(record, curatedSavedIds)
{
  return {
    entryId: `saved:${record.id}`,
    kind: 'saved',
    id: record.id,
    displayName: record.displayName,
    stops: record.stops,
    curated: curatedSavedIds.has(record.id),
    stopCount: countStops(record.stops),
    gradient: buildPaletteGradient(record.stops),
    summary: `${countStops(record.stops)} stop${countStops(record.stops) === 1 ? '' : 's'} • Saved stopped palette`,
  };
}

function projectBuiltInPalette(record, curatedBuiltInIds)
{
  return {
    entryId: `builtin:${record.id}`,
    kind: 'builtin',
    id: record.id,
    displayName: record.displayName,
    curated: curatedBuiltInIds.has(record.id),
    parameterCount: Number(record.parameterCount || 0),
    parameters: Array.isArray(record.parameters) ? record.parameters : [],
    summary: buildBuiltInParameterSummary(record.parameters),
    gradient: 'linear-gradient(135deg, rgba(14, 165, 233, 0.88), rgba(236, 72, 153, 0.82), rgba(250, 204, 21, 0.82))',
  };
}

export function createStoppedPaletteDraft(seed = {})
{
  return {
    id: String(seed?.id || '').trim(),
    displayName: String(seed?.displayName || '').trim(),
    stops: String(seed?.stops || '0,000000|255,FFFFFF').trim(),
    curated: Boolean(seed?.curated),
  };
}

export function createStoppedPaletteDraftFromEntry(entry)
{
  return createStoppedPaletteDraft(entry);
}

export function createDuplicateStoppedPaletteDraft(entry, existingEntries = [])
{
  const existingNames = existingEntries.map((candidate) => candidate?.displayName || '');
  const duplicateName = nextDuplicateDisplayName(`${entry?.displayName || entry?.id || 'Palette'} Copy`, existingNames);

  return createStoppedPaletteDraft({
    id: '',
    displayName: duplicateName,
    stops: entry?.stops || '0,000000|255,FFFFFF',
    curated: false,
  });
}

export function validateStoppedPaletteDraft(draft)
{
  if (!draft || typeof draft !== 'object')
  {
    return 'Palette draft is missing.';
  }

  if (String(draft.displayName || '').trim().length === 0)
  {
    return 'Palette name is required.';
  }

  const parsed = parsePaletteStops(draft.stops);
  if (!parsed.ok)
  {
    return parsed.error;
  }

  return '';
}

export function buildStoppedPaletteRecordPayload(draft)
{
  const parsed = parsePaletteStops(draft?.stops);
  return {
    schemaVersion: 1,
    kind: 'stopped-palette',
    id: String(draft?.id || '').trim(),
    displayName: String(draft?.displayName || '').trim(),
    stops: parsed.ok ? parsed.normalized : String(draft?.stops || '').trim(),
  };
}

export function buildPaletteManagementViewModel(savedRecords = [], builtInRecords = [], curation = {})
{
  const curatedSavedIds = new Set(uniqueSortedStrings(curation?.curatedSavedPaletteIds));
  const curatedBuiltInIds = new Set(uniqueSortedStrings(curation?.curatedBuiltInPaletteIds));

  const savedPalettes = (savedRecords || [])
    .map((record) => projectSavedPalette(record, curatedSavedIds))
    .sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id));

  const builtInPalettes = (builtInRecords || [])
    .map((record) => projectBuiltInPalette(record, curatedBuiltInIds))
    .sort((left, right) => left.displayName.localeCompare(right.displayName) || left.id.localeCompare(right.id));

  return {
    savedPalettes,
    builtInPalettes,
    savedCount: savedPalettes.length,
    builtInCount: builtInPalettes.length,
    curatedSavedCount: savedPalettes.filter((entry) => entry.curated).length,
    curatedBuiltInCount: builtInPalettes.filter((entry) => entry.curated).length,
    curatedCount: savedPalettes.filter((entry) => entry.curated).length + builtInPalettes.filter((entry) => entry.curated).length,
  };
}