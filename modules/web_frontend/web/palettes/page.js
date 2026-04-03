import '@shell/styles.css';
import '@modules/web_frontend/palettes/page.css';

import { createApi } from '@shell/api/index.js';
import {
  buildPaletteGradient,
  createDuplicateStoppedPaletteDraft,
  parsePaletteStops,
  suggestStoppedPaletteId,
  validateStoppedPaletteDraft,
} from '@modules/web_frontend/palettes/model.js';
import { savePaletteCuration } from '@modules/web_frontend/palettes/service.js';
import {
  buildNextPaletteCuration,
  createEmptyPaletteManagementViewModel,
  createPaletteManagementController,
  getSelectedPaletteEntry,
} from '@modules/web_frontend/settings/palettes/workflow.js';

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
    duplicateReadonly: qs(root, '[data-action="duplicate-readonly"]'),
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

function getWorkflowState(state)
{
  return state.controller.state;
}

function getViewModel(state)
{
  return getWorkflowState(state).viewModel ?? createEmptyPaletteManagementViewModel();
}

function getSelectedEntry(state)
{
  const workflowState = getWorkflowState(state);
  return getSelectedPaletteEntry(workflowState.snapshot, workflowState.selectionKey);
}

function clearFlash(state)
{
  state.flashNotice = '';
  state.flashError = '';
}

function syncStopRows(state)
{
  const workflowState = getWorkflowState(state);
  const nextStops = workflowState.draft?.stops || '';

  if (workflowState.mode === state.lastMode && nextStops === state.lastDraftStops)
  {
    return;
  }

  state.stopRows = buildStopRowsFromStops(nextStops);
  state.lastDraftStops = nextStops;
  state.lastMode = workflowState.mode;
}

function buildDraftKeyLabel(state, currentId = '')
{
  const draft = getWorkflowState(state).draft;
  const existingEntries = currentId
    ? getViewModel(state).savedPalettes.filter((entry) => entry.id !== currentId)
    : getViewModel(state).savedPalettes;
  const suggested = suggestStoppedPaletteId(draft?.displayName, existingEntries, currentId);
  if (draft?.id)
  {
    return draft.id;
  }

  return suggested || 'Generated on save';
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

function updateStopRows(state, update)
{
  const nextRows = typeof update === 'function'
    ? update(state.stopRows.map((row) => ({ ...row })))
    : Array.isArray(update)
      ? update
      : state.stopRows;
  const nextStops = serializeStopRows(nextRows);

  state.stopRows = nextRows;
  state.lastDraftStops = nextStops;
  clearFlash(state);
  state.controller.dispatch('patchDraft', { stops: nextStops });
}

function renderSummary(state)
{
  const workflowState = getWorkflowState(state);
  const viewModel = getViewModel(state);

  setText(state.elements.savedCount, String(viewModel.savedCount ?? 0));
  setText(state.elements.builtInCount, String(viewModel.builtInCount ?? 0));
  setText(state.elements.availableCount, String(viewModel.curatedCount ?? 0));
  setBanner(state.elements.notice, state.flashNotice || workflowState.notice);
  setBanner(state.elements.error, state.flashError || workflowState.error);
}

function renderPaletteCards(state, entries, targetList, emptyText)
{
  const workflowState = getWorkflowState(state);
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
    card.classList.toggle('is-selected', workflowState.selectionKey === entry.entryId);

    setText(qs(card, '[data-field="title"]'), entry.displayName);
    setText(qs(card, '[data-field="key"]'), entry.id);
    setText(qs(card, '[data-field="summary"]'), entry.summary || (entry.kind === 'saved' ? 'Stopped palette' : 'Animated palette'));

    const kindChip = qs(card, '[data-field="kind-chip"]');
    if (kindChip)
    {
      kindChip.dataset.kind = entry.kind;
      kindChip.textContent = entry.kind === 'saved' ? 'Saved' : 'Animated';
    }

    const curatedChip = qs(card, '[data-field="curated-chip"]');
    if (curatedChip)
    {
      curatedChip.hidden = !entry.curated;
    }

    updatePreview(qs(card, '[data-field="preview"]'), entry.gradient, entry.kind === 'builtin');
    targetList.appendChild(card);
  }
}

