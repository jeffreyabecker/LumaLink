import '@shell/styles.css';
import '@modules/web_frontend/settings/outputs/page.css';

import { createApi } from '@shell/api/index.js';
import { WorkflowActionKeys } from '../../workflow.js';
import {
  getCapabilityTitle,
  getVisibleCapabilityFields,
  projectCapabilityFields,
} from '@modules/web_frontend/settings/outputs/model.js';
import {
  createEmptyOutputManagementViewModel,
  createOutputManagementStore,
  findOutputCapabilityCard,
  getSelectedOutputEntry,
  resolvePreferredOutputCapabilityCard,
  resolveDraftCapabilityType,
} from '@modules/web_frontend/settings/outputs/workflow.js';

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

function stringifyDraftValue(field, value)
{
  if (field.constValue !== undefined)
  {
    return String(field.constValue);
  }

  if (field.type === 'array' || field.type === 'object')
  {
    return JSON.stringify(value ?? (field.type === 'array' ? [] : {}), null, 2);
  }

  if (field.type === 'boolean')
  {
    return Boolean(value);
  }

  return value ?? '';
}

function createStatusChip(documentRef, availability)
{
  if (!availability || (availability.status === 'available' && availability.label === 'No hardware constraint'))
  {
    return null;
  }

  const chip = cloneTemplate(documentRef, 'outputs-status-chip-template');
  if (!chip)
  {
    return null;
  }

  chip.textContent = availability.label;
  chip.setAttribute('data-tone', availability.tone || 'default');
  return chip;
}

function getPageElements(root)
{
  return {
    page: qs(root, '[data-outputs-page]'),
    configuredCount: qs(root, '[data-summary="configured"]'),
    supportedCount: qs(root, '[data-summary="supported"]'),
    readyCount: qs(root, '[data-summary="ready"]'),
    notice: qs(root, '[data-banner="notice"]'),
    error: qs(root, '[data-banner="error"]'),
    outputsList: qs(root, '[data-region="outputs-list"]'),
    startCreateButton: qs(root, '[data-action="start-create"]'),
    editorTitle: qs(root, '[data-editor="title"]'),
    editorSubtitle: qs(root, '[data-editor="subtitle"]'),
    stateChip: qs(root, '[data-editor="state-chip"]'),
    typeField: qs(root, '[data-editor="type-field"]'),
    typeLabel: qs(root, '[data-editor="type-label"]'),
    typeDescription: qs(root, '[data-editor="type-description"]'),
    typeSelect: qs(root, '[data-editor="type-select"]'),
    editorAvailability: qs(root, '[data-editor="availability"]'),
    resourceList: qs(root, '[data-region="resource-list"]'),
    form: qs(root, '[data-role="output-form"]'),
    titleInput: qs(root, '[data-editor="title-input"]'),
    fieldGrid: qs(root, '[data-region="field-grid"]'),
    saveButton: qs(root, '[data-action="save-output"]'),
    saveButtonLabel: qs(root, '[data-action-label="save-output"]'),
    resetButton: qs(root, '[data-action="reset-draft"]'),
    removeButton: qs(root, '[data-action="remove-output"]'),
    emptyEditor: qs(root, '[data-editor="empty"]'),
  };
}

function validatePageElements(elements)
{
  const requiredEntries = [
    ['page', elements.page],
    ['configuredCount', elements.configuredCount],
    ['supportedCount', elements.supportedCount],
    ['readyCount', elements.readyCount],
    ['outputsList', elements.outputsList],
    ['startCreateButton', elements.startCreateButton],
    ['editorSubtitle', elements.editorSubtitle],
    ['stateChip', elements.stateChip],
    ['typeField', elements.typeField],
    ['typeLabel', elements.typeLabel],
    ['typeDescription', elements.typeDescription],
    ['typeSelect', elements.typeSelect],
    ['editorAvailability', elements.editorAvailability],
    ['resourceList', elements.resourceList],
    ['form', elements.form],
    ['titleInput', elements.titleInput],
    ['fieldGrid', elements.fieldGrid],
    ['saveButton', elements.saveButton],
    ['saveButtonLabel', elements.saveButtonLabel],
    ['resetButton', elements.resetButton],
    ['removeButton', elements.removeButton],
    ['emptyEditor', elements.emptyEditor],
  ];

  for (const [key, value] of requiredEntries)
  {
    if (!value)
    {
      throw new Error(`Output management page is missing required element '${key}'.`);
    }
  }
}

function getWorkflowState(state)
{
  return state.store.state;
}

function getViewModel(state)
{
  return getWorkflowState(state).viewModel ?? createEmptyOutputManagementViewModel();
}

function getSelectedOutput(state)
{
  const workflowState = getWorkflowState(state);
  return getSelectedOutputEntry(workflowState.snapshot, workflowState.selectionKey);
}

function getCurrentCapabilityCard(state)
{
  const workflowState = getWorkflowState(state);
  const selectedOutput = getSelectedOutput(state);
  if (selectedOutput?.capability)
  {
    return findOutputCapabilityCard(workflowState.snapshot, selectedOutput.capability.type);
  }

  return resolvePreferredOutputCapabilityCard(workflowState.snapshot, resolveDraftCapabilityType(workflowState.draft));
}

function getReadyCapabilityCount(viewModel)
{
  return (viewModel.capabilityCards ?? []).filter((card) => card?.availability?.status === 'available').length;
}

function renderEmptyState(documentRef, text)
{
  const empty = cloneTemplate(documentRef, 'outputs-empty-template');
  if (!empty)
  {
    return null;
  }

  empty.textContent = text;
  return empty;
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

function renderHero(state)
{
  const workflowState = getWorkflowState(state);
  const viewModel = getViewModel(state);
  setText(state.elements.configuredCount, String(viewModel.configuredCount ?? 0));
  setText(state.elements.supportedCount, String(viewModel.supportedCount ?? 0));
  setText(state.elements.readyCount, String(getReadyCapabilityCount(viewModel)));
  setBanner(state.elements.notice, workflowState.notice);
  setBanner(state.elements.error, workflowState.error);
}

function renderConfiguredOutputs(state)
{
  const workflowState = getWorkflowState(state);
  const viewModel = getViewModel(state);
  const { documentRef, elements } = state;
  elements.outputsList.replaceChildren();

  if (viewModel.outputs.length === 0)
  {
    const empty = renderEmptyState(documentRef, 'No outputs are configured yet. Add one to choose a supported type and configure its settings.');
    if (empty)
    {
      elements.outputsList.appendChild(empty);
    }
  }

  for (const output of viewModel.outputs)
  {
    const card = cloneTemplate(documentRef, 'outputs-card-template');
    if (!card)
    {
      continue;
    }

    card.classList.toggle('is-selected', workflowState.selectionKey === output.key);
    card.dataset.outputKey = output.key;
    setText(qs(card, '[data-field="title"]'), output.title);
    setText(qs(card, '[data-field="capability"]'), output.capabilityTitle || output.type || 'Unknown type');
    setText(qs(card, '[data-field="summary"]'), output.summary);
    const chip = createStatusChip(documentRef, output.availability);
    if (chip)
    {
      qs(card, '.outputs-card-topline')?.appendChild(chip);
    }
    elements.outputsList.appendChild(card);
  }

  state.elements.startCreateButton.disabled = viewModel.capabilityCards.length === 0;
}

function renderTypeSelect(state, selectedOutput, capabilityCard)
{
  const viewModel = getViewModel(state);
  const { documentRef, elements } = state;
  elements.typeSelect.replaceChildren();

  const typeField = capabilityCard?.capability
    ? projectCapabilityFields(capabilityCard.capability).find((field) => field.key === 'tp' || field.key === 'drv') ?? null
    : null;

  for (const cardModel of viewModel.capabilityCards)
  {
    const option = documentRef.createElement('option');
    option.value = cardModel.type;
    option.textContent = cardModel.title;
    option.disabled = cardModel.availability.status === 'unsupported' || cardModel.availability.status === 'unavailable';
    option.selected = capabilityCard?.type === cardModel.type;
    elements.typeSelect.appendChild(option);
  }

  elements.typeField.hidden = viewModel.capabilityCards.length === 0;
  elements.typeSelect.disabled = Boolean(selectedOutput);
  setText(elements.typeLabel, typeField?.label || 'Type');
  setText(elements.typeDescription, typeField?.description || 'Choose the output type before editing its settings.');
  elements.typeField.title = typeField?.description || '';
  elements.typeSelect.title = selectedOutput
    ? (typeField?.description || 'Type is fixed while editing an existing output.')
    : (typeField?.description || 'Choose the output type to configure its available settings.');
}

function renderAvailability(state, availability)
{
  state.elements.editorAvailability.replaceChildren();
  if (!availability)
  {
    return;
  }

  const chip = createStatusChip(state.documentRef, availability);
  if (chip)
  {
    state.elements.editorAvailability.appendChild(chip);
  }
}

function createFieldInput(documentRef, field, value)
{
  let input;

  if (field.constValue !== undefined)
  {
    input = documentRef.createElement('input');
    input.type = 'text';
    input.value = value;
    input.readOnly = true;
    return input;
  }

  if (field.enumValues.length > 0)
  {
    input = documentRef.createElement('select');
    for (const optionValue of field.enumValues)
    {
      const option = documentRef.createElement('option');
      option.value = optionValue;
      option.textContent = optionValue;
      option.selected = optionValue === value;
      input.appendChild(option);
    }
    return input;
  }

  if (field.type === 'boolean')
  {
    input = documentRef.createElement('input');
    input.type = 'checkbox';
    input.checked = Boolean(value);
    return input;
  }

  if (field.type === 'object' || field.type === 'array')
  {
    input = documentRef.createElement('textarea');
    input.value = value;
    return input;
  }

  input = documentRef.createElement('input');
  input.type = field.type === 'integer' ? 'number' : 'text';
  if (field.minimum !== undefined)
  {
    input.min = String(field.minimum);
  }
  if (field.maximum !== undefined)
  {
    input.max = String(field.maximum);
  }
  input.value = String(value);
  return input;
}

function renderFields(state, capabilityCard)
{
  const workflowState = getWorkflowState(state);
  const { documentRef, elements } = state;
  elements.fieldGrid.replaceChildren();
  const selectedCapability = capabilityCard?.capability ?? null;
  const fields = getVisibleCapabilityFields(selectedCapability);
  elements.titleInput.value = String(workflowState.draft?.title || workflowState.draft?.id || '');

  for (const field of fields)
  {
    const fieldWrapper = cloneTemplate(documentRef, 'outputs-field-template');
    if (!fieldWrapper)
    {
      continue;
    }

    const value = stringifyDraftValue(field, workflowState.draft?.[field.key]);
    const label = qs(fieldWrapper, '[data-field="label"]');
    const description = qs(fieldWrapper, '[data-field="description"]');

    fieldWrapper.classList.toggle('field-inline', field.type === 'boolean');
    setText(label, `${field.label}${field.required ? ' *' : ''}`);
    if (description)
    {
      description.hidden = !field.description;
      description.textContent = field.description || '';
    }

    const input = createFieldInput(documentRef, field, value);
    input.name = field.key;
    input.title = field.description;
    if (field.required)
    {
      input.required = true;
    }

    if (field.type === 'boolean')
    {
      fieldWrapper.insertBefore(input, label);
    }
    else
    {
      fieldWrapper.insertBefore(input, description);
    }

    elements.fieldGrid.appendChild(fieldWrapper);
  }

  elements.form.hidden = false;
  elements.emptyEditor.hidden = true;
  setText(elements.saveButtonLabel, 'Save');
}

function renderEditor(state)
{
  const workflowState = getWorkflowState(state);
  const selectedOutput = getSelectedOutput(state);
  const capabilityCard = getCurrentCapabilityCard(state);
  const selectedCapability = capabilityCard?.capability ?? null;

  if (workflowState.mode === 'empty')
  {
    setText(state.elements.editorTitle, 'Select an output');
    setText(state.elements.editorSubtitle, 'Choose a configured output or start a new draft.');
    state.elements.stateChip.dataset.tone = 'default';
    state.elements.stateChip.textContent = 'Empty';
    renderTypeSelect(state, null, capabilityCard);
    state.elements.editorAvailability.replaceChildren();
    state.elements.resourceList.replaceChildren();
    state.elements.form.hidden = true;
    state.elements.emptyEditor.hidden = false;
    state.elements.emptyEditor.textContent = 'Select an output from the list or start a new one.';
    state.elements.removeButton.hidden = true;
    return;
  }

  const isEditing = workflowState.mode === 'edit' && Boolean(selectedOutput);
  setText(state.elements.editorTitle, isEditing ? selectedOutput.title : 'New output');
  setText(
    state.elements.editorSubtitle,
    isEditing
      ? `${selectedOutput.capabilityTitle || getCapabilityTitle(selectedCapability)} settings and hardware details.`
      : 'Choose a type, then fill in the required settings for the new output.'
  );
  state.elements.stateChip.dataset.tone = isEditing ? 'saved' : 'draft';
  state.elements.stateChip.textContent = isEditing ? 'Saved' : 'New draft';
  renderTypeSelect(state, selectedOutput, capabilityCard);

  const availability = selectedOutput?.availability ?? capabilityCard?.availability;
  renderAvailability(state, availability);

  state.elements.resourceList.replaceChildren();
  for (const resource of availability?.resourceHints ?? [])
  {
    const card = cloneTemplate(state.documentRef, 'outputs-resource-template');
    if (!card)
    {
      continue;
    }

    setText(qs(card, '[data-field="resource-type"]'), resource.resourceType);
    setText(qs(card, '[data-field="resource-summary"]'), `Total ${resource.totalCount} · Allocated ${resource.allocatedCount} · Available ${resource.availableCount}`);
    state.elements.resourceList.appendChild(card);
  }
  renderFields(state, capabilityCard);
  state.elements.saveButton.disabled = availability?.status === 'unsupported';
  state.elements.removeButton.hidden = !isEditing;
}

function renderPage(state)
{
  state.elements.page.hidden = false;
  state.root.setAttribute('aria-busy', state.store.status === 'processing' ? 'true' : 'false');
  renderHero(state);
  renderConfiguredOutputs(state);
  renderEditor(state);
}

function normalizeDraftFieldValue(field, input)
{
  if (field.type === 'boolean')
  {
    return input.checked;
  }

  return input.value;
}

function bindEvents(state)
{
  state.elements.outputsList.addEventListener('click', (event) =>
  {
    const target = event.target;
    if (!(target instanceof Element))
    {
      return;
    }

    const card = target.closest('[data-output-key]');
    if (!card)
    {
      return;
    }

    void state.store.dispatch(WorkflowActionKeys.SELECT_ENTRY, { selectionKey: card.dataset.outputKey });
  });

  state.elements.startCreateButton.addEventListener('click', () =>
  {
    const capabilityCard = getCurrentCapabilityCard(state) ?? getViewModel(state).capabilityCards[0] ?? null;
    void state.store.dispatch(WorkflowActionKeys.START_CREATE, {
      type: capabilityCard?.type,
      seed: { title: getWorkflowState(state).draft?.title || '' },
    });
  });

  state.elements.typeSelect.addEventListener('change', (event) =>
  {
    const nextType = event.target.value;
    if (!nextType)
    {
      return;
    }

    void state.store.dispatch(WorkflowActionKeys.START_CREATE, {
      type: nextType,
      seed: { title: getWorkflowState(state).draft?.title || '' },
    });
  });

  state.elements.titleInput.addEventListener('input', (event) => {
    void state.store.dispatch(WorkflowActionKeys.PATCH_DRAFT, { title: event.target.value });
  });

  state.elements.fieldGrid.addEventListener('input', (event) => {
    const input = event.target;
    if (!(input instanceof HTMLInputElement || input instanceof HTMLTextAreaElement || input instanceof HTMLSelectElement))
    {
      return;
    }

    const capabilityCard = getCurrentCapabilityCard(state);
    if (!capabilityCard?.capability || !input.name)
    {
      return;
    }

    const field = projectCapabilityFields(capabilityCard.capability).find((entry) => entry.key === input.name);
    if (!field)
    {
      return;
    }

    void state.store.dispatch(WorkflowActionKeys.PATCH_DRAFT, {
      [field.key]: normalizeDraftFieldValue(field, input),
    });
  });

  state.elements.form.addEventListener('submit', (event) =>
  {
    event.preventDefault();
    void state.store.dispatch(WorkflowActionKeys.SAVE_DRAFT);
  });

  state.elements.resetButton.addEventListener('click', () =>
  {
    void state.store.dispatch(WorkflowActionKeys.RESET_DRAFT);
  });

  state.elements.removeButton.addEventListener('click', () =>
  {
    void state.store.dispatch(WorkflowActionKeys.DELETE_SELECTION);
  });
}

async function bootstrapOutputManagementPage(documentRef = document)
{
  const root = getPageRoot(documentRef);
  if (!root)
  {
    return;
  }

  root.setAttribute('aria-busy', 'true');

  try
  {
    const api = await createApi();
    const elements = getPageElements(root);
    validatePageElements(elements);
    const store = createOutputManagementStore(api);
    const state = {
      root,
      documentRef,
      elements,
      store,
    };

    store.addStartListener(() => renderPage(state));
    store.addListener(() => renderPage(state));
    bindEvents(state);
    renderPage(state);
    await store.dispatch(WorkflowActionKeys.LOAD_SNAPSHOT);
    renderPage(state);
    root.removeAttribute('aria-busy');
  }
  catch (error)
  {
    root.removeAttribute('aria-busy');
    root.innerHTML = `
      <section class="outputs-editor">
        <h1>Unable to load output-management data</h1>
        <p class="outputs-error">${error instanceof Error ? error.message : 'Unknown page bootstrap failure.'}</p>
      </section>
    `;
  }
}

void bootstrapOutputManagementPage();