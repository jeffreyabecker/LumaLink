import '@shell/styles.css';
import '@modules/web_frontend/segments/page.css';

import { createApi } from '@shell/api/index.js';
import {
  buildSegmentDefinitionPayload,
  createDuplicateSegmentDraft,
  createSegmentDraft,
  createSegmentDraftFromEntry,
  validateSegmentDraft,
} from '@modules/web_frontend/segments/model.js';
import {
  loadSegmentManagementSnapshot,
  removeSegmentDefinition,
  saveSegmentDefinition,
  setSegmentActive,
} from '@modules/web_frontend/segments/service.js';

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
    page: qs(root, '[data-segments-page]'),
    hero: qs(root, '.segments-hero'),
    notice: qs(root, '[data-banner="notice"]'),
    error: qs(root, '[data-banner="error"]'),
    segmentsList: qs(root, '[data-region="segments-list"]'),
    startCreate: qs(root, '[data-action="start-create"]'),
    inspectorTitle: qs(root, '[data-inspector="title"]'),
    inspectorSubtitle: qs(root, '[data-inspector="subtitle"]'),
    form: qs(root, '[data-role="segment-form"]'),
    emptyEditor: qs(root, '[data-editor="empty"]'),
    titleInput: qs(root, '[data-field="title"]'),
    keyInput: qs(root, '[data-field="key"]'),
    runs: qs(root, '[data-region="runs"]'),
    addRun: qs(root, '[data-action="add-run"]'),
    save: qs(root, '[data-action="save"]'),
    reset: qs(root, '[data-action="reset"]'),
    duplicate: qs(root, '[data-action="duplicate"]'),
    remove: qs(root, '[data-action="remove"]'),
  };
}

