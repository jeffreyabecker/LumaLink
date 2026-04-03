function toTitleCase(value)
{
  return String(value || '')
    .split(/[-_]/)
    .filter(Boolean)
    .map((segment) => segment.charAt(0).toUpperCase() + segment.slice(1))
    .join(' ');
}

function slugify(value)
{
  return String(value || '')
    .trim()
    .replace(/([a-z0-9])([A-Z])/g, '$1-$2')
    .replace(/[^a-zA-Z0-9]+/g, '-')
    .replace(/^-+|-+$/g, '')
    .toLowerCase();
}

function cloneRuns(runs = [])
{
  return runs.map((run) => ({
    outputKey: String(run?.outputKey || ''),
    pixelStart: Number.isFinite(Number(run?.pixelStart)) ? Number(run.pixelStart) : 0,
    pixelLength: Number.isFinite(Number(run?.pixelLength)) ? Number(run.pixelLength) : 0,
  }));
}

function normalizeOutputOptions(outputsSnapshot)
{
  return Array.isArray(outputsSnapshot?.outputs)
    ? outputsSnapshot.outputs.map((output) => ({
      id: String(output?.outputKey || ''),
      length: Number.isFinite(Number(output?.length)) ? Number(output.length) : null,
      title: String(output?.outputKey || output?.type || 'Output'),
    })).filter((output) => output.id.length > 0)
    : [];
}

function buildOutputMap(outputs)
{
  return new Map(outputs.map((output) => [output.id, output]));
}

function summarizeRun(run)
{
  const start = Number.isFinite(Number(run?.pixelStart)) ? Number(run.pixelStart) : 0;
  const length = Number.isFinite(Number(run?.pixelLength)) ? Number(run.pixelLength) : 0;

  if (length <= 0)
  {
    return `${run?.outputKey || 'unbound'} ${start}+0px`;
  }

  const end = start + length - 1;
  return `${run?.outputKey || 'unbound'} ${start}-${end} (${length}px)`;
}

function summarizeCoverage(runs)
{
  if (!Array.isArray(runs) || runs.length === 0)
  {
    return 'No output mapping yet';
  }

  return runs.map((run) => summarizeRun(run)).join(' | ');
}

function summarizeOutputs(runs)
{
  const outputKeys = [...new Set((runs || []).map((run) => String(run?.outputKey || '')).filter(Boolean))];
  return outputKeys.length > 0 ? outputKeys.join(', ') : 'No output binding';
}

function compactPaletteLabel(value)
{
  const source = String(value || '').trim();
  if (source.length === 0)
  {
    return 'Fallback palette';
  }

  if (!source.includes('/'))
  {
    return source;
  }

  return source.split('/').filter(Boolean).at(-1) || source;
}

function compactEffectLabel(effectId)
{
  const value = String(effectId || '').trim();
  if (value.length === 0)
  {
    return 'Fallback effect';
  }

  if (!value.includes('.'))
  {
    return value;
  }

  return value.split('.').filter(Boolean).at(-1) || value;
}

function summarizeActiveState(activeState, pendingActive)
{
  if (pendingActive === true && !activeState)
  {
    return 'Pending activation. Default look will render after apply.';
  }

  if (pendingActive === false && activeState)
  {
    return 'Pending removal. The committed active state will be cleared on apply.';
  }

  if (!activeState)
  {
    return 'Library only. No committed render-state entry.';
  }

  const modeLabel = toTitleCase(activeState.renderMode || 'effect');
  const enabledLabel = activeState.enabled === false ? 'Disabled' : 'Enabled';
  const firstStage = Array.isArray(activeState.effectStages) ? activeState.effectStages[0] : null;
  const effectLabel = compactEffectLabel(firstStage?.effectId || '');
  const paletteLabel = compactPaletteLabel(activeState.paletteSource || '');

  return `${enabledLabel} | ${modeLabel} | ${effectLabel} | ${paletteLabel}`;
}

function normalizePendingActivations(pendingActivations)
{
  if (pendingActivations instanceof Map)
  {
    return pendingActivations;
  }

  return new Map(Object.entries(pendingActivations || {}));
}

function countPendingActivations(projectedSegments)
{
  return projectedSegments.filter((segment) => segment.renderState?.hasPendingActivation).length;
}

function createDefaultRun(outputOptions, seed = {})
{
  const firstOutput = outputOptions[0] ?? null;
  const selectedOutput = outputOptions.find((output) => output.id === seed.outputKey) ?? firstOutput;
  const outputLength = selectedOutput?.length ?? 0;

  return {
    outputKey: seed.outputKey || selectedOutput?.id || '',
    pixelStart: Number.isFinite(Number(seed.pixelStart)) ? Number(seed.pixelStart) : 0,
    pixelLength: Number.isFinite(Number(seed.pixelLength)) ? Number(seed.pixelLength) : outputLength,
  };
}

function nextUniqueKey(baseKey, existingKeys)
{
  const keys = new Set(existingKeys.filter(Boolean));
  const normalizedBase = slugify(baseKey) || 'segment';
  if (!keys.has(normalizedBase))
  {
    return normalizedBase;
  }

  let suffix = 2;
  while (keys.has(`${normalizedBase}-${suffix}`))
  {
    suffix += 1;
  }

  return `${normalizedBase}-${suffix}`;
}

function nextDuplicateTitle(baseTitle, existingTitles)
{
  const titles = new Set(existingTitles.filter(Boolean));
  if (!titles.has(baseTitle))
  {
    return baseTitle;
  }

  let suffix = 2;
  while (titles.has(`${baseTitle} ${suffix}`))
  {
    suffix += 1;
  }

  return `${baseTitle} ${suffix}`;
}

