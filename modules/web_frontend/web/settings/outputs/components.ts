import type { OutputCapability, OutputDefinition } from '@shell/api/generated-client';

import type { OutputFieldDescriptor } from './schema-fields';

export interface OutputListItemView {
  outputKey: string;
  title: string;
  meta: string;
  summary: string;
  availabilityLabel: string;
  availabilityTone: 'available' | 'warning' | 'neutral';
}

export interface OutputListState {
  items: OutputListItemView[];
  selectedKey: string | null;
  emptyMessage: string;
}

export interface OutputEditorState {
  mode: 'empty' | 'create' | 'edit';
  draft: OutputDefinition | null;
  capabilities: OutputCapability[];
  capability: OutputCapability | null;
  fields: OutputFieldDescriptor[];
  title: string;
  subtitle: string;
  stateLabel: string;
  stateTone: 'draft' | 'saved';
  availabilityLabel: string;
  availabilityTone: 'available' | 'warning' | 'neutral';
  canSave: boolean;
  canDelete: boolean;
}

function emit(element: HTMLElement, eventName: string, detail: Record<string, unknown> = {})
{
  element.dispatchEvent(new CustomEvent(eventName, {
    bubbles: true,
    detail,
  }));
}

class PicoLedOutputListElement extends HTMLElement
{
  private _state: OutputListState = {
    items: [],
    selectedKey: null,
    emptyMessage: 'No outputs are configured yet.',
  };

  setState(state: OutputListState)
  {
    this._state = state;
    this.render();
  }

  render()
  {
    const emptyTemplate = document.getElementById('outputs-list-empty-template') as HTMLTemplateElement | null;
    const cardTemplate = document.getElementById('outputs-card-template') as HTMLTemplateElement | null;

    if (!emptyTemplate || !cardTemplate)
    {
      return;
    }

    this.replaceChildren();

    if (this._state.items.length === 0)
    {
      const fragment = emptyTemplate.content.cloneNode(true) as DocumentFragment;
      const emptyNode = fragment.querySelector('.outputs-empty');
      if (emptyNode)
      {
        emptyNode.textContent = this._state.emptyMessage;
      }
      this.append(fragment);
      return;
    }

    for (const item of this._state.items)
    {
      const fragment = cardTemplate.content.cloneNode(true) as DocumentFragment;
      const card = fragment.querySelector('.outputs-card') as HTMLElement;
      const title = fragment.querySelector('[data-field="title"]') as HTMLElement;
      const meta = fragment.querySelector('[data-field="meta"]') as HTMLElement;
      const summary = fragment.querySelector('[data-field="summary"]') as HTMLElement;
      const availability = fragment.querySelector('[data-field="availability"]') as HTMLElement;
      const inspect = fragment.querySelector('[data-action="inspect"]') as HTMLButtonElement;

      title.textContent = item.title;
      meta.textContent = item.meta;
      summary.textContent = item.summary;
      availability.textContent = item.availabilityLabel;
      availability.dataset.tone = item.availabilityTone;
      card.classList.toggle('is-selected', item.outputKey === this._state.selectedKey);

      const selectItem = () => emit(this, 'item-select', { key: item.outputKey });
      card.addEventListener('click', selectItem);
      card.addEventListener('keydown', (event) => {
        if (event.key === 'Enter' || event.key === ' ')
        {
          event.preventDefault();
          selectItem();
        }
      });
      inspect.addEventListener('click', (event) => {
        event.stopPropagation();
        selectItem();
      });

      this.append(fragment);
    }
  }
}

class PicoLedOutputEditorElement extends HTMLElement
{
  private _state: OutputEditorState = {
    mode: 'empty',
    draft: null,
    capabilities: [],
    capability: null,
    fields: [],
    title: 'Select an output',
    subtitle: 'Choose a configured output or start a new draft.',
    stateLabel: 'Idle',
    stateTone: 'saved',
    availabilityLabel: 'Ready',
    availabilityTone: 'neutral',
    canSave: false,
    canDelete: false,
  };

  setState(state: OutputEditorState)
  {
    this._state = state;
    this.render();
  }