function validatePageElements(elements)
{
  const requiredEntries = [
    ['page', elements.page],
    ['notice', elements.notice],
    ['error', elements.error],
    ['segmentsList', elements.segmentsList],
    ['startCreate', elements.startCreate],
    ['inspectorTitle', elements.inspectorTitle],
    ['inspectorSubtitle', elements.inspectorSubtitle],
    ['form', elements.form],
    ['emptyEditor', elements.emptyEditor],
    ['titleInput', elements.titleInput],
    ['keyInput', elements.keyInput],
    ['runs', elements.runs],
    ['addRun', elements.addRun],
    ['save', elements.save],
    ['reset', elements.reset],
    ['duplicate', elements.duplicate],
    ['remove', elements.remove],
  ];

  for (const [key, value] of requiredEntries)
  {
    if (!value)
    {
      throw new Error(`Segments page is missing required element '${key}'.`);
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

function getSelectedEntry(state)
{
  if (!state.selectedSegmentKey)
  {
    return null;
  }

  return state.viewModel.segments.find((segment) => segment.key === state.selectedSegmentKey) ?? null;
}

function enterCreateMode(state)
{
  state.selectedSegmentKey = null;
  state.editorMode = 'create';
  state.draft = createSegmentDraft(state.viewModel.outputs);
  state.notice = '';
  state.error = '';
}

function selectSegment(state, segmentKey)
{
  const selected = state.viewModel.segments.find((segment) => segment.key === segmentKey) ?? null;
  if (!selected)
  {
    return;
  }

  state.selectedSegmentKey = selected.key;
  state.editorMode = 'edit';
  state.draft = createSegmentDraftFromEntry(selected, state.viewModel.outputs);
  state.notice = '';
  state.error = '';
}

function syncDraftField(state, field, value)
{
  state.draft = {
    ...state.draft,
    [field]: value,
  };
}

function syncRunField(state, index, field, value)
{
  state.draft = {
    ...state.draft,
    runs: state.draft.runs.map((run, runIndex) => {
      if (runIndex !== index)
      {
        return run;
      }

      return {
        ...run,
        [field]: field === 'outputKey' ? value : Number(value),
      };
    }),
  };
}

function addRun(state)
{
  const nextRun = {
    outputKey: state.viewModel.outputs[0]?.id || '',
    pixelStart: 0,
    pixelLength: state.viewModel.outputs[0]?.length || 1,
  };

  state.draft = {
    ...state.draft,
    runs: [...state.draft.runs, nextRun],
  };
}

function removeRun(state, index)
{
  const nextRuns = state.draft.runs.filter((_, runIndex) => runIndex !== index);
  state.draft = {
    ...state.draft,
    runs: nextRuns.length > 0 ? nextRuns : [{ outputKey: state.viewModel.outputs[0]?.id || '', pixelStart: 0, pixelLength: 1 }],
  };
}

function renderEmptyState(documentRef, text)
{
  const empty = cloneTemplate(documentRef, 'segments-empty-template');
  if (!empty)
  {
    return null;
  }

  empty.textContent = text;
  return empty;
}

function renderSummary(state)
{
  if (state.elements.hero)
  {
    state.elements.hero.hidden = true;
  }

  setBanner(state.elements.notice, state.notice);
  setBanner(state.elements.error, state.error);
}

function renderSegmentsList(state)
{
  const { documentRef, elements } = state;
  elements.segmentsList.replaceChildren();

  if (state.viewModel.segments.length === 0)
  {
    const empty = renderEmptyState(documentRef, 'No segment definitions exist yet. Add a segment to curate the library and active render set.');
    if (empty)
    {
      elements.segmentsList.appendChild(empty);
    }
    return;
  }

  for (const segment of state.viewModel.segments)
  {
    const card = cloneTemplate(documentRef, 'segments-card-template');
    if (!card)
    {
      continue;
    }

    card.dataset.segmentKey = segment.key;
    card.classList.toggle('is-selected', state.selectedSegmentKey === segment.key);

    const checkbox = qs(card, '[data-action="toggle-active"]');
    if (checkbox)
    {
      checkbox.checked = segment.renderState.active;
    }

    setText(qs(card, '[data-field="title"]'), segment.title);
    setText(qs(card, '[data-field="key"]'), segment.key);
    setText(qs(card, '[data-field="outputs"]'), segment.definition.outputSummary);
    setText(qs(card, '[data-field="coverage"]'), segment.definition.coverageSummary);
    setText(qs(card, '[data-field="active-summary"]'), segment.renderState.summary);

    const warnings = qs(card, '[data-field="warnings"]');
    if (warnings)
    {
      warnings.hidden = segment.definition.outputWarnings.length === 0;
      warnings.replaceChildren(...segment.definition.outputWarnings.map((warning) => {
        const warningElement = documentRef.createElement('p');
        warningElement.className = 'segments-error';
        warningElement.textContent = warning;
        return warningElement;
      }));
    }

    elements.segmentsList.appendChild(card);
  }
}

function renderRunOptions(state, select, selectedValue)
{
  select.replaceChildren();

  for (const output of state.viewModel.outputs)
  {
    const option = state.documentRef.createElement('option');
    option.value = output.id;
    option.textContent = output.length ? `${output.title} (${output.length}px)` : output.title;
    option.selected = output.id === selectedValue;
    select.appendChild(option);
  }

  if (selectedValue && !state.viewModel.outputs.some((output) => output.id === selectedValue))
  {
    const option = state.documentRef.createElement('option');
    option.value = selectedValue;
    option.textContent = `${selectedValue} (unavailable)`;
    option.selected = true;
    select.appendChild(option);
  }
}

function renderInspector(state)
{
  const selectedEntry = getSelectedEntry(state);
  const isEditing = state.editorMode === 'edit' && Boolean(selectedEntry);

  state.elements.form.hidden = !state.draft;
  state.elements.emptyEditor.hidden = Boolean(state.draft);

  if (!state.draft)
  {
    state.elements.inspectorTitle.textContent = 'Select a segment';
    state.elements.inspectorSubtitle.textContent = 'Choose a library entry or start a new definition.';
    return;
  }

  state.elements.inspectorTitle.textContent = isEditing ? `Edit ${selectedEntry.title}` : 'Create segment';
  state.elements.inspectorSubtitle.textContent = 'Definition edits save to the catalog immediately. Active means the definition has a corresponding render-state entry.';

  state.elements.titleInput.value = state.draft.title;
  state.elements.keyInput.value = state.draft.segmentKey;
  state.elements.keyInput.readOnly = isEditing;

  state.elements.runs.replaceChildren();
  for (const [index, run] of state.draft.runs.entries())
  {
    const row = cloneTemplate(state.documentRef, 'segments-run-template');
    if (!row)
    {
      continue;
    }

    row.dataset.runIndex = String(index);
    const outputSelect = qs(row, '[data-run-field="outputKey"]');
    const startInput = qs(row, '[data-run-field="pixelStart"]');
    const lengthInput = qs(row, '[data-run-field="pixelLength"]');
    const removeButton = qs(row, '[data-action="remove-run"]');

    if (outputSelect)
    {
      renderRunOptions(state, outputSelect, run.outputKey);
    }
    if (startInput)
    {
      startInput.value = String(run.pixelStart);
    }
    if (lengthInput)
    {
      lengthInput.value = String(run.pixelLength);
    }
    if (removeButton)
    {
      removeButton.disabled = state.draft.runs.length <= 1;
    }

    state.elements.runs.appendChild(row);
  }

  state.elements.addRun.disabled = state.viewModel.outputs.length === 0;
  state.elements.save.disabled = state.viewModel.outputs.length === 0;
  state.elements.reset.disabled = false;
  state.elements.duplicate.disabled = !selectedEntry;
  state.elements.remove.disabled = !selectedEntry;
}

function render(state)
{
  renderSummary(state);
  renderSegmentsList(state);
  renderInspector(state);
}

async function refreshState(state)
{
  state.snapshots = await loadSegmentManagementSnapshot(state.api);

  const nextViewModel = state.snapshots?.viewModel ?? {};
  state.viewModel = {
    outputs: Array.isArray(nextViewModel.outputs) ? nextViewModel.outputs : [],
    segments: Array.isArray(nextViewModel.segments) ? nextViewModel.segments : [],
  };

  if (state.selectedSegmentKey && !state.viewModel.segments.some((segment) => segment.key === state.selectedSegmentKey))
  {
    state.selectedSegmentKey = null;
  }

  if (state.editorMode === 'edit' && state.selectedSegmentKey)
  {
    const selectedEntry = getSelectedEntry(state);
    state.draft = selectedEntry ? createSegmentDraftFromEntry(selectedEntry, state.viewModel.outputs) : null;
  }
  else if (!state.draft && state.viewModel.segments[0])
  {
    selectSegment(state, state.viewModel.segments[0].key);
  }
}

async function stageActivation(state, segmentKey, active)
{
  try
  {
    await setSegmentActive(state.api, segmentKey, active);
    state.notice = active
      ? `Activated ${segmentKey}.`
      : `Deactivated ${segmentKey}.`;
    state.error = '';
    await refreshState(state);
    render(state);
  }
  catch (error)
  {
    state.error = error instanceof Error ? error.message : 'Segment activation change failed.';
    state.notice = '';
    render(state);
  }
}

async function saveDefinition(state)
{
  const validationError = validateSegmentDraft(state.draft);
  if (validationError)
  {
    state.error = validationError;
    state.notice = '';
    render(state);
    return;
  }

  try
  {
    const payload = buildSegmentDefinitionPayload(state.draft);
    await saveSegmentDefinition(state.api, payload);
    state.notice = state.editorMode === 'edit'
      ? `Saved segment definition ${payload.segment.segmentKey}.`
      : `Created segment definition ${payload.segment.segmentKey}.`;
    state.error = '';
    state.selectedSegmentKey = payload.segment.segmentKey;
    state.editorMode = 'edit';
    await refreshState(state);
    render(state);
  }
  catch (error)
  {
    state.error = error instanceof Error ? error.message : 'Segment definition save failed.';
    state.notice = '';
    render(state);
  }
}

async function removeDefinition(state)
{
  const selectedEntry = getSelectedEntry(state);
  if (!selectedEntry)
  {
    return;
  }

  const confirmed = globalThis.confirm?.(
    `Delete segment definition '${selectedEntry.key}'? This also removes any committed active render-state entry for the same key.`
  );
  if (confirmed === false)
  {
    return;
  }

  try
  {
    await removeSegmentDefinition(state.api, selectedEntry.key);
    state.notice = `Deleted segment definition ${selectedEntry.key}.`;
    state.error = '';
    state.selectedSegmentKey = null;
    state.draft = null;
    state.editorMode = 'edit';
    await refreshState(state);
    render(state);
  }
  catch (error)
  {
    state.error = error instanceof Error ? error.message : 'Segment definition remove failed.';
    state.notice = '';
    render(state);
  }
}

function resetInspector(state)
{
  if (state.editorMode === 'edit')
  {
    const selectedEntry = getSelectedEntry(state);
    state.draft = selectedEntry ? createSegmentDraftFromEntry(selectedEntry, state.viewModel.outputs) : null;
  }
  else
  {
    state.draft = createSegmentDraft(state.viewModel.outputs);
  }

  state.notice = '';
  state.error = '';
  render(state);
}

function duplicateSelection(state)
{
  const selectedEntry = getSelectedEntry(state);
  if (!selectedEntry)
  {
    return;
  }

  state.editorMode = 'create';
  state.draft = createDuplicateSegmentDraft(selectedEntry, state.viewModel.segments, state.viewModel.outputs);
  state.notice = `Prepared duplicate draft for ${selectedEntry.key}.`;
  state.error = '';
  render(state);
}

function wireEvents(state)
{
  state.elements.startCreate.addEventListener('click', () => {
    enterCreateMode(state);
    render(state);
  });

  state.elements.segmentsList.addEventListener('click', (event) => {
    const target = event.target;
    if (!(target instanceof HTMLElement))
    {
      return;
    }

    const card = target.closest('[data-segment-key]');
    const segmentKey = card?.getAttribute('data-segment-key');
    if (!segmentKey)
    {
      return;
    }

    if (target.matches('[data-action="inspect"]'))
    {
      selectSegment(state, segmentKey);
      render(state);
      return;
    }

    if (target.matches('[data-action="toggle-active"]'))
    {
      const checkbox = target;
      void stageActivation(state, segmentKey, Boolean(checkbox.checked));
      return;
    }

    selectSegment(state, segmentKey);
    render(state);
  });

  state.elements.form.addEventListener('submit', (event) => {
    event.preventDefault();
    void saveDefinition(state);
  });

  state.elements.titleInput.addEventListener('input', (event) => {
    syncDraftField(state, 'title', event.target.value);
  });

  state.elements.keyInput.addEventListener('input', (event) => {
    syncDraftField(state, 'segmentKey', event.target.value);
  });

  state.elements.addRun.addEventListener('click', () => {
    addRun(state);
    render(state);
  });

  state.elements.runs.addEventListener('input', (event) => {
    const target = event.target;
    if (!(target instanceof HTMLElement))
    {
      return;
    }

    const row = target.closest('[data-run-index]');
    const runIndex = Number(row?.getAttribute('data-run-index'));
    if (!Number.isInteger(runIndex))
    {
      return;
    }

    if (target.matches('[data-run-field="outputKey"]'))
    {
      syncRunField(state, runIndex, 'outputKey', target.value);
    }
    else if (target.matches('[data-run-field="pixelStart"]'))
    {
      syncRunField(state, runIndex, 'pixelStart', target.value);
    }
    else if (target.matches('[data-run-field="pixelLength"]'))
    {
      syncRunField(state, runIndex, 'pixelLength', target.value);
    }
  });

  state.elements.runs.addEventListener('click', (event) => {
    const target = event.target;
    if (!(target instanceof HTMLElement) || !target.matches('[data-action="remove-run"]'))
    {
      return;
    }

    const row = target.closest('[data-run-index]');
    const runIndex = Number(row?.getAttribute('data-run-index'));
    if (!Number.isInteger(runIndex))
    {
      return;
    }

    removeRun(state, runIndex);
    render(state);
  });

  state.elements.reset.addEventListener('click', () => {
    resetInspector(state);
  });

  state.elements.duplicate.addEventListener('click', () => {
    duplicateSelection(state);
  });

  state.elements.remove.addEventListener('click', () => {
    void removeDefinition(state);
  });
}

async function bootstrap(documentRef = document)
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
    snapshots: {
      overviewSnapshot: { segments: [] },
      outputsSnapshot: { outputs: [] },
    },
    viewModel: {
      outputs: [],
      segments: [],
    },
    draft: null,
    editorMode: 'edit',
    selectedSegmentKey: null,
    notice: '',
    error: '',
  };

  wireEvents(state);
  await refreshState(state);
  render(state);
  elements.page.hidden = false;
}

void bootstrap();