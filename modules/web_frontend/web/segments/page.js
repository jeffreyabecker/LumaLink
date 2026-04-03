import '@shell/styles.css';
import '@modules/web_frontend/segments/page.css';

import { createApi } from '@shell/api/index.js';
import {
  createDuplicateSegmentDraft,
  validateSegmentDraft,
} from '@modules/web_frontend/segments/model.js';
import { setSegmentActive } from '@modules/web_frontend/segments/service.js';
import {
  createEmptySegmentManagementViewModel,
  createSegmentManagementController,
  getSelectedSegmentEntry,
} from '@modules/web_frontend/settings/segments/workflow.js';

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

function getWorkflowState(state)
{
  return state.controller.state;
}

function getViewModel(state)
{
  return getWorkflowState(state).viewModel ?? createEmptySegmentManagementViewModel();
}

function getSelectedEntry(state)
{
  const workflowState = getWorkflowState(state);
  return getSelectedSegmentEntry(workflowState.snapshot, workflowState.selectionKey);
}

function clearFlash(state)
{
  state.flashNotice = '';
  state.flashError = '';
}

function buildDefaultRun(state)
{
  const output = getViewModel(state).outputs[0] || {};
  return {
    outputKey: output.id || '',
    pixelStart: 0,
    pixelLength: output.length || 1,
  };
}

function patchRuns(state, update)
{
  const draft = getWorkflowState(state).draft;
  if (!draft)
  {
    return;
  }

  const nextRuns = typeof update === 'function'
    ? update(draft.runs.map((run) => ({ ...run })))
    : Array.isArray(update)
      ? update
      : draft.runs;

  clearFlash(state);
  state.controller.dispatch('patchDraft', {
    runs: nextRuns.length > 0 ? nextRuns : [buildDefaultRun(state)],
  });
}

function renderSummary(state)
{
  const workflowState = getWorkflowState(state);
  setBanner(state.elements.notice, state.flashNotice || workflowState.notice);
  setBanner(state.elements.error, state.flashError || workflowState.error);
}

function renderSegmentsList(state)
{
  const workflowState = getWorkflowState(state);
  const viewModel = getViewModel(state);
  state.elements.segmentsList.replaceChildren();

  if (viewModel.segments.length === 0)
  {
    const empty = renderEmptyState(state.documentRef, 'No segment definitions exist yet. Add one to build the library and active render set.');
    if (empty)
    {
      state.elements.segmentsList.appendChild(empty);
    }
    return;
  }

  viewModel.segments.forEach((segment) => {
    const card = cloneTemplate(state.documentRef, 'segments-card-template');
    if (!card)
    {
      return;
    }

    card.dataset.segmentKey = segment.key;
    card.classList.toggle('is-selected', workflowState.selectionKey === segment.key);

    const checkbox = qs(card, '[data-action="toggle-active"]');
    if (checkbox)
    {
      checkbox.checked = Boolean(segment.renderState.active);
    }

    setText(qs(card, '[data-field="title"]'), segment.title);
    setText(qs(card, '[data-field="key"]'), segment.key);
    setText(qs(card, '[data-field="summary"]'), segment.definition.outputSummary || 'No output runs assigned.');
    setText(qs(card, '[data-field="active-summary"]'), segment.renderState.summary || 'Inactive');
    setText(qs(card, '[data-field="coverage-chip"]'), segment.definition.coverageSummary || 'Coverage unavailable');

    const warningsChip = qs(card, '[data-field="warnings-chip"]');
    if (warningsChip)
    {
      const warningCount = Array.isArray(segment.definition.outputWarnings) ? segment.definition.outputWarnings.length : 0;
      warningsChip.hidden = warningCount === 0;
      warningsChip.textContent = `${warningCount} warning${warningCount === 1 ? '' : 's'}`;
    }

    state.elements.segmentsList.appendChild(card);
  });
}

function renderRunOptions(state, selectElement, selectedValue)
{
  const viewModel = getViewModel(state);
  selectElement.replaceChildren();

  viewModel.outputs.forEach((output) => {
    const option = state.documentRef.createElement('option');
    option.value = output.id;
    option.textContent = output.length ? `${output.title} (${output.length}px)` : output.title;
    option.selected = output.id === selectedValue;
    selectElement.appendChild(option);
  });

  if (selectedValue && !viewModel.outputs.some((output) => output.id === selectedValue))
  {
    const option = state.documentRef.createElement('option');
    option.value = selectedValue;
    option.textContent = `${selectedValue} (unavailable)`;
    option.selected = true;
    selectElement.appendChild(option);
  }
}

function renderInspector(state)
{
  const workflowState = getWorkflowState(state);
  const selectedEntry = getSelectedEntry(state);
  const isEditing = workflowState.mode === 'edit' && Boolean(selectedEntry);

  state.elements.emptyEditor.hidden = workflowState.mode !== 'empty';
  state.elements.form.hidden = !(workflowState.mode === 'create' || workflowState.mode === 'edit');

  if (workflowState.mode === 'empty')
  {
    setText(state.elements.inspectorTitle, 'Select a segment');
    setText(state.elements.inspectorSubtitle, 'Choose a library entry or start a new definition.');
    return;
  }

  const draft = workflowState.draft;
  setText(state.elements.inspectorTitle, isEditing ? selectedEntry.title : 'New segment');
  setText(
    state.elements.inspectorSubtitle,
    isEditing
      ? 'Definition edits save to the catalog immediately. Active stays controlled from the library list.'
      : 'Create a definition first, then activate it from the library list when needed.'
  );

  state.elements.titleInput.value = draft?.title || '';
  state.elements.keyInput.value = draft?.segmentKey || '';
  state.elements.keyInput.readOnly = isEditing;
  state.elements.runs.replaceChildren();

  draft?.runs?.forEach((run, index) => {
    const row = cloneTemplate(state.documentRef, 'segments-run-template');
    if (!row)
    {
      return;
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
      removeButton.disabled = draft.runs.length <= 1;
    }

    state.elements.runs.appendChild(row);
  });

  state.elements.addRun.disabled = getViewModel(state).outputs.length === 0;
  state.elements.save.disabled = getViewModel(state).outputs.length === 0;
  state.elements.duplicate.hidden = !isEditing;
  state.elements.remove.hidden = !isEditing;
}

function render(state)
{
  renderSummary(state);
  renderSegmentsList(state);
  renderInspector(state);
}

async function updateActivation(state, segmentKey, active)
{
  try
  {
    clearFlash(state);
    await setSegmentActive(state.api, segmentKey, active);
    state.flashNotice = active
      ? `Activated ${segmentKey}.`
      : `Deactivated ${segmentKey}.`;
    await state.controller.dispatch('loadSnapshot', { reason: 'activation' });
  }
  catch (error)
  {
    state.flashError = error instanceof Error ? error.message : 'Segment activation change failed.';
  }

  render(state);
}

function bindEvents(state)
{
  state.elements.startCreate.addEventListener('click', () => {
    clearFlash(state);
    state.controller.dispatch('startCreate');
  });

  state.elements.form.addEventListener('submit', async (event) => {
    event.preventDefault();
    const draft = getWorkflowState(state).draft;
    const validationError = validateSegmentDraft(draft);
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

  state.elements.titleInput.addEventListener('input', (event) => {
    clearFlash(state);
    state.controller.dispatch('patchDraft', { title: event.target.value });
  });

  state.elements.keyInput.addEventListener('input', (event) => {
    clearFlash(state);
    state.controller.dispatch('patchDraft', { segmentKey: event.target.value });
  });

  state.elements.addRun.addEventListener('click', () => {
    patchRuns(state, (runs) => [...runs, buildDefaultRun(state)]);
  });

  state.elements.runs.addEventListener('input', (event) => {
    if (!(event.target instanceof Element))
    {
      return;
    }

    const row = event.target.closest('[data-run-index]');
    if (!(row instanceof HTMLElement))
    {
      return;
    }

    const runIndex = Number.parseInt(row.dataset.runIndex || '-1', 10);
    if (!Number.isInteger(runIndex) || runIndex < 0)
    {
      return;
    }

    const field = event.target.getAttribute('data-run-field');
    if (!field)
    {
      return;
    }

    patchRuns(state, (runs) => runs.map((run, index) => {
      if (index !== runIndex)
      {
        return run;
      }

      return {
        ...run,
        [field]: field === 'outputKey' ? event.target.value : Number(event.target.value),
      };
    }));
  });

  state.elements.runs.addEventListener('click', (event) => {
    if (!(event.target instanceof Element))
    {
      return;
    }

    const removeButton = event.target.closest('[data-action="remove-run"]');
    if (!(removeButton instanceof HTMLElement))
    {
      return;
    }

    const row = removeButton.closest('[data-run-index]');
    if (!(row instanceof HTMLElement))
    {
      return;
    }

    const runIndex = Number.parseInt(row.dataset.runIndex || '-1', 10);
    if (!Number.isInteger(runIndex) || runIndex < 0)
    {
      return;
    }

    patchRuns(state, (runs) => runs.filter((_, index) => index !== runIndex));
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
      seed: createDuplicateSegmentDraft(selectedEntry, getViewModel(state).segments, getViewModel(state).outputs),
    });
  });

  state.elements.remove.addEventListener('click', async () => {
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

    clearFlash(state);
    await state.controller.dispatch('deleteSelection');
  });

  state.elements.page.addEventListener('change', (event) => {
    if (!(event.target instanceof Element))
    {
      return;
    }

    const activeToggle = event.target.closest('[data-action="toggle-active"]');
    if (!(activeToggle instanceof HTMLInputElement))
    {
      return;
    }

    const card = activeToggle.closest('[data-segment-key]');
    const segmentKey = card?.getAttribute('data-segment-key') || '';
    if (segmentKey)
    {
      void updateActivation(state, segmentKey, activeToggle.checked);
    }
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

    const card = inspectButton.closest('[data-segment-key]');
    const selectionKey = card?.getAttribute('data-segment-key') || '';
    if (selectionKey)
    {
      clearFlash(state);
      state.controller.dispatch('selectEntry', { selectionKey });
    }
  });
}

async function initializeSegmentsPage(documentRef = document)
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
  const controller = createSegmentManagementController(api);
  const state = {
    root,
    documentRef,
    elements,
    api,
    controller,
    flashNotice: '',
    flashError: '',
  };

  controller.store.addStartListener(() => render(state));
  controller.store.addListener(() => render(state));

  bindEvents(state);
  render(state);
  await controller.dispatch('loadSnapshot');
  render(state);
  root.removeAttribute('aria-busy');
}

initializeSegmentsPage();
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