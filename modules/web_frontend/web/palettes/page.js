import '@shell/styles.css';
import '@modules/web_frontend/palettes/page.css';

import { createApi } from '@shell/api/http-api.js';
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
    curatedCount: qs(root, '[data-summary="curated"]'),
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
    keyInput: qs(root, '[data-field="id"]'),
    stopsInput: qs(root, '[data-field="stops"]'),
    curatedInput: qs(root, '[data-field="curated"]'),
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
  setText(state.elements.curatedCount, String(state.viewModel.curatedCount));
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
      kindChip.textContent = entry.kind === 'saved' ? 'Stopped' : 'Animated';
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
    'No saved stopped palettes yet. Add one to start building the curated palette set.'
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

  setText(state.elements.inspectorTitle, isEditing ? selected.displayName : 'Create a stopped palette');
  setText(
    state.elements.inspectorSubtitle,
    isEditing
      ? 'Stopped palettes save through the presets store. Their curation flag controls whether Home can surface them later.'
      : 'Author a saved stopped palette with explicit stops. Live preview or apply wiring lands separately from this management screen.'
  );
  state.elements.inspectorStateChip.dataset.tone = 'saved';
  state.elements.inspectorStateChip.textContent = 'Stopped palette';

  state.elements.nameInput.value = state.draft.displayName;
  state.elements.keyInput.value = state.draft.id;
  state.elements.stopsInput.value = state.draft.stops;
  state.elements.curatedInput.checked = Boolean(state.draft.curated);
  updatePreview(state.elements.preview, buildPaletteGradient(state.draft.stops));

  const parsed = parsePaletteStops(state.draft.stops);
  setText(
    state.elements.stopsHint,
    parsed.ok
      ? `${parsed.stops.length} stop${parsed.stops.length === 1 ? '' : 's'} • ${parsed.normalized}`
      : parsed.error
  );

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
    'Built-in animated palettes come from the startup-owned palette catalog. They are browseable and curatable here, but not editable presets-store records.'
  );
  state.elements.inspectorStateChip.dataset.tone = 'builtin';
  state.elements.inspectorStateChip.textContent = 'Animated catalog';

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
  setText(state.elements.inspectorSubtitle, 'Saved stopped palettes are editable here. Built-in animated palettes are browseable and curatable only.');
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
      ? `${entry.displayName} is now curated for Home.`
      : `${entry.displayName} was removed from the curated palette set.`;
    state.error = '';
  }
  catch (error)
  {
    state.error = error instanceof Error ? error.message : 'Unable to update palette curation.';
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
  const payload = buildStoppedPaletteRecordPayload(state.draft);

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
    if (!(target instanceof state.windowRef.HTMLInputElement) && !(target instanceof state.windowRef.HTMLTextAreaElement))
    {
      return;
    }

    if (target === state.elements.nameInput)
    {
      state.draft = { ...state.draft, displayName: target.value };
    }
    else if (target === state.elements.keyInput)
    {
      state.draft = { ...state.draft, id: target.value };
    }
    else if (target === state.elements.stopsInput)
    {
      state.draft = { ...state.draft, stops: target.value };
    }

    renderInspector(state);
  });

  state.elements.form.addEventListener('change', (event) => {
    const target = event.target;
    if (target === state.elements.curatedInput)
    {
      state.draft = { ...state.draft, curated: Boolean(target.checked) };
      renderInspector(state);
    }
  });

  state.elements.reset.addEventListener('click', () => {
    const selected = getSelectedEntry(state);
    if (selected?.kind === 'saved')
    {
      state.draft = createStoppedPaletteDraftFromEntry(selected);
    }
    else
    {
      state.draft = createStoppedPaletteDraft();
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