function renderInspectorHeader(state)
{
  const workflowState = getWorkflowState(state);
  const selectedEntry = getSelectedEntry(state);

  if (workflowState.mode === 'empty')
  {
    setText(state.elements.inspectorTitle, 'Select a palette');
    setText(state.elements.inspectorSubtitle, 'Choose a saved or animated entry, or start a new draft.');
    state.elements.inspectorStateChip.dataset.tone = 'empty';
    state.elements.inspectorStateChip.textContent = 'Empty';
    return;
  }

  if (workflowState.mode === 'readonly' && selectedEntry)
  {
    setText(state.elements.inspectorTitle, selectedEntry.displayName);
    setText(state.elements.inspectorSubtitle, 'Animated entries stay read-only here. Copy one into a saved draft to customize it.');
    state.elements.inspectorStateChip.dataset.tone = 'builtin';
    state.elements.inspectorStateChip.textContent = 'Animated';
    return;
  }

  const isEditing = workflowState.mode === 'edit' && Boolean(selectedEntry);
  setText(state.elements.inspectorTitle, isEditing ? selectedEntry.displayName : 'New palette');
  setText(
    state.elements.inspectorSubtitle,
    isEditing
      ? 'Edit stops and availability, then save the updated stopped palette.'
      : 'Build a stopped palette draft and save it into the presets store.'
  );
  state.elements.inspectorStateChip.dataset.tone = isEditing ? 'saved' : 'draft';
  state.elements.inspectorStateChip.textContent = isEditing ? 'Saved' : 'New draft';
}

function renderStopRows(state)
{
  const workflowState = getWorkflowState(state);
  state.elements.stopList.replaceChildren();

  if (workflowState.mode !== 'create' && workflowState.mode !== 'edit')
  {
    return;
  }

  state.stopRows.forEach((stop, index) => {
    const row = cloneTemplate(state.documentRef, 'palette-stop-template');
    if (!row)
    {
      return;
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
      removeButton.hidden = state.stopRows.length <= 1;
    }

    state.elements.stopList.appendChild(row);
  });
}

function renderEditableInspector(state)
{
  const workflowState = getWorkflowState(state);
  const selectedEntry = getSelectedEntry(state);
  const draft = workflowState.draft;
  const isEditing = workflowState.mode === 'edit' && Boolean(selectedEntry);

  state.elements.form.hidden = !(workflowState.mode === 'create' || workflowState.mode === 'edit');
  if (state.elements.form.hidden)
  {
    return;
  }

  state.elements.nameInput.value = draft?.displayName || '';
  state.elements.availableInput.checked = Boolean(draft?.curated);
  setText(state.elements.draftKey, buildDraftKeyLabel(state, isEditing ? selectedEntry.id : ''));

  const parsed = parsePaletteStops(draft?.stops || '');
  updatePreview(state.elements.preview, buildPaletteGradient(draft?.stops || ''));
  setText(
    state.elements.stopsHint,
    parsed.ok
      ? `${parsed.stops.length} stop${parsed.stops.length === 1 ? '' : 's'} • ${parsed.normalized}`
      : parsed.error
  );

  renderStopRows(state);
  state.elements.duplicate.hidden = !isEditing;
  state.elements.remove.hidden = !isEditing;
}

function renderReadonlyInspector(state)
{
  const workflowState = getWorkflowState(state);
  const selectedEntry = getSelectedEntry(state);
  state.elements.readonlyPanel.hidden = workflowState.mode !== 'readonly' || !selectedEntry;

  if (state.elements.readonlyPanel.hidden)
  {
    return;
  }

  setText(state.elements.readonlyName, selectedEntry.displayName);
  setText(state.elements.readonlyKey, selectedEntry.id);
  setText(state.elements.readonlySummary, selectedEntry.summary || 'Animated palette');
  state.elements.readonlyCurated.checked = Boolean(selectedEntry.curated);
  updatePreview(state.elements.readonlyPreview, selectedEntry.gradient, true);

  state.elements.readonlyParameters.replaceChildren();
  if (Array.isArray(selectedEntry.parameters) && selectedEntry.parameters.length > 0)
  {
    selectedEntry.parameters.forEach((parameter) => {
      const item = state.documentRef.createElement('li');
      item.textContent = `${parameter.displayName || parameter.id || 'Parameter'} · ${parameter.type || 'value'}`;
      state.elements.readonlyParameters.appendChild(item);
    });
  }
  else
  {
    const item = state.documentRef.createElement('li');
    item.textContent = 'This animated palette does not expose runtime parameters.';
    state.elements.readonlyParameters.appendChild(item);
  }
}