  render()
  {
    const editorTemplate = document.getElementById('outputs-editor-template') as HTMLTemplateElement | null;
    const fieldTemplate = document.getElementById('outputs-field-template') as HTMLTemplateElement | null;

    if (!editorTemplate || !fieldTemplate)
    {
      return;
    }

    const fragment = editorTemplate.content.cloneNode(true) as DocumentFragment;
    const title = fragment.querySelector('[data-editor="title"]') as HTMLElement;
    const subtitle = fragment.querySelector('[data-editor="subtitle"]') as HTMLElement;
    const stateChip = fragment.querySelector('[data-editor="state-chip"]') as HTMLElement;
    const availabilityChip = fragment.querySelector('[data-editor="availability-chip"]') as HTMLElement;
    const capabilityDescription = fragment.querySelector('[data-editor="capability-description"]') as HTMLElement;
    const emptyState = fragment.querySelector('[data-editor="empty"]') as HTMLElement;
    const form = fragment.querySelector('[data-role="output-form"]') as HTMLFormElement;
    const titleInput = fragment.querySelector('[data-field="title"]') as HTMLInputElement;
    const keyInput = fragment.querySelector('[data-field="outputKey"]') as HTMLInputElement;
    const lengthInput = fragment.querySelector('[data-field="length"]') as HTMLInputElement;
    const typeSelect = fragment.querySelector('[data-field="type"]') as HTMLSelectElement;
    const fieldsHost = fragment.querySelector('[data-region="fields"]') as HTMLElement;
    const saveButton = fragment.querySelector('[data-action="save"]') as HTMLButtonElement;
    const resetButton = fragment.querySelector('[data-action="reset"]') as HTMLButtonElement;
    const deleteButton = fragment.querySelector('[data-action="delete"]') as HTMLButtonElement;

    title.textContent = this._state.title;
    subtitle.textContent = this._state.subtitle;
    stateChip.textContent = this._state.stateLabel;
    stateChip.dataset.tone = this._state.stateTone;
    availabilityChip.textContent = this._state.availabilityLabel;
    availabilityChip.dataset.tone = this._state.availabilityTone;
    capabilityDescription.textContent = this._state.capability?.description ?? 'Select a supported type to configure its fields.';
    emptyState.hidden = this._state.mode !== 'empty';
    form.hidden = this._state.mode === 'empty';

    if (this._state.draft)
    {
      titleInput.value = this._state.draft.title;
      keyInput.value = this._state.draft.outputKey;
      lengthInput.value = String(this._state.draft.length);
    }

    for (const capability of this._state.capabilities)
    {
      const option = document.createElement('option');
      option.value = capability.type;
      option.textContent = capability.type;
      option.selected = capability.type === this._state.draft?.type;
      typeSelect.append(option);
    }

    titleInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'title', value: titleInput.value }));
    keyInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'outputKey', value: keyInput.value }));
    lengthInput.addEventListener('change', () => emit(this, 'draft-patch', { key: 'length', value: Number.parseInt(lengthInput.value || '0', 10) }));
    typeSelect.addEventListener('change', () => emit(this, 'type-change', { type: typeSelect.value }));
    form.addEventListener('submit', (event) => {
      event.preventDefault();
      emit(this, 'save');
    });
    resetButton.addEventListener('click', () => emit(this, 'reset'));
    deleteButton.addEventListener('click', () => emit(this, 'delete'));
    deleteButton.hidden = !this._state.canDelete;
    saveButton.disabled = !this._state.canSave;

    for (const field of this._state.fields)
    {
      const fieldFragment = fieldTemplate.content.cloneNode(true) as DocumentFragment;
      const label = fieldFragment.querySelector('[data-field="label"]') as HTMLElement;
      const description = fieldFragment.querySelector('[data-field="description"]') as HTMLElement;
      const controlHost = fieldFragment.querySelector('[data-field="control"]') as HTMLElement;
      let control: HTMLElement;

      label.textContent = field.label;
      description.textContent = field.description;
      description.hidden = field.description.length === 0;

      if (field.input === 'textarea')
      {
        const textarea = document.createElement('textarea');
        textarea.value = field.textValue;
        textarea.addEventListener('change', () => emit(this, 'draft-patch', { key: 'config', fieldId: field.id, value: textarea.value }));
        control = textarea;
      }
      else if (field.input === 'select')
      {
        const select = document.createElement('select');
        for (const option of field.options ?? [])
        {
          const optionElement = document.createElement('option');
          optionElement.value = option.value;
          optionElement.textContent = option.label;
          optionElement.selected = option.value === field.textValue;
          select.append(optionElement);
        }
        select.addEventListener('change', () => emit(this, 'draft-patch', { key: 'config', fieldId: field.id, value: select.value }));
        control = select;
      }
      else if (field.input === 'checkbox')
      {
        const wrap = document.createElement('label');
        wrap.className = 'field-inline';
        const checkbox = document.createElement('input');
        checkbox.type = 'checkbox';
        checkbox.checked = Boolean(field.value);
        checkbox.addEventListener('change', () => emit(this, 'draft-patch', { key: 'config', fieldId: field.id, value: checkbox.checked }));
        const valueLabel = document.createElement('span');
        valueLabel.textContent = checkbox.checked ? 'Enabled' : 'Disabled';
        checkbox.addEventListener('change', () => {
          valueLabel.textContent = checkbox.checked ? 'Enabled' : 'Disabled';
        });
        wrap.append(checkbox, valueLabel);
        control = wrap;
      }
      else
      {
        const input = document.createElement('input');
        input.type = field.input === 'number' ? 'number' : 'text';
        input.value = field.input === 'number' ? String(field.value ?? '') : field.textValue;
        if (field.input === 'number')
        {
          if (typeof field.min === 'number')
          {
            input.min = String(field.min);
          }
          if (typeof field.max === 'number')
          {
            input.max = String(field.max);
          }
          if (typeof field.step === 'number')
          {
            input.step = String(field.step);
          }
        }
        input.addEventListener('change', () => emit(this, 'draft-patch', { key: 'config', fieldId: field.id, value: input.value }));
        control = input;
      }

      controlHost.replaceChildren(control);
      fieldsHost.append(fieldFragment);
    }

    this.replaceChildren(fragment);
  }
}

export function defineOutputsElements()
{
  if (!customElements.get('picoled-output-list'))
  {
    customElements.define('picoled-output-list', PicoLedOutputListElement);
  }

  if (!customElements.get('picoled-output-editor'))
  {
    customElements.define('picoled-output-editor', PicoLedOutputEditorElement);
  }
}