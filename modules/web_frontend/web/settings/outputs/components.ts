import {
  getCapabilityTitle,
  getVisibleCapabilityFields,
} from '@modules/web_frontend/settings/outputs/capabilities';

const OutputsElementBase = globalThis.HTMLElement ?? class {};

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

  const chip = documentRef.createElement('span');
  chip.className = 'status-chip';
  chip.textContent = availability.label;
  chip.setAttribute('data-tone', availability.tone || 'default');
  return chip;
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

function dispatchComponentEvent(host, name, detail = undefined)
{
  host.dispatchEvent(new CustomEvent(name, {
    bubbles: true,
    detail,
  }));
}

class PicoLedOutputsListElement extends OutputsElementBase
{
  connectedCallback()
  {
    if (this.dataset.connected === 'true')
    {
      return;
    }

    this.dataset.connected = 'true';
    this.addEventListener('click', this.onClick.bind(this));
    this.render();
  }

  setState({ outputs = [], selectionKey = '' } = {})
  {
    this.outputs = Array.isArray(outputs) ? outputs : [];
    this.selectionKey = String(selectionKey || '');
    this.render();
  }

  onClick(event)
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

    dispatchComponentEvent(this, 'output-select', { selectionKey: card.dataset.outputKey || '' });
  }

  render()
  {
    const documentRef = this.ownerDocument ?? globalThis.document;
    this.replaceChildren();

    if (!Array.isArray(this.outputs) || this.outputs.length === 0)
    {
      const empty = documentRef.createElement('div');
      empty.className = 'outputs-empty';
      empty.textContent = 'No outputs are configured yet. Add one to choose a supported type and configure its settings.';
      this.appendChild(empty);
      return;
    }

    for (const output of this.outputs)
    {
      const card = documentRef.createElement('article');
      card.className = 'outputs-card';
      card.dataset.outputKey = output.key;
      card.classList.toggle('is-selected', this.selectionKey === output.key);

      const topline = documentRef.createElement('div');
      topline.className = 'outputs-card-topline';

      const heading = documentRef.createElement('div');
      heading.className = 'outputs-card-heading';

      const title = documentRef.createElement('h3');
      title.textContent = output.title;
      heading.appendChild(title);

      const capability = documentRef.createElement('p');
      capability.className = 'outputs-inline-note';
      capability.textContent = output.capabilityTitle || output.type || 'Unknown type';
      heading.appendChild(capability);
      topline.appendChild(heading);

      const chip = createStatusChip(documentRef, output.availability);
      if (chip)
      {
        topline.appendChild(chip);
      }

      const summary = documentRef.createElement('p');
      summary.className = 'outputs-meta';
      summary.textContent = output.summary;

      const footer = documentRef.createElement('div');
      footer.className = 'outputs-card-footer outputs-actions';

      const openButton = documentRef.createElement('button');
      openButton.className = 'outputs-button is-subtle';
      openButton.type = 'button';
      openButton.setAttribute('data-action', 'inspect');
      openButton.setAttribute('aria-label', 'Open output inspector');
      openButton.innerHTML = '<span class="outputs-button__icon outputs-button__icon--inspect" aria-hidden="true"></span><span class="outputs-button__label">Open</span>';
      footer.appendChild(openButton);

      card.append(topline, summary, footer);
      this.appendChild(card);
    }
  }
}

class PicoLedOutputEditorElement extends OutputsElementBase
{
  connectedCallback()
  {
    if (this.dataset.connected === 'true')
    {
      return;
    }

    this.dataset.connected = 'true';
    this.addEventListener('change', this.onChange.bind(this));
    this.addEventListener('input', this.onInput.bind(this));
    this.addEventListener('click', this.onClick.bind(this));
    this.addEventListener('submit', this.onSubmit.bind(this));
    this.render();
  }

  setState(pageState)
  {
    this.pageState = pageState ?? null;
    this.render();
  }

  onChange(event)
  {
    const target = event.target;
    if (!(target instanceof HTMLSelectElement))
    {
      return;
    }

    if (target.matches('[data-editor="type-select"]'))
    {
      const type = String(target.value || '').trim();
      if (type)
      {
        dispatchComponentEvent(this, 'output-type-change', { type });
      }
    }
  }