export function createSegmentDraft(outputOptions = [], seed = {})
{
  const runs = Array.isArray(seed?.runs) && seed.runs.length > 0
    ? cloneRuns(seed.runs)
    : [createDefaultRun(outputOptions)];

  return {
    title: String(seed?.title || ''),
    segmentKey: String(seed?.segmentKey || ''),
    runs,
  };
}

export function createSegmentDraftFromEntry(entry, outputOptions = [])
{
  return createSegmentDraft(outputOptions, entry?.definition || entry?.segment || {});
}

export function createDuplicateSegmentDraft(entry, existingEntries = [], outputOptions = [])
{
  const sourceSegment = entry?.definition || entry?.segment || {};
  const existingKeys = existingEntries.map((item) => item?.definition?.segmentKey || item?.segment?.segmentKey || item?.key || '');
  const existingTitles = existingEntries.map((item) => item?.definition?.title || item?.segment?.title || item?.title || '');
  const baseTitle = `${sourceSegment.title || sourceSegment.segmentKey || 'Segment'} Copy`;
  const duplicateTitle = nextDuplicateTitle(baseTitle, existingTitles);
  const duplicateKey = nextUniqueKey(`${sourceSegment.segmentKey || sourceSegment.title || 'segment'}-copy`, existingKeys);

  return createSegmentDraft(outputOptions, {
    title: duplicateTitle,
    segmentKey: duplicateKey,
    runs: sourceSegment.runs,
  });
}

export function validateSegmentDraft(draft)
{
  if (!draft || typeof draft !== 'object')
  {
    return 'Segment draft is missing.';
  }

  if (String(draft.segmentKey || '').trim().length === 0)
  {
    return 'Segment key is required.';
  }

  const validRuns = Array.isArray(draft.runs)
    ? draft.runs.filter((run) => String(run?.outputKey || '').trim().length > 0)
    : [];

  if (validRuns.length === 0)
  {
    return 'Add at least one output run.';
  }

  for (const run of validRuns)
  {
    const start = Number(run.pixelStart);
    const length = Number(run.pixelLength);

    if (!Number.isInteger(start) || start < 0)
    {
      return 'Run start must be a non-negative integer.';
    }

    if (!Number.isInteger(length) || length <= 0)
    {
      return 'Run length must be greater than zero.';
    }
  }

  return '';
}

export function buildSegmentDefinitionPayload(draft)
{
  return {
    segment: {
      title: String(draft?.title || '').trim() || String(draft?.segmentKey || '').trim(),
      segmentKey: String(draft?.segmentKey || '').trim(),
      runs: (Array.isArray(draft?.runs) ? draft.runs : [])
        .map((run) => ({
          outputKey: String(run?.outputKey || '').trim(),
          pixelStart: Number(run?.pixelStart || 0),
          pixelLength: Number(run?.pixelLength || 0),
        }))
        .filter((run) => run.outputKey.length > 0),
    },
  };
}

export function buildSegmentsManagementViewModel(overviewSnapshot, outputsSnapshot, pendingActivations = new Map())
{
  const outputOptions = normalizeOutputOptions(outputsSnapshot);
  const outputsByKey = buildOutputMap(outputOptions);
  const pendingMap = normalizePendingActivations(pendingActivations);
  const rawSegments = Array.isArray(overviewSnapshot?.segments) ? overviewSnapshot.segments : [];

  const segments = rawSegments.map((entry) => {
    const definition = entry?.segment || {};
    const key = String(definition.segmentKey || '');
    const title = String(definition.title || key || 'Untitled segment');
    const runs = cloneRuns(definition.runs || []);
    const committedActive = Boolean(entry?.active);
    const pendingActive = pendingMap.has(key) ? Boolean(pendingMap.get(key)) : null;
    const projectedActive = pendingActive === null ? committedActive : pendingActive;
    const hasPendingActivation = pendingActive !== null && pendingActive !== committedActive;
    const outputSummary = summarizeOutputs(runs);
    const coverageSummary = summarizeCoverage(runs);
    const activeSummary = summarizeActiveState(entry?.activeState || null, pendingActive);
    const outputWarnings = runs
      .filter((run) => !outputsByKey.has(run.outputKey))
      .map((run) => `${run.outputKey} is unavailable`);

    return {
      key,
      title,
      definition: {
        title,
        segmentKey: key,
        runs,
        outputSummary,
        coverageSummary,
        outputWarnings,
      },
      renderState: {
        active: projectedActive,
        committedActive,
        pendingActive,
        hasPendingActivation,
        summary: activeSummary,
        committedState: entry?.activeState || null,
      },
    };
  }).sort((left, right) => {
    if (left.renderState.active !== right.renderState.active)
    {
      return left.renderState.active ? -1 : 1;
    }

    return left.title.localeCompare(right.title);
  });

  const pendingActivationCount = countPendingActivations(segments);
  const activeCount = segments.filter((segment) => segment.renderState.active).length;

  return {
    schemaVersion: Number(overviewSnapshot?.schemaVersion || 1),
    stateVersion: Number(overviewSnapshot?.stateVersion || 0),
    totalCount: segments.length,
    activeCount,
    inactiveCount: Math.max(segments.length - activeCount, 0),
    pendingActivationCount,
    hasPendingActivationChanges: pendingActivationCount > 0,
    outputs: outputOptions,
    segments,
  };
}