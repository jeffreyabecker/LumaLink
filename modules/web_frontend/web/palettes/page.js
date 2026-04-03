import '@shell/styles.css';
import '@modules/web_frontend/palettes/page.css';

import { createApi } from '@shell/api/index.js';
import {
  readCachedPaletteManagementSnapshot,
  writeCachedPaletteManagementSnapshot,
} from '@modules/web_frontend/palettes/cache.js';
import {
  buildPaletteGradient,
  buildPaletteManagementViewModel,
  buildStoppedPaletteRecordPayload,
  createDuplicateStoppedPaletteDraft,
  createStoppedPaletteDraft,
  createStoppedPaletteDraftFromEntry,
  parsePaletteStops,
  suggestStoppedPaletteId,
  validateStoppedPaletteDraft,
} from '@modules/web_frontend/palettes/model.js';
import {
  deleteStoppedPalette,
  loadPaletteManagementSnapshot,
  savePaletteCuration,
  saveStoppedPalette,
} from '@modules/web_frontend/palettes/service.js';

function getPageRoot(documentRef = document)
{
  return documentRef.querySelector('[data-shell-slot="page"]');
}

function qs(root, selector)
{
  return root.querySelector(selector);
}

function cloneTemplate(documentRef, templateId)
{
  const template = documentRef.getElementById(templateId);
  return template?.content.firstElementChild?.cloneNode(true) ?? null;
}

function getPageElements(root)
{
  return {
    page: qs(root, '[data-palettes-page]'),
    savedCount: qs(root, '[data-summary="saved"]'),
    builtInCount: qs(root, '[data-summary="builtin"]'),
    availableCount: qs(root, '[data-summary="available"]'),
    notice: qs(root, '[data-banner="notice"]'),
    error: qs(root, '[data-banner="error"]'),
    savedList: qs(root, '[data-region="saved-list"]'),
    builtInList: qs(root, '[data-region="builtin-list"]'),
    startCreate: qs(root, '[data-action="start-create"]'),
    refresh: qs(root, '[data-action="refresh"]'),
    inspectorTitle: qs(root, '[data-inspector="title"]'),
    inspectorSubtitle: qs(root, '[data-inspector="subtitle"]'),
    inspectorStateChip: qs(root, '[data-inspector="state-chip"]'),
    form: qs(root, '[data-role="palette-form"]'),
    emptyEditor: qs(root, '[data-editor="empty"]'),
    readonlyPanel: qs(root, '[data-editor="readonly"]'),
    nameInput: qs(root, '[data-field="display-name"]'),
    draftKey: qs(root, '[data-editor="draft-key"]'),
    stopList: qs(root, '[data-region="stops"]'),
    addStop: qs(root, '[data-action="add-stop"]'),
    availableInput: qs(root, '[data-field="available"]'),
    preview: qs(root, '[data-editor="preview"]'),
    stopsHint: qs(root, '[data-editor="stops-hint"]'),
    save: qs(root, '[data-action="save"]'),
    reset: qs(root, '[data-action="reset"]'),
    duplicate: qs(root, '[data-action="duplicate"]'),
    remove: qs(root, '[data-action="remove"]'),
    readonlyName: qs(root, '[data-readonly="name"]'),
    readonlyKey: qs(root, '[data-readonly="key"]'),
    readonlySummary: qs(root, '[data-readonly="summary"]'),
    readonlyCurated: qs(root, '[data-readonly="curated"]'),
    readonlyPreview: qs(root, '[data-readonly="preview"]'),
    readonlyParameters: qs(root, '[data-readonly="parameters"]'),
  };
}

function validatePageElements(elements)
{
  for (const [key, value] of Object.entries(elements))
  {
    if (!value)
    {
      throw new Error(`Palette page is missing required element '${key}'.`);
    }
  }
}

function setText(element, value)
{
  if (element)
  {
    element.textContent = value;
  }
}

function setBanner(element, value)
{
  if (!element)
  {
    return;
  }

  element.hidden = !value;
  element.textContent = value || '';
}

function normalizeStopRowColor(value)
{
  return String(value || '').replace(/^#/, '').trim().toUpperCase();
}

function defaultStopRows()
{
  return [
    { index: '0', color: '000000' },
    { index: '255', color: 'FFFFFF' },
  ];
}

function buildStopRowsFromStops(stops)
{
  const parsed = parsePaletteStops(stops);
  if (!parsed.ok || parsed.stops.length === 0)
  {
    return defaultStopRows();
  }

  return parsed.stops.map((stop) => ({
    index: String(stop.index),
    color: stop.encodedColor,
  }));
}

function serializeStopRows(stopRows)
{
  return stopRows
    .map((stop) => `${String(stop?.index ?? '').trim()},${normalizeStopRowColor(stop?.color)}`)
    .join('|');
}

function previewColorValue(encodedColor)
{
  const normalized = normalizeStopRowColor(encodedColor);
  const rgb = normalized.slice(0, 6).padEnd(6, '0') || '000000';
  return `#${rgb}`;
}

function buildDraftKeyLabel(state, currentId = '')
{
  const existing = currentId
    ? state.savedPalettes.filter((entry) => entry.id !== currentId)
    : state.savedPalettes;
  const suggested = suggestStoppedPaletteId(state.draft.displayName, existing, currentId);
  if (state.draft.id)
  {
    return state.draft.id;
  }

  return suggested || 'Generated on save';
}

function syncDraftStopsFromRows(state)
{
  state.draft = {
    ...state.draft,
    stops: serializeStopRows(state.draftStopRows),
  };
}

function updateDraftPreview(state)
{
  const parsed = parsePaletteStops(state.draft.stops);
  updatePreview(state.elements.preview, buildPaletteGradient(state.draft.stops));

  setText(
    state.elements.stopsHint,
    parsed.ok
      ? `${parsed.stops.length} stop${parsed.stops.length === 1 ? '' : 's'} • ${parsed.normalized}`
      : parsed.error
  );

  const selected = getSelectedEntry(state);
  setText(state.elements.draftKey, buildDraftKeyLabel(state, selected?.kind === 'saved' ? selected.id : ''));
}

function createNextStopRow(stopRows)
{
  if (!Array.isArray(stopRows) || stopRows.length === 0)
  {
    return { index: '0', color: 'FFFFFF' };
  }

  const last = stopRows[stopRows.length - 1];
  const lastIndex = Number.parseInt(String(last.index || '0'), 10);
  const nextIndex = Number.isInteger(lastIndex)
    ? String(Math.min(lastIndex + (lastIndex < 255 ? 32 : 0), 255))
    : '255';

  return {
    index: nextIndex,
    color: normalizeStopRowColor(last.color) || 'FFFFFF',
  };
}

function renderStopRows(state)
{
  state.elements.stopList.replaceChildren();

  for (const [index, stop] of state.draftStopRows.entries())
  {
    const row = cloneTemplate(state.documentRef, 'palette-stop-template');
    if (!row)
    {
      continue;
    }

    row.dataset.stopIndex = String(index);

    const indexInput = qs(row, '[data-stop-field="index"]');
    const colorPicker = qs(row, '[data-stop-field="color-picker"]');
    const colorInput = qs(row, '[data-stop-field="color"]');
    const removeButton = qs(row, '[data-action="remove-stop"]');

    if (indexInput)
    {
      indexInput.value = String(stop.index || '');
    }

    if (colorPicker)
    {
      colorPicker.value = previewColorValue(stop.color);
    }

    if (colorInput)
    {
      colorInput.value = normalizeStopRowColor(stop.color);
    }

    if (removeButton)
    {
      removeButton.hidden = state.draftStopRows.length <= 1;
    }

    state.elements.stopList.appendChild(row);
  }
}

function updatePreview(previewElement, gradient, generated = false)
{
  if (!previewElement)
  {
    return;
  }

  previewElement.style.backgroundImage = gradient;
  previewElement.classList.toggle('is-generated', generated);
}

function getSelectedEntry(state)
{
  const entryId = String(state.selectedEntryId || '');
  if (!entryId)
  {
    return null;
  }

  return state.viewModel.savedPalettes.find((entry) => entry.entryId === entryId)
    ?? state.viewModel.builtInPalettes.find((entry) => entry.entryId === entryId)
    ?? null;
}

function syncViewModel(state)
{
  state.viewModel = buildPaletteManagementViewModel(state.savedPalettes, state.builtInPalettes, state.curation);

  if (state.selectedEntryId)
  {
    const selected = getSelectedEntry(state);
    if (!selected)
    {
      state.selectedEntryId = '';
      state.editorMode = 'create';
      state.draft = createStoppedPaletteDraft();
    }
    else if (selected.kind === 'saved' && state.editorMode === 'edit')
    {
      state.draft = createStoppedPaletteDraftFromEntry(selected);
      state.draftStopRows = buildStopRowsFromStops(state.draft.stops);
    }
  }
}

function applyCachedSnapshot(state, snapshot)
{
  state.savedPalettes = Array.isArray(snapshot?.savedPalettes) ? snapshot.savedPalettes : [];
  state.curation = snapshot?.curation || { schemaVersion: 1, curatedSavedPaletteIds: [], curatedBuiltInPaletteIds: [] };
  syncViewModel(state);
}

function applyLiveSnapshot(state, snapshot, selectionHint = state.selectedEntryId)
{
  state.savedPalettes = Array.isArray(snapshot?.savedPalettes) ? snapshot.savedPalettes : [];
  state.builtInPalettes = Array.isArray(snapshot?.builtInPalettes) ? snapshot.builtInPalettes : [];
  state.curation = snapshot?.curation || { schemaVersion: 1, curatedSavedPaletteIds: [], curatedBuiltInPaletteIds: [] };
  syncViewModel(state);

  if (selectionHint)
  {
    const nextSelection = state.viewModel.savedPalettes.find((entry) => entry.entryId === selectionHint)
      ?? state.viewModel.builtInPalettes.find((entry) => entry.entryId === selectionHint)
      ?? null;
    if (nextSelection)
    {
      selectEntry(state, nextSelection.entryId);
    }
  }

  writeCachedPaletteManagementSnapshot({
    savedPalettes: state.savedPalettes,
    curation: state.curation,
  });
}

function enterCreateMode(state)
{
  state.selectedEntryId = '';
  state.editorMode = 'create';
  state.draft = createStoppedPaletteDraft();
  state.notice = '';
  state.error = '';
}

function selectEntry(state, entryId)
{
  state.selectedEntryId = entryId;
  const selected = getSelectedEntry(state);
  if (!selected)
  {
    return;
  }

  state.notice = '';
  state.error = '';
  if (selected.kind === 'saved')
  {
    state.editorMode = 'edit';
    state.draft = createStoppedPaletteDraftFromEntry(selected);
    return;
  }

  state.editorMode = 'builtin';
}

function renderSummary(state)
{
  setText(state.elements.savedCount, String(state.viewModel.savedCount));
  setText(state.elements.builtInCount, String(state.viewModel.builtInCount));
  setText(state.elements.availableCount, String(state.viewModel.curatedCount));
  setBanner(state.elements.notice, state.notice);
  setBanner(state.elements.error, state.error);
}

function renderEmptyState(documentRef, text)
{
  const empty = cloneTemplate(documentRef, 'palettes-empty-template');
  if (!empty)
  {
    return null;
  }

  empty.textContent = text;
  return empty;
}

function renderPaletteCards(state, entries, targetList, emptyText)
{
  targetList.replaceChildren();

  if (entries.length === 0)
  {
    const empty = renderEmptyState(state.documentRef, emptyText);
    if (empty)
    {
      targetList.appendChild(empty);
    }
    return;
  }

  for (const entry of entries)
  {
    const card = cloneTemplate(state.documentRef, 'palette-card-template');
    if (!card)
    {
      continue;
    }

    card.dataset.entryId = entry.entryId;
    card.classList.toggle('is-selected', state.selectedEntryId === entry.entryId);

    setText(qs(card, '[data-field="title"]'), entry.displayName);
    setText(qs(card, '[data-field="key"]'), entry.id);
    setText(qs(card, '[data-field="summary"]'), entry.summary);

    const kindChip = qs(card, '[data-field="kind-chip"]');
    if (kindChip)
    {
      kindChip.dataset.kind = entry.kind;
      kindChip.textContent = entry.kind === 'saved' ? 'Saved' : 'Animated';
    }

    const curatedToggle = qs(card, '[data-action="toggle-curated"]');
    if (curatedToggle)
    {
      curatedToggle.checked = entry.curated;
    }

    const preview = qs(card, '[data-field="preview"]');
    updatePreview(preview, entry.gradient, entry.kind === 'builtin');

    targetList.appendChild(card);
  }
}

function renderLists(state)
{
  renderPaletteCards(
    state,
    state.viewModel.savedPalettes,
    state.elements.savedList,
    'No saved palettes yet. Add one to start building the available set.'
  );
  renderPaletteCards(
    state,
    state.viewModel.builtInPalettes,
    state.elements.builtInList,
    'No built-in animated palettes were returned by the device catalog.'
  );
}

function renderSavedInspector(state, selected)
{
  const isEditing = state.editorMode === 'edit' && Boolean(selected);

  state.elements.form.hidden = false;
  state.elements.readonlyPanel.hidden = true;
  state.elements.emptyEditor.hidden = true;

  setText(state.elements.inspectorTitle, isEditing ? selected.displayName : 'Create a palette');
  setText(
    state.elements.inspectorSubtitle,
    isEditing
      ? 'Saved palettes write through the presets store. Available controls whether Home can surface them later.'
      : 'Build a saved palette by editing ordered stops directly.'
  );
  state.elements.inspectorStateChip.dataset.tone = 'saved';
  state.elements.inspectorStateChip.textContent = 'Saved';

  state.elements.nameInput.value = state.draft.displayName;
  state.elements.availableInput.checked = Boolean(state.draft.curated);
  renderStopRows(state);
  updateDraftPreview(state);

  state.elements.remove.hidden = !isEditing;
  state.elements.duplicate.hidden = !isEditing;
}

function renderBuiltInInspector(state, selected)
{
  state.elements.form.hidden = true;
  state.elements.readonlyPanel.hidden = false;
  state.elements.emptyEditor.hidden = true;

  setText(state.elements.inspectorTitle, selected.displayName);
  setText(
    state.elements.inspectorSubtitle,
    'Built-in animated palettes come from the startup-owned palette catalog. They are browseable and available here, but not editable presets-store records.'
  );
  state.elements.inspectorStateChip.dataset.tone = 'builtin';
  state.elements.inspectorStateChip.textContent = 'Animated';

  setText(state.elements.readonlyName, selected.displayName);
  setText(state.elements.readonlyKey, selected.id);
  setText(state.elements.readonlySummary, selected.summary);
  state.elements.readonlyCurated.checked = selected.curated;
  updatePreview(state.elements.readonlyPreview, selected.gradient, true);

  state.elements.readonlyParameters.replaceChildren();
  if (selected.parameters.length === 0)
  {
    const empty = state.documentRef.createElement('li');
    empty.textContent = 'This catalog entry did not advertise any editable runtime parameters.';
    state.elements.readonlyParameters.appendChild(empty);
    return;
  }

  for (const parameter of selected.parameters)
  {
    const item = state.documentRef.createElement('li');
    const label = String(parameter?.name || parameter?.id || 'parameter').trim();
    const key = String(parameter?.id || '').trim();
    item.textContent = key && key !== label ? `${label} (${key})` : label;
    state.elements.readonlyParameters.appendChild(item);
  }
}

function renderInspector(state)
{
  const selected = getSelectedEntry(state);
  if (state.editorMode === 'builtin' && selected?.kind === 'builtin')
  {
    renderBuiltInInspector(state, selected);
    return;
  }

  if (state.editorMode === 'create' || selected?.kind === 'saved')
  {
    renderSavedInspector(state, selected);
    return;
  }

  state.elements.form.hidden = true;
  state.elements.readonlyPanel.hidden = true;
  state.elements.emptyEditor.hidden = false;
  setText(state.elements.inspectorTitle, 'Select a palette');
  setText(state.elements.inspectorSubtitle, 'Saved palettes are editable here. Animated palettes are browseable and available only.');
  state.elements.inspectorStateChip.dataset.tone = 'empty';
  state.elements.inspectorStateChip.textContent = 'No selection';
}

function render(state)
{
  renderSummary(state);
  renderLists(state);
  renderInspector(state);
  state.elements.page.hidden = false;
}

async function refreshFromDevice(state, selectionHint = state.selectedEntryId)
{
  const snapshot = await loadPaletteManagementSnapshot(state.api);
  applyLiveSnapshot(state, snapshot, selectionHint);
  return snapshot;
}

function buildNextCuration(state, entry, curated)
{
  const nextSaved = new Set(state.curation.curatedSavedPaletteIds || []);
  const nextBuiltIn = new Set(state.curation.curatedBuiltInPaletteIds || []);

  if (entry.kind === 'saved')
  {
    if (curated)
    {
      nextSaved.add(entry.id);
    }
    else
    {
      nextSaved.delete(entry.id);
    }
  }
  else if (curated)
  {
    nextBuiltIn.add(entry.id);
  }
  else
  {
    nextBuiltIn.delete(entry.id);
  }

  return {
    schemaVersion: 1,
    curatedSavedPaletteIds: [...nextSaved],
    curatedBuiltInPaletteIds: [...nextBuiltIn],
  };
}

async function handleCuratedToggle(state, entryId, curated)
{
  const entry = state.viewModel.savedPalettes.find((candidate) => candidate.entryId === entryId)
    ?? state.viewModel.builtInPalettes.find((candidate) => candidate.entryId === entryId)
    ?? null;
  if (!entry)
  {
    return;
  }

  try
  {
    await savePaletteCuration(state.api, buildNextCuration(state, entry, curated));
    await refreshFromDevice(state, entryId);
    state.notice = curated
      ? `${entry.displayName} is now available on Home.`
      : `${entry.displayName} was removed from the available palette set.`;
    state.error = '';
  }
  catch (error)
  {
    state.error = error instanceof Error ? error.message : 'Unable to update palette availability.';
    state.notice = '';
  }

  render(state);
}

async function handleSave(state)
{
  const validationError = validateStoppedPaletteDraft(state.draft);
  if (validationError)
  {
    state.error = validationError;
    state.notice = '';
    render(state);
    return;
  }

  const selected = getSelectedEntry(state);
  const previousId = selected?.kind === 'saved' ? selected.id : null;
  const payload = buildStoppedPaletteRecordPayload({
    ...state.draft,
    id: state.draft.id || suggestStoppedPaletteId(state.draft.displayName, state.savedPalettes, previousId || ''),
  });

  try
  {
    await saveStoppedPalette(state.api, payload, previousId);

    const curatedTarget = {
      kind: 'saved',
      id: payload.id,
      displayName: payload.displayName,
    };

    const nextCuration = buildNextCuration(state, curatedTarget, Boolean(state.draft.curated));
    if (previousId && previousId !== payload.id)
    {
      nextCuration.curatedSavedPaletteIds = nextCuration.curatedSavedPaletteIds.filter((value) => value !== previousId);
    }

    await savePaletteCuration(state.api, nextCuration);
    await refreshFromDevice(state, `saved:${payload.id}`);

    state.notice = previousId
      ? `Saved palette '${payload.displayName}' was updated.`
      : `Saved palette '${payload.displayName}' was created.`;
    state.error = '';
    selectEntry(state, `saved:${payload.id}`);
  }
  catch (error)
  {
    state.error = error instanceof Error ? error.message : 'Unable to save the palette.';
    state.notice = '';
  }

  render(state);
}

async function handleDelete(state)
{
  const selected = getSelectedEntry(state);
  if (!selected || selected.kind !== 'saved')
  {
    return;
  }

  const confirmed = state.windowRef?.confirm?.(`Delete saved palette '${selected.displayName}'?`) ?? true;
  if (!confirmed)
  {
    return;
  }

  try
  {
    await deleteStoppedPalette(state.api, selected.id);
    await savePaletteCuration(state.api, buildNextCuration(state, selected, false));
    enterCreateMode(state);
    await refreshFromDevice(state, '');
    state.notice = `Saved palette '${selected.displayName}' was removed.`;
    state.error = '';
  }
  catch (error)
  {
    state.error = error instanceof Error ? error.message : 'Unable to remove the palette.';
    state.notice = '';
  }

  render(state);
}

function wireEvents(state)
{
  state.elements.startCreate.addEventListener('click', () => {
    enterCreateMode(state);
    render(state);
  });

  state.elements.refresh.addEventListener('click', async () => {
    try
    {
      await refreshFromDevice(state);
      state.notice = 'Palette list refreshed from the device.';
      state.error = '';
    }
    catch (error)
    {
      state.error = error instanceof Error ? error.message : 'Unable to refresh palettes.';
      state.notice = '';
    }

    render(state);
  });

  state.elements.form.addEventListener('submit', async (event) => {
    event.preventDefault();
    await handleSave(state);
  });

  state.elements.form.addEventListener('input', (event) => {
    const target = event.target;
    if (!(target instanceof state.windowRef.HTMLInputElement))
    {
      return;
    }

    if (target === state.elements.nameInput)
    {
      state.draft = { ...state.draft, displayName: target.value };
      updateDraftPreview(state);
    }
    else if (target.hasAttribute('data-stop-field'))
    {
      const row = target.closest('[data-stop-index]');
      const rowIndex = Number.parseInt(row?.getAttribute('data-stop-index') || '', 10);
      if (!Number.isInteger(rowIndex) || !state.draftStopRows[rowIndex])
      {
        return;
      }

      const stopField = target.getAttribute('data-stop-field');
      const nextStop = { ...state.draftStopRows[rowIndex] };

      if (stopField === 'index')
      {
        nextStop.index = target.value;
      }
      else if (stopField === 'color')
      {
        nextStop.color = normalizeStopRowColor(target.value);
        const colorPicker = qs(row, '[data-stop-field="color-picker"]');
        if (colorPicker)
        {
          colorPicker.value = previewColorValue(nextStop.color);
        }
      }
      else if (stopField === 'color-picker')
      {
        const alphaSuffix = String(nextStop.color || '').slice(6);
        nextStop.color = `${normalizeStopRowColor(target.value).slice(0, 6)}${alphaSuffix}`;
        const colorInput = qs(row, '[data-stop-field="color"]');
        if (colorInput)
        {
          colorInput.value = nextStop.color;
        }
      }

      state.draftStopRows[rowIndex] = nextStop;
      syncDraftStopsFromRows(state);
      updateDraftPreview(state);
    }
  });

  state.elements.form.addEventListener('change', (event) => {
    const target = event.target;
    if (target === state.elements.availableInput)
    {
      state.draft = { ...state.draft, curated: Boolean(target.checked) };
    }
  });

  state.elements.addStop.addEventListener('click', () => {
    state.draftStopRows = [...state.draftStopRows, createNextStopRow(state.draftStopRows)];
    syncDraftStopsFromRows(state);
    renderInspector(state);
  });

  state.elements.reset.addEventListener('click', () => {
    const selected = getSelectedEntry(state);
    if (selected?.kind === 'saved')
    {
      state.draft = createStoppedPaletteDraftFromEntry(selected);
      state.draftStopRows = buildStopRowsFromStops(state.draft.stops);
    }
    else
    {
      state.draft = createStoppedPaletteDraft();
      state.draftStopRows = buildStopRowsFromStops(state.draft.stops);
    }
    state.notice = '';
    state.error = '';
    render(state);
  });

  state.elements.duplicate.addEventListener('click', () => {
    const selected = getSelectedEntry(state);
    if (!selected || selected.kind !== 'saved')
    {
      return;
    }

    state.editorMode = 'create';
    state.selectedEntryId = '';
    state.draft = createDuplicateStoppedPaletteDraft(selected, state.savedPalettes);
    state.draftStopRows = buildStopRowsFromStops(state.draft.stops);
    state.notice = `Duplicating '${selected.displayName}' into a new draft.`;
    state.error = '';
    render(state);
  });

  state.elements.remove.addEventListener('click', async () => {
    await handleDelete(state);
  });

  state.elements.readonlyCurated.addEventListener('change', async () => {
    const selected = getSelectedEntry(state);
    if (!selected || selected.kind !== 'builtin')
    {
      return;
    }

    await handleCuratedToggle(state, selected.entryId, state.elements.readonlyCurated.checked);
  });

  state.elements.page.addEventListener('click', (event) => {
    const actionTarget = event.target instanceof Element ? event.target.closest('[data-action]') : null;
    const card = event.target instanceof Element ? event.target.closest('[data-entry-id]') : null;
    const entryId = card?.getAttribute('data-entry-id') || '';

    if (actionTarget?.getAttribute('data-action') === 'inspect' && entryId)
    {
      selectEntry(state, entryId);
      render(state);
      return;
    }

    if (entryId && !actionTarget)
    {
      selectEntry(state, entryId);
      render(state);
    }
  });

  state.elements.page.addEventListener('change', async (event) => {
    const target = event.target instanceof Element ? event.target : null;
    const toggle = target?.closest('[data-action="toggle-curated"]');
    const card = target?.closest('[data-entry-id]');
    const entryId = card?.getAttribute('data-entry-id') || '';

    if (!toggle || !entryId || !(toggle instanceof state.windowRef.HTMLInputElement))
    {
      return;
    }

    await handleCuratedToggle(state, entryId, toggle.checked);
  });

  state.elements.page.addEventListener('click', (event) => {
    const button = event.target instanceof Element ? event.target.closest('[data-action="remove-stop"]') : null;
    const row = event.target instanceof Element ? event.target.closest('[data-stop-index]') : null;
    if (!button || !row)
    {
      return;
    }

    const rowIndex = Number.parseInt(row.getAttribute('data-stop-index') || '', 10);
    if (!Number.isInteger(rowIndex) || !state.draftStopRows[rowIndex])
    {
      return;
    }

    state.draftStopRows = state.draftStopRows.filter((_, index) => index !== rowIndex);
    syncDraftStopsFromRows(state);
    renderInspector(state);
  });
}

async function initializePalettePage(documentRef = document)
{
  const root = getPageRoot(documentRef);
  if (!root)
  {
    return;
  }

  const elements = getPageElements(root);
  validatePageElements(elements);

  const state = {
    api: await createApi(),
    documentRef,
    elements,
    windowRef: documentRef.defaultView ?? window,
    savedPalettes: [],
    builtInPalettes: [],
    curation: { schemaVersion: 1, curatedSavedPaletteIds: [], curatedBuiltInPaletteIds: [] },
    viewModel: buildPaletteManagementViewModel(),
    selectedEntryId: '',
    editorMode: 'create',
    draft: createStoppedPaletteDraft(),
    draftStopRows: buildStopRowsFromStops(createStoppedPaletteDraft().stops),
    notice: '',
    error: '',
  };

  const cachedSnapshot = readCachedPaletteManagementSnapshot();
  if (cachedSnapshot)
  {
    applyCachedSnapshot(state, cachedSnapshot);
    state.notice = 'Hydrated saved palettes from browser cache before live refresh.';
  }

  wireEvents(state);
  render(state);

  try
  {
    const liveSnapshot = await refreshFromDevice(state);
    if (liveSnapshot.issues.length > 0)
    {
      state.notice = liveSnapshot.issues.join(' ');
    }
  }
  catch (error)
  {
    state.error = error instanceof Error ? error.message : 'Unable to load palette management data.';
  }

  render(state);
}

initializePalettePage();