import '@shell/styles.css';
import '@modules/web_frontend/settings/outputs/page.css';

import { createApi } from '@shell/api/catalog.js';
import {
  buildOutputManagementViewModel,
  buildOutputPayload,
  createDraftForCapability,
  ensureDraftIdentity,
  getCapabilityTitle,
  getVisibleCapabilityFields,
  projectCapabilityFields,
} from '@modules/web_frontend/settings/outputs/model.js';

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
  const chip = cloneTemplate(documentRef, 'outputs-status-chip-template');
  if (!chip)
  {
    return null;
  }

  chip.textContent = availability.label;
  chip.setAttribute('data-tone', availability.tone || 'default');
  return chip;
}

function findCardByType(viewModel, type)
{
  return viewModel.capabilityCards.find((card) => card.type === type) ?? null;
}

async function loadOutputManagementData(api)
{
  const [outputsSnapshot, capabilitiesSnapshot, hardwareSnapshot] = await Promise.all([
    api.rendering.outputs.get(),
    api.rendering.outputCapabilities.get(),
    api.system.hardware.get(),
  ]);

  return buildOutputManagementViewModel(outputsSnapshot, capabilitiesSnapshot, hardwareSnapshot);
}

function getPageElements(root)
{
  return {
    page: qs(root, '[data-outputs-page]'),
    notice: qs(root, '[data-banner="notice"]'),
    error: qs(root, '[data-banner="error"]'),
    outputsList: qs(root, '[data-region="outputs-list"]'),
    startCreateButton: qs(root, '[data-action="start-create"]'),
    editorMode: qs(root, '[data-editor="mode"]'),
    editorTitle: qs(root, '[data-editor="title"]'),
    editorDescription: qs(root, '[data-editor="description"]'),
    typeField: qs(root, '[data-editor="type-field"]'),
    typeLabel: qs(root, '[data-editor="type-label"]'),
    typeDescription: qs(root, '[data-editor="type-description"]'),
    typeSelect: qs(root, '[data-editor="type-select"]'),
    editorAvailability: qs(root, '[data-editor="availability"]'),
    resourceList: qs(root, '[data-region="resource-list"]'),
    form: qs(root, '[data-role="output-form"]'),
    fieldGrid: qs(root, '[data-region="field-grid"]'),
    saveButton: qs(root, '[data-action="save-output"]'),
    resetButton: qs(root, '[data-action="reset-draft"]'),
    removeButton: qs(root, '[data-action="remove-output"]'),
    emptyEditor: qs(root, '[data-editor="empty"]'),
  };
}