  onInput(event)
  {
    const target = event.target;
    if (!(target instanceof HTMLInputElement || target instanceof HTMLTextAreaElement || target instanceof HTMLSelectElement))
    {
      return;
    }

    if (target.matches('[data-editor="title-input"]'))
    {
      dispatchComponentEvent(this, 'output-draft-patch', { title: target.value });
      return;
    }

    if (!target.name || !Array.isArray(this.visibleFields))
    {
      return;
    }

    const field = this.visibleFields.find((entry) => entry.key === target.name);
    if (!field)
    {
      return;
    }

    dispatchComponentEvent(this, 'output-draft-patch', {
      [field.key]: field.type === 'boolean' && target instanceof HTMLInputElement ? target.checked : target.value,
    });
  }

  onClick(event)
  {
    const target = event.target;
    if (!(target instanceof Element))
    {
      return;
    }

    const action = target.closest('[data-action]')?.getAttribute('data-action');
    if (action === 'reset-draft')
    {
      dispatchComponentEvent(this, 'output-reset');
    }

    if (action === 'remove-output')
    {
      dispatchComponentEvent(this, 'output-delete');
    }
  }

  onSubmit(event)
  {
    const target = event.target;
    if (!(target instanceof HTMLFormElement) || !target.matches('[data-role="output-form"]'))
    {
      return;
    }

    event.preventDefault();
    dispatchComponentEvent(this, 'output-save');
  }

  renderEmpty(documentRef)
  {
    this.visibleFields = [];
    this.innerHTML = '';

    const header = documentRef.createElement('div');
    header.className = 'outputs-editor-header';
    header.innerHTML = '<div><h2 class="section-title">Select an output</h2><p class="outputs-note outputs-optional-note">Choose a configured output or start a new draft.</p></div><span class="outputs-state-chip" data-tone="default">Empty</span>';

    const empty = documentRef.createElement('div');
    empty.className = 'outputs-empty';
    empty.textContent = 'Select an output from the list or start a new one.';

    this.append(header, empty);
  }