function renderInspector(state)
{
  const workflowState = getWorkflowState(state);
  renderInspectorHeader(state);

  state.elements.emptyEditor.hidden = workflowState.mode !== 'empty';
  state.elements.form.hidden = true;
  state.elements.readonlyPanel.hidden = true;

  if (workflowState.mode === 'create' || workflowState.mode === 'edit')
  {
    renderEditableInspector(state);
    return;
  }

  if (workflowState.mode === 'readonly')
  {
    renderReadonlyInspector(state);
  }
}

function render(state)
{
  syncStopRows(state);
  renderSummary(state);
  renderPaletteCards(state, getViewModel(state).savedPalettes, state.elements.savedList, 'No saved palettes yet. Add one to start curating stopped palettes.');
  renderPaletteCards(state, getViewModel(state).builtInPalettes, state.elements.builtInList, 'No animated palette catalog entries are available right now.');
  renderInspector(state);
}

async function updateSelectedAvailability(state, curated)
{
  const workflowState = getWorkflowState(state);
  const selectedEntry = getSelectedEntry(state);
  if (!selectedEntry)
  {
    return;
  }

  try
  {
    clearFlash(state);
    await savePaletteCuration(
      state.api,
      buildNextPaletteCuration(workflowState.snapshot?.curation, selectedEntry, curated)
    );
    state.flashNotice = curated
      ? `Made '${selectedEntry.displayName}' available on Home.`
      : `Removed '${selectedEntry.displayName}' from Home availability.`;
    await state.controller.dispatch('loadSnapshot', { reason: 'curation' });
  }
  catch (error)
  {
    state.flashError = error instanceof Error ? error.message : 'Unable to update palette availability.';
  }

  render(state);
}