function validatePageElements(elements)
{
  const requiredEntries = [
    ['page', elements.page],
    ['outputsList', elements.outputsList],
    ['startCreateButton', elements.startCreateButton],
    ['typeField', elements.typeField],
    ['typeLabel', elements.typeLabel],
    ['typeDescription', elements.typeDescription],
    ['typeSelect', elements.typeSelect],
    ['editorAvailability', elements.editorAvailability],
    ['resourceList', elements.resourceList],
    ['form', elements.form],
    ['fieldGrid', elements.fieldGrid],
    ['saveButton', elements.saveButton],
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

function startCreateFlow(state)
{
  state.selectedOutputKey = null;

  const preferredCard = findCardByType(state.viewModel, state.selectedType) ?? state.viewModel.capabilityCards[0] ?? null;
  if (preferredCard)
  {
    state.selectedType = preferredCard.type;
    state.draft = ensureDraftIdentity(preferredCard.capability, createDraftForCapability(preferredCard.capability), state.viewModel.outputs);
  }

  state.notice = '';
  state.error = '';
}

function syncDraftFromSelectedOutput(state)
{
  if (!state.selectedOutputKey)
  {
    return;
  }

  const selected = state.viewModel.outputs.find((output) => output.key === state.selectedOutputKey) ?? null;
  if (!selected?.capability)
  {
    return;
  }

  state.selectedType = selected.capability.type;
  state.draft = ensureDraftIdentity(selected.capability, createDraftForCapability(selected.capability, selected.output), state.viewModel.outputs);
}

function selectCapability(state, type)
{
  const card = findCardByType(state.viewModel, type);
  if (!card)
  {
    return;
  }

  state.selectedOutputKey = null;
  state.selectedType = card.type;
  state.draft = ensureDraftIdentity(card.capability, createDraftForCapability(card.capability), state.viewModel.outputs);
  state.notice = '';
  state.error = '';
}

function selectOutput(state, outputKey)
{
  state.selectedOutputKey = outputKey;
  syncDraftFromSelectedOutput(state);
  state.notice = '';
  state.error = '';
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

async function refreshState(state)
{
  state.viewModel = await loadOutputManagementData(state.api);

  if (state.selectedOutputKey)
  {
    const stillExists = state.viewModel.outputs.some((output) => output.key === state.selectedOutputKey);
    if (!stillExists)
    {
      state.selectedOutputKey = null;
    }
  }

  if (state.selectedOutputKey)
  {
    syncDraftFromSelectedOutput(state);
    return;
  }

  if (state.selectedType)
  {
    const card = findCardByType(state.viewModel, state.selectedType);
    if (card)
    {
      state.draft = createDraftForCapability(card.capability, state.draft);
      state.draft = ensureDraftIdentity(card.capability, state.draft, state.viewModel.outputs);
      return;
    }
  }

  const firstOutput = state.viewModel.outputs[0] ?? null;
  if (firstOutput)
  {
    state.selectedOutputKey = firstOutput.key;
    syncDraftFromSelectedOutput(state);
    return;
  }

  const firstCard = state.viewModel.capabilityCards[0] ?? null;
  if (firstCard)
  {
    state.selectedType = firstCard.type;
    state.draft = ensureDraftIdentity(firstCard.capability, createDraftForCapability(firstCard.capability), state.viewModel.outputs);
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

function renderHero(state)
{
  setBanner(state.elements.notice, state.notice);
  setBanner(state.elements.error, state.error);
}

function renderConfiguredOutputs(state)
{
  const { documentRef, elements } = state;
  elements.outputsList.replaceChildren();

  if (state.viewModel.outputs.length === 0)
  {
    const empty = renderEmptyState(documentRef, 'No outputs are configured yet. Start from a supported type below.');
    if (empty)
    {
      elements.outputsList.appendChild(empty);
    }
  }

  for (const output of state.viewModel.outputs)
  {
    const card = cloneTemplate(documentRef, 'outputs-card-template');
    if (!card)
    {
      continue;
    }

    card.classList.toggle('is-selected', state.selectedOutputKey === output.key);
    card.dataset.outputKey = output.key;
    setText(qs(card, '[data-field="title"]'), output.title);
    setText(qs(card, '[data-field="summary"]'), output.summary);
    setText(qs(card, '[data-field="detail"]'), output.availability.detail);
    const chip = createStatusChip(documentRef, output.availability);
    if (chip)
    {
      qs(card, 'header')?.appendChild(chip);
    }
    elements.outputsList.appendChild(card);
  }

  state.elements.startCreateButton.disabled = state.viewModel.capabilityCards.length === 0;
}

function renderTypeSelect(state, selectedOutput, selectedCapability)
{
  const { documentRef, elements } = state;
  elements.typeSelect.replaceChildren();

  for (const cardModel of state.viewModel.capabilityCards)
  {
    const option = documentRef.createElement('option');
    option.value = cardModel.type;
    option.textContent = cardModel.title;
    option.disabled = cardModel.availability.status === 'unsupported' || cardModel.availability.status === 'unavailable';
    option.selected = cardModel.type === state.selectedType;
    elements.typeSelect.appendChild(option);
  }

  elements.typeField.hidden = state.viewModel.capabilityCards.length === 0;
  elements.typeSelect.disabled = Boolean(selectedOutput);
  setText(elements.typeLabel, 'Output type');
  setText(
    elements.typeDescription,
    selectedOutput
      ? 'Type is fixed while editing an existing output.'
      : (selectedCapability?.description || 'Choose the output type to configure its available settings.')
  );
}

function readRawFormValues(form, fields)
{
  const rawValues = {};

  for (const field of fields)
  {
    const input = form.elements.namedItem(field.key);
    if (!input)
    {
      continue;
    }

    rawValues[field.key] = field.type === 'boolean' ? input.checked : input.value;
  }

  return rawValues;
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

  const detail = state.documentRef.createElement('p');
  detail.className = 'outputs-note';
  detail.textContent = availability.detail;
  state.elements.editorAvailability.appendChild(detail);
}

async function submitDraft(state, form, selectedCapability)
{
  const fields = projectCapabilityFields(selectedCapability);
  const rawValues = readRawFormValues(form, fields);
  const draftWithIdentity = ensureDraftIdentity(selectedCapability, state.draft, state.viewModel.outputs);

  try
  {
    const output = buildOutputPayload(fields, { ...draftWithIdentity, ...rawValues });
    await state.api.rendering.output.add({ output });
    state.notice = state.selectedOutputKey
      ? `Updated output '${output.id || state.selectedOutputKey}'.`
      : `Created output '${output.id || selectedCapability.type}'.`;
    state.error = '';
    state.selectedOutputKey = output.id || null;
    state.draft = output;
    await refreshState(state);
    renderPage(state);
  }
  catch (error)
  {
    state.error = error instanceof Error ? error.message : 'Unable to save output configuration.';
    renderPage(state);
  }
}

async function removeSelectedOutput(state)
{
  if (!state.selectedOutputKey)
  {
    return;
  }

  try
  {
    const outputKey = state.selectedOutputKey;
    await state.api.rendering.output.remove({ outputKey });
    state.notice = `Removed output '${outputKey}'.`;
    state.error = '';
    state.selectedOutputKey = null;
    await refreshState(state);
    renderPage(state);
  }
  catch (error)
  {
    state.error = error instanceof Error ? error.message : 'Unable to remove output.';
    renderPage(state);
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

function renderFields(state, selectedCapability, selectedOutput)
{
  const { documentRef, elements } = state;
  elements.fieldGrid.replaceChildren();
  const fields = getVisibleCapabilityFields(selectedCapability);

  for (const field of fields)
  {
    const fieldWrapper = cloneTemplate(documentRef, 'outputs-field-template');
    if (!fieldWrapper)
    {
      continue;
    }

    const value = stringifyDraftValue(field, state.draft?.[field.key]);
    const label = qs(fieldWrapper, '[data-field="label"]');
    const description = qs(fieldWrapper, '[data-field="description"]');

    fieldWrapper.classList.toggle('field-inline', field.type === 'boolean');
    setText(label, `${field.label}${field.required ? ' *' : ''}`);
    if (description)
    {
      description.hidden = false;
      description.textContent = field.description;
    }

    const input = createFieldInput(documentRef, field, value);
    input.name = field.key;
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
  setText(elements.saveButton, selectedOutput ? 'Save output' : 'Create output');
}

function renderEditor(state)
{
  const selectedOutput = state.selectedOutputKey
    ? state.viewModel.outputs.find((output) => output.key === state.selectedOutputKey) ?? null
    : null;
  const selectedCapability = selectedOutput?.capability ?? findCardByType(state.viewModel, state.selectedType)?.capability ?? null;
  const isCreateMode = !selectedOutput;

  setText(state.elements.editorMode, selectedOutput ? 'Edit configured output' : 'Create output');
  setText(state.elements.editorTitle, selectedOutput ? selectedOutput.title : (selectedCapability ? getCapabilityTitle(selectedCapability) : 'Select a type'));
  setText(
    state.elements.editorDescription,
    selectedOutput
      ? 'Edits are submitted through rendering.output.add using the configured output key, which the backend treats as an upsert.'
      : (selectedCapability
        ? `New outputs are projected from the ${getCapabilityTitle(selectedCapability)} descriptor. The output id is generated automatically and the type is fixed by the selected output descriptor.`
        : 'Choose a supported output type to configure a new output.')
  );
  renderTypeSelect(state, selectedOutput, selectedCapability);

  if (!selectedCapability)
  {
    state.elements.editorAvailability.replaceChildren();
    state.elements.resourceList.replaceChildren();
    state.elements.form.hidden = true;
    state.elements.emptyEditor.hidden = false;
    state.elements.emptyEditor.textContent = 'Select an output from the list or start a new one.';
    return;
  }

  const availability = selectedOutput?.availability ?? findCardByType(state.viewModel, selectedCapability.type)?.availability;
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
  renderFields(state, selectedCapability, selectedOutput);
  state.elements.saveButton.disabled = availability?.status === 'unsupported';
  state.elements.removeButton.hidden = !selectedOutput;
}

function renderPage(state)
{
  state.elements.page.hidden = false;
  renderHero(state);
  renderConfiguredOutputs(state);
  renderEditor(state);
}

function bindEvents(state)
{
  state.elements.outputsList.addEventListener('click', (event) =>
  {
    const card = event.target.closest('[data-output-key]');
    if (!card)
    {
      return;
    }

    selectOutput(state, card.dataset.outputKey);
    renderPage(state);
  });

  state.elements.startCreateButton.addEventListener('click', () =>
  {
    startCreateFlow(state);
    renderPage(state);
  });

  state.elements.typeSelect.addEventListener('change', (event) =>
  {
    const nextType = event.target.value;
    if (!nextType)
    {
      return;
    }

    selectCapability(state, nextType);
    renderPage(state);
  });

  state.elements.form.addEventListener('submit', (event) =>
  {
    event.preventDefault();
    const selectedCapability = findCardByType(state.viewModel, state.selectedType)?.capability ?? null;
    if (selectedCapability)
    {
      void submitDraft(state, state.elements.form, selectedCapability);
    }
  });

  state.elements.resetButton.addEventListener('click', () =>
  {
    const selectedOutput = state.selectedOutputKey
      ? state.viewModel.outputs.find((output) => output.key === state.selectedOutputKey) ?? null
      : null;
    const selectedCapability = selectedOutput?.capability ?? findCardByType(state.viewModel, state.selectedType)?.capability ?? null;
    if (!selectedCapability)
    {
      return;
    }

    state.draft = createDraftForCapability(selectedCapability, selectedOutput?.output ?? null);
    state.draft = ensureDraftIdentity(selectedCapability, state.draft, state.viewModel.outputs);
    renderPage(state);
  });

  state.elements.removeButton.addEventListener('click', () =>
  {
    void removeSelectedOutput(state);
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
    const state = {
      api,
      root,
      documentRef,
      elements,
      viewModel: {
        outputs: [],
        capabilityCards: [],
          configuredCount: 0,
          supportedCount: 0,
          stateVersion: 0,
          hardwareStateVersion: 0,
      },
      selectedOutputKey: null,
      selectedType: '',
      draft: {},
      notice: '',
      error: '',
    };

    bindEvents(state);
    await refreshState(state);
    renderPage(state);
    root.removeAttribute('aria-busy');
  }
  catch (error)
  {
    root.removeAttribute('aria-busy');
    root.innerHTML = `
      <section class="outputs-editor">
        <p class="eyebrow">Output management unavailable</p>
        <h1>Unable to load output-management data</h1>
        <p class="outputs-error">${error instanceof Error ? error.message : 'Unknown page bootstrap failure.'}</p>
      </section>
    `;
  }
}

void bootstrapOutputManagementPage();