  render()
  {
    const documentRef = this.ownerDocument ?? globalThis.document;
    const pageState = this.pageState;
    if (!pageState)
    {
      this.renderEmpty(documentRef);
      return;
    }

    const { workflowState, selectedOutput, capabilityCard, viewModel } = pageState;
    const selectedCapability = capabilityCard?.capability ?? null;
    const isEditing = workflowState.mode === 'edit' && Boolean(selectedOutput);
    const availability = selectedOutput?.availability ?? capabilityCard?.availability ?? null;
    this.visibleFields = getVisibleCapabilityFields(selectedCapability);

    this.innerHTML = '';

    const header = documentRef.createElement('div');
    header.className = 'outputs-editor-header';
    header.innerHTML = `<div><h2 class="section-title">${isEditing ? selectedOutput.title : workflowState.mode === 'empty' ? 'Select an output' : 'New output'}</h2><p class="outputs-note outputs-optional-note">${workflowState.mode === 'empty'
      ? 'Choose a configured output or start a new draft.'
      : isEditing
        ? `${selectedOutput.capabilityTitle || getCapabilityTitle(selectedCapability)} settings and hardware details.`
        : 'Choose a type, then fill in the required settings for the new output.'}</p></div><span class="outputs-state-chip" data-tone="${workflowState.mode === 'empty' ? 'default' : isEditing ? 'saved' : 'draft'}">${workflowState.mode === 'empty' ? 'Empty' : isEditing ? 'Saved' : 'New draft'}</span>`;
    this.appendChild(header);

    const typeField = documentRef.createElement('label');
    typeField.className = 'field outputs-type-field';
    typeField.hidden = !Array.isArray(viewModel?.capabilityCards) || viewModel.capabilityCards.length === 0;

    const typeLabel = documentRef.createElement('span');
    typeLabel.textContent = 'Type';
    typeField.appendChild(typeLabel);

    const typeDescription = documentRef.createElement('span');
    typeDescription.className = 'outputs-note outputs-optional-note';
    typeDescription.textContent = 'Choose the output type before editing its settings.';
    typeField.appendChild(typeDescription);

    const typeSelect = documentRef.createElement('select');
    typeSelect.setAttribute('data-editor', 'type-select');
    typeSelect.disabled = Boolean(selectedOutput);
    typeSelect.title = selectedOutput
      ? 'Type is fixed while editing an existing output.'
      : 'Choose the output type to configure its available settings.';

    for (const cardModel of viewModel?.capabilityCards ?? [])
    {
      const option = documentRef.createElement('option');
      option.value = cardModel.type;
      option.textContent = cardModel.title;
      option.disabled = cardModel.availability.status === 'unsupported' || cardModel.availability.status === 'unavailable';
      option.selected = capabilityCard?.type === cardModel.type;
      typeSelect.appendChild(option);
    }

    typeField.appendChild(typeSelect);
    this.appendChild(typeField);

    const availabilityHost = documentRef.createElement('div');
    const chip = createStatusChip(documentRef, availability);
    if (chip)
    {
      availabilityHost.appendChild(chip);
    }
    this.appendChild(availabilityHost);

    const resourceList = documentRef.createElement('div');
    resourceList.className = 'resource-list';
    for (const resource of availability?.resourceHints ?? [])
    {
      const card = documentRef.createElement('article');
      card.className = 'resource-card';
      card.innerHTML = `<strong>${resource.resourceType}</strong><p class="outputs-note">Total ${resource.totalCount} · Allocated ${resource.allocatedCount} · Available ${resource.availableCount}</p>`;
      resourceList.appendChild(card);
    }
    this.appendChild(resourceList);

    if (workflowState.mode === 'empty')
    {
      const empty = documentRef.createElement('div');
      empty.className = 'outputs-empty';
      empty.textContent = 'Select an output from the list or start a new one.';
      this.appendChild(empty);
      return;
    }

    const form = documentRef.createElement('form');
    form.setAttribute('data-role', 'output-form');

    const titleField = documentRef.createElement('label');
    titleField.className = 'field';
    titleField.innerHTML = '<span>Title</span><span class="outputs-note outputs-optional-note">This is the user-facing label. The key stays the stable identity.</span>';
    const titleInput = documentRef.createElement('input');
    titleInput.type = 'text';
    titleInput.name = 'title';
    titleInput.maxLength = 64;
    titleInput.value = String(workflowState.draft?.title || workflowState.draft?.id || '');
    titleInput.setAttribute('data-editor', 'title-input');
    titleField.appendChild(titleInput);
    form.appendChild(titleField);

    const fieldGrid = documentRef.createElement('div');
    fieldGrid.className = 'field-grid';
    for (const field of this.visibleFields)
    {
      const fieldWrapper = documentRef.createElement('label');
      fieldWrapper.className = 'field';
      fieldWrapper.classList.toggle('field-inline', field.type === 'boolean');

      const label = documentRef.createElement('span');
      label.textContent = `${field.label}${field.required ? ' *' : ''}`;

      const description = documentRef.createElement('span');
      description.className = 'outputs-note outputs-optional-note';
      description.hidden = !field.description;
      description.textContent = field.description || '';

      const value = stringifyDraftValue(field, workflowState.draft?.[field.key]);
      const input = createFieldInput(documentRef, field, value);
      input.name = field.key;
      input.title = field.description;
      if (field.required)
      {
        input.required = true;
      }

      if (field.type === 'boolean')
      {
        fieldWrapper.append(input, label, description);
      }
      else
      {
        fieldWrapper.append(label, description, input);
      }

      fieldGrid.appendChild(fieldWrapper);
    }
    form.appendChild(fieldGrid);

    const actions = documentRef.createElement('div');
    actions.className = 'outputs-inspector-actions editor-actions';
    actions.innerHTML = '<button class="outputs-button is-primary" type="submit" data-action="save-output" aria-label="Save output"><span class="outputs-button__icon outputs-button__icon--save" aria-hidden="true"></span><span class="outputs-button__label">Save</span></button><button class="outputs-button" type="button" data-action="reset-draft" aria-label="Reset output draft"><span class="outputs-button__icon outputs-button__icon--reset" aria-hidden="true"></span><span class="outputs-button__label">Reset</span></button><button class="outputs-button is-danger" type="button" data-action="remove-output" aria-label="Remove output"><span class="outputs-button__icon outputs-button__icon--remove" aria-hidden="true"></span><span class="outputs-button__label">Remove</span></button>';

    const saveButton = actions.querySelector('[data-action="save-output"]');
    if (saveButton instanceof HTMLButtonElement)
    {
      saveButton.disabled = availability?.status === 'unsupported';
    }

    const removeButton = actions.querySelector('[data-action="remove-output"]');
    if (removeButton instanceof HTMLButtonElement)
    {
      removeButton.hidden = !isEditing;
    }

    form.appendChild(actions);
    this.appendChild(form);
  }
}

if (typeof customElements !== 'undefined' && !customElements.get('picoled-output-list'))
{
  customElements.define('picoled-output-list', PicoLedOutputsListElement);
}

if (typeof customElements !== 'undefined' && !customElements.get('picoled-output-editor'))
{
  customElements.define('picoled-output-editor', PicoLedOutputEditorElement);
}