function bindEvents(state)
{
  state.elements.startCreate.addEventListener('click', () => {
    clearFlash(state);
    state.controller.dispatch('startCreate');
  });

  state.elements.refresh.addEventListener('click', async () => {
    clearFlash(state);
    await state.controller.dispatch('loadSnapshot', { reason: 'manual' });
  });

  state.elements.form.addEventListener('submit', async (event) => {
    event.preventDefault();
    const draft = getWorkflowState(state).draft;
    const validationError = validateStoppedPaletteDraft(draft);
    if (validationError)
    {
      clearFlash(state);
      state.flashError = validationError;
      render(state);
      return;
    }

    clearFlash(state);
    await state.controller.dispatch('saveDraft');
  });

  state.elements.nameInput.addEventListener('input', (event) => {
    clearFlash(state);
    state.controller.dispatch('patchDraft', { displayName: event.target.value });
  });

  state.elements.availableInput.addEventListener('change', (event) => {
    clearFlash(state);
    state.controller.dispatch('patchDraft', { curated: event.target.checked });
  });

  state.elements.addStop.addEventListener('click', () => {
    updateStopRows(state, (stopRows) => [...stopRows, createNextStopRow(stopRows)]);
  });

  state.elements.stopList.addEventListener('input', (event) => {
    if (!(event.target instanceof Element))
    {
      return;
    }

    const row = event.target.closest('[data-stop-index]');
    if (!(row instanceof HTMLElement))
    {
      return;
    }

    const rowIndex = Number.parseInt(row.dataset.stopIndex || '-1', 10);
    if (!Number.isInteger(rowIndex) || rowIndex < 0)
    {
      return;
    }

    const field = event.target.getAttribute('data-stop-field');
    if (!field)
    {
      return;
    }

    updateStopRows(state, (stopRows) => stopRows.map((stop, index) => {
      if (index !== rowIndex)
      {
        return stop;
      }

      if (field === 'color-picker')
      {
        return { ...stop, color: normalizeStopRowColor(event.target.value) };
      }

      if (field === 'color')
      {
        return { ...stop, color: normalizeStopRowColor(event.target.value) };
      }

      return { ...stop, index: String(event.target.value || '').trim() };
    }));
  });

  state.elements.stopList.addEventListener('click', (event) => {
    if (!(event.target instanceof Element))
    {
      return;
    }

    const removeButton = event.target.closest('[data-action="remove-stop"]');
    if (!(removeButton instanceof HTMLElement))
    {
      return;
    }

    const row = removeButton.closest('[data-stop-index]');
    if (!(row instanceof HTMLElement))
    {
      return;
    }

    const rowIndex = Number.parseInt(row.dataset.stopIndex || '-1', 10);
    if (!Number.isInteger(rowIndex) || rowIndex < 0)
    {
      return;
    }

    updateStopRows(state, (stopRows) => {
      const nextRows = stopRows.filter((_, index) => index !== rowIndex);
      return nextRows.length > 0 ? nextRows : defaultStopRows();
    });
  });

  state.elements.reset.addEventListener('click', () => {
    clearFlash(state);
    state.controller.dispatch('resetDraft');
  });

  state.elements.duplicate.addEventListener('click', () => {
    const selectedEntry = getSelectedEntry(state);
    if (!selectedEntry)
    {
      return;
    }

    clearFlash(state);
    state.controller.dispatch('startCreate', {
      seed: createDuplicateStoppedPaletteDraft(selectedEntry, getViewModel(state).savedPalettes),
    });
  });

  state.elements.duplicateReadonly.addEventListener('click', () => {
    const selectedEntry = getSelectedEntry(state);
    if (!selectedEntry)
    {
      return;
    }

    clearFlash(state);
    state.controller.dispatch('startCreate', {
      seed: createDuplicateStoppedPaletteDraft(selectedEntry, getViewModel(state).savedPalettes),
    });
  });

  state.elements.remove.addEventListener('click', async () => {
    const selectedEntry = getSelectedEntry(state);
    if (!selectedEntry)
    {
      return;
    }

    const confirmed = globalThis.confirm?.(`Delete palette '${selectedEntry.displayName || selectedEntry.id}'?`);
    if (confirmed === false)
    {
      return;
    }

    clearFlash(state);
    await state.controller.dispatch('deleteSelection');
  });

  state.elements.readonlyCurated.addEventListener('change', async (event) => {
    await updateSelectedAvailability(state, event.target.checked);
  });

  state.elements.page.addEventListener('click', (event) => {
    if (!(event.target instanceof Element))
    {
      return;
    }

    const inspectButton = event.target.closest('[data-action="inspect"]');
    if (!(inspectButton instanceof HTMLElement))
    {
      return;
    }

    const card = inspectButton.closest('[data-entry-id]');
    const entryId = card?.getAttribute('data-entry-id') || '';
    if (entryId)
    {
      clearFlash(state);
      state.controller.dispatch('selectEntry', { selectionKey: entryId });
    }
  });
}

async function initializePalettePage(documentRef = document)
{
  const root = getPageRoot(documentRef);
  if (!root)
  {
    return;
  }

  root.setAttribute('aria-busy', 'true');

  const elements = getPageElements(root);
  validatePageElements(elements);

  const api = await createApi();
  const controller = createPaletteManagementController(api);
  const state = {
    root,
    documentRef,
    elements,
    api,
    controller,
    flashNotice: '',
    flashError: '',
    stopRows: defaultStopRows(),
    lastDraftStops: '',
    lastMode: '',
  };

  controller.store.addStartListener(() => render(state));
  controller.store.addListener(() => render(state));

  bindEvents(state);
  render(state);
  await controller.dispatch('hydrateFromCache');
  await controller.dispatch('loadSnapshot');
  render(state);
  root.removeAttribute('aria-busy');
}

initializePalettePage();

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