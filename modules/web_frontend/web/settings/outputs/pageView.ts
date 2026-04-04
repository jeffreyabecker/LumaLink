import {
  getCapabilityTitle,
  getVisibleCapabilityFields,
  projectCapabilityFields,
} from '@modules/web_frontend/settings/outputs/capabilities';
import { createEmptyOutputManagementViewModel } from '@modules/web_frontend/settings/outputs/viewModel';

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

function renderTypeSelect(state, pageState)
{
  const { viewModel, selectedOutput, capabilityCard } = pageState;
  const { documentRef, elements } = state;
  elements.typeSelect.replaceChildren();

  const typeField = capabilityCard?.capability
    ? projectCapabilityFields(capabilityCard.capability).find((field) => field.key === 'type') ?? null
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
  elements.typeLabel.textContent = typeField?.label || 'Type';
  elements.typeDescription.textContent = typeField?.description || 'Choose the output type before editing its settings.';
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
  const workflowState = state.store.state;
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
    label.textContent = `${field.label}${field.required ? ' *' : ''}`;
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
  elements.saveButtonLabel.textContent = 'Save';
}

function renderHero(state, pageState)
{
  const { workflowState, viewModel } = pageState;
  state.elements.configuredCount.textContent = String(viewModel.configuredCount ?? 0);
  state.elements.supportedCount.textContent = String(viewModel.supportedCount ?? 0);
  state.elements.readyCount.textContent = String((viewModel.capabilityCards ?? []).filter((card) => card?.availability?.status === 'available').length);
  state.elements.notice.hidden = !workflowState.notice;
  state.elements.notice.textContent = workflowState.notice || '';
  state.elements.error.hidden = !workflowState.error;
  state.elements.error.textContent = workflowState.error || '';
}

function renderConfiguredOutputs(state, pageState)
{
  const { workflowState, viewModel } = pageState;
  const { documentRef, elements } = state;
  elements.outputsList.replaceChildren();

  if (viewModel.outputs.length === 0)
  {
    const empty = cloneTemplate(documentRef, 'outputs-empty-template');
    if (empty)
    {
      empty.textContent = 'No outputs are configured yet. Add one to choose a supported type and configure its settings.';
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
    qs(card, '[data-field="title"]').textContent = output.title;
    qs(card, '[data-field="capability"]').textContent = output.capabilityTitle || output.type || 'Unknown type';
    qs(card, '[data-field="summary"]').textContent = output.summary;
    const chip = createStatusChip(documentRef, output.availability);
    if (chip)
    {
      qs(card, '.outputs-card-topline')?.appendChild(chip);
    }
    elements.outputsList.appendChild(card);
  }

  elements.startCreateButton.disabled = viewModel.capabilityCards.length === 0;
}

function renderEditor(state, pageState)
{
  const { workflowState, selectedOutput, capabilityCard } = pageState;
  const selectedCapability = capabilityCard?.capability ?? null;

  if (workflowState.mode === 'empty')
  {
    state.elements.editorTitle.textContent = 'Select an output';
    state.elements.editorSubtitle.textContent = 'Choose a configured output or start a new draft.';
    state.elements.stateChip.dataset.tone = 'default';
    state.elements.stateChip.textContent = 'Empty';
    renderTypeSelect(state, pageState);
    state.elements.editorAvailability.replaceChildren();
    state.elements.resourceList.replaceChildren();
    state.elements.form.hidden = true;
    state.elements.emptyEditor.hidden = false;
    state.elements.emptyEditor.textContent = 'Select an output from the list or start a new one.';
    state.elements.removeButton.hidden = true;
    return;
  }

  const isEditing = workflowState.mode === 'edit' && Boolean(selectedOutput);
  state.elements.editorTitle.textContent = isEditing ? selectedOutput.title : 'New output';
  state.elements.editorSubtitle.textContent = isEditing
    ? `${selectedOutput.capabilityTitle || getCapabilityTitle(selectedCapability)} settings and hardware details.`
    : 'Choose a type, then fill in the required settings for the new output.';
  state.elements.stateChip.dataset.tone = isEditing ? 'saved' : 'draft';
  state.elements.stateChip.textContent = isEditing ? 'Saved' : 'New draft';
  renderTypeSelect(state, pageState);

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

    qs(card, '[data-field="resource-type"]').textContent = resource.resourceType;
    qs(card, '[data-field="resource-summary"]').textContent = `Total ${resource.totalCount} · Allocated ${resource.allocatedCount} · Available ${resource.availableCount}`;
    state.elements.resourceList.appendChild(card);
  }
  renderFields(state, capabilityCard);
  state.elements.saveButton.disabled = availability?.status === 'unsupported';
  state.elements.removeButton.hidden = !isEditing;
}

export function getPageRoot(documentRef = document)
{
  return documentRef.querySelector('[data-shell-slot="page"]');
}

export function getPageElements(root)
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

export function validatePageElements(elements)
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

export function readPageState(state)
{
  const workflowState = state.store.state;
  const viewModel = workflowState.viewModel ?? createEmptyOutputManagementViewModel();
  const outputs = Array.isArray(workflowState.snapshot?.viewModel?.outputs)
    ? workflowState.snapshot.viewModel.outputs
    : Array.isArray(workflowState.snapshot?.outputs)
      ? workflowState.snapshot.outputs
      : [];
  const selectionKey = String(workflowState.selectionKey || '').trim();
  const selectedOutput = selectionKey
    ? outputs.find((entry) => entry?.key === selectionKey) ?? null
    : null;
  const capabilityCards = Array.isArray(workflowState.snapshot?.viewModel?.capabilityCards)
    ? workflowState.snapshot.viewModel.capabilityCards
    : [];

  let capabilityCard = null;
  if (selectedOutput?.capability)
  {
    capabilityCard = capabilityCards.find((card) => card?.type === selectedOutput.capability.type) ?? null;
  }

  if (!capabilityCard)
  {
    const preferredType = String(workflowState.draft?.type || '').trim();
    capabilityCard = capabilityCards.find((card) => card?.type === preferredType)
      ?? capabilityCards.find((card) => card?.availability?.status !== 'unsupported')
      ?? capabilityCards[0]
      ?? null;
  }

  return {
    workflowState,
    viewModel,
    selectedOutput,
    capabilityCard,
  };
}

export function renderPage(state)
{
  const pageState = readPageState(state);
  state.elements.page.hidden = false;
  state.root.setAttribute('aria-busy', state.store.status === 'processing' ? 'true' : 'false');
  renderHero(state, pageState);
  renderConfiguredOutputs(state, pageState);
  renderEditor(state, pageState);